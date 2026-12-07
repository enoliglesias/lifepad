#include "remote.h"

#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#include "esp_check.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "host/ble_gap.h"
#include "host/ble_hs.h"
#include "host/ble_store.h"
#include "host/util/util.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "nvs.h"
#include "nvs_flash.h"

/* NimBLE's bond store in NVS; its header is not exported. */
void ble_store_config_init(void);

static const char *TAG = "remote";

/* Core 0 with the other workers. Logging and the NVS writes take most of it. */
#define REMOTE_TASK_STACK 4096
#define REMOTE_TASK_PRIORITY 2
#define REMOTE_TASK_CORE 0
/* The hand-offs with NimBLE's host task (s_gatt, the order of the notification bits, the host task's exit before
 * nimble_port_deinit) rely on that task (priority 21) finishing each event before this one runs again. */
_Static_assert(CONFIG_BT_NIMBLE_PINNED_TO_CORE == REMOTE_TASK_CORE, "lp_remote must share NimBLE's core");
/* The pairing, in ESP-IDF's own NVS partition (NimBLE keeps the bond's keys there too). */
#define REMOTE_NVS_NAMESPACE "lp_remote"
#define REMOTE_NVS_PEER "peer"
#define REMOTE_NVS_NAME "name"
#define REMOTE_NVS_HANDLES "handles"
#define HANDLES_VERSION 1
#define REPORTS_MAX 8
#define PAIR_TIMEOUT_MS 30000
#define SYNC_TIMEOUT_MS 3000
/* nimble_port_stop waits up to 2 s (BT_NIMBLE_HS_STOP_TIMEOUT_MS) for a remote to answer the link's close. */
#define PAUSE_WAIT_MS 3000
#define STEP_MS 20
#define PAIR_TICK_MS 100
/* Between connection attempts after an error, and between Bluetooth starts that failed. */
#define RETRY_CONNECT_MS 1000
#define RETRY_START_MS 5000
/* After a link closed because its setup failed, such as a remote that lost the bond: not every second. */
#define RETRY_SETUP_MS 5000
#define REPORT_BYTES_MAX 16
#define UUID_HID 0x1812
#define UUID_BATTERY 0x180F
#define UUID_REPORT 0x2A4D
#define UUID_BATTERY_LEVEL 0x2A19
#define UUID_CCCD 0x2902
/* Keyboards, mice, joysticks, remotes and the other HID appearances. */
#define APPEARANCE_HID_FIRST 0x03C0
#define APPEARANCE_HID_LAST 0x03CF
/* The remote closed the link itself (HCI 0x13), as the one tested does to sleep. */
#define REASON_REMOTE_CLOSED BLE_HS_HCI_ERR(BLE_ERR_REM_USER_CONN_TERM)
/* While waiting for a sleeping remote the controller listens half the time: 30 ms in every 60 ms. */
#define CONNECT_SCAN_ITVL BLE_GAP_SCAN_ITVL_MS(60)
#define CONNECT_SCAN_WINDOW BLE_GAP_SCAN_WIN_MS(30)

/* The task's notification bits. */
#define EV_REQUEST (1u << 0)
#define EV_CONNECTED (1u << 1)
#define EV_CONNECT_FAILED (1u << 2)
#define EV_DISCONNECTED (1u << 3)
#define EV_READY (1u << 4)
#define EV_SETUP_FAILED (1u << 5)
#define EV_SCAN_DONE (1u << 6)
#define EV_PAUSE (1u << 7)

typedef struct {
    uint16_t val;
    uint16_t cccd; /* 0: none found */
} sub_t;

/* What a reconnection needs, found when the remote paired: the input reports and the battery level, each with the
 * descriptor that turns its notifications on. */
typedef struct {
    uint8_t version;
    uint8_t count;
    sub_t reports[REPORTS_MAX];
    sub_t battery; /* val 0: none */
} handles_t;

typedef enum {
    REQ_NONE,
    REQ_SEARCH,
    REQ_STOP,
    REQ_PAIR,
} request_t;

typedef enum {
    MODE_IDLE,   /* the paired remote, if any, is kept connected */
    MODE_SEARCH, /* scanning; no link */
    MODE_PAIR,   /* connecting to the picked remote and setting it up */
    MODE_FAILED, /* the pairing failed; nothing happens until the screen stops */
} remote_mode_t;

typedef enum {
    LINK_NONE,
    LINK_CONNECTING,
    LINK_CANCELLING, /* a connection attempt was cancelled; its event is still to come */
    LINK_UP,         /* connected, being secured and set up */
    LINK_READY,      /* its notifications are on */
    LINK_CLOSING,    /* the pad closed it; the event is still to come */
} link_state_t;

/* NimBLE's host task owns it while a link is up: the GATT steps run in its callbacks. The lp_remote task fills it
 * before connecting and reads `handles` once the link is ready. */
typedef struct {
    uint16_t conn;
    bool cached;   /* `handles` came from NVS: no discovery */
    bool pairing;  /* the Remote screen's pairing, not a reconnection */
    bool secured;  /* the first encryption change was handled */
    bool repaired; /* a pairing found stale keys, dropped them and pairs again */
    handles_t handles;
    uint16_t hid_start;
    uint16_t hid_end;
    uint16_t bas_start;
    uint16_t bas_end;
    uint16_t ends[REPORTS_MAX]; /* each input report's last handle, where its descriptors end */
    uint16_t battery_end;
    bool battery_notifies;
    uint8_t step;
    bool released[REPORTS_MAX]; /* the report's last notification had no byte set */
} gatt_link_t;

static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;
/* Under s_mux: the status lp_remote_read copies, and the address of each remote found. */
static lp_remote_status_t s_status;
static ble_addr_t s_found_addr[LP_REMOTE_FOUND_MAX];

static TaskHandle_t s_task;
static SemaphoreHandle_t s_synced;
static atomic_int s_request;
static atomic_bool s_forget;
static atomic_uint s_pick;
static atomic_uint s_pause;
static atomic_bool s_go;
static atomic_bool s_bt_on;
static atomic_uint s_conn = BLE_HS_CONN_HANDLE_NONE;
static atomic_int s_last_reason;
static atomic_int s_connect_status;

static gatt_link_t s_gatt;

/* Owned by the lp_remote task (and lp_remote_init before it). */
static bool s_started;
static bool s_nvs_ready;
static bool s_bt;
static bool s_paired;
static ble_addr_t s_peer;
static char s_peer_name[LP_REMOTE_NAME_SIZE];
static handles_t s_peer_handles;
static bool s_have_handles;
static remote_mode_t s_mode;
static link_state_t s_link;
static bool s_scanning;
static ble_addr_t s_target;
static char s_target_name[LP_REMOTE_NAME_SIZE];
static bool s_pair_started;
static int64_t s_pair_deadline_us;
static int64_t s_retry_at_us;
static bool s_closed_by_remote;
static bool s_setup_failed;

static void log_memory(const char *when)
{
    ESP_LOGI(TAG, "%s: internal RAM %u free (largest block %u), %u lowest since boot", when,
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
             (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL),
             (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL));
}

static void notify_task(uint32_t bits)
{
    if (s_task != NULL) {
        xTaskNotify(s_task, bits, eSetBits);
    }
}

static void copy_name(char out[LP_REMOTE_NAME_SIZE], const char *name)
{
    strlcpy(out, name, LP_REMOTE_NAME_SIZE);
}

/* ---------- Status ---------- */

static void set_battery(int8_t level)
{
    portENTER_CRITICAL(&s_mux);
    s_status.battery = level;
    portEXIT_CRITICAL(&s_mux);
}

static void add_press(void)
{
    portENTER_CRITICAL(&s_mux);
    s_status.presses++;
    portEXIT_CRITICAL(&s_mux);
}

static void set_state(lp_remote_state_t state, const char *name)
{
    portENTER_CRITICAL(&s_mux);
    s_status.state = state;
    copy_name(s_status.name, name);
    if (state != LP_REMOTE_SEARCHING && state != LP_REMOTE_PAIRING) {
        s_status.found_count = 0;
    }
    if (state != LP_REMOTE_CONNECTED) {
        s_status.battery = -1;
    }
    portEXIT_CRITICAL(&s_mux);
}

/* The state outside a search or a pairing. */
static void show_idle(void)
{
    if (!s_paired) {
        set_state(LP_REMOTE_NONE, "");
    } else if (atomic_load(&s_pause) != 0) {
        set_state(LP_REMOTE_PAUSED, s_peer_name);
    } else if (s_link == LINK_READY) {
        portENTER_CRITICAL(&s_mux);
        s_status.state = LP_REMOTE_CONNECTED;
        copy_name(s_status.name, s_peer_name);
        s_status.found_count = 0;
        portEXIT_CRITICAL(&s_mux);
    } else {
        set_state(LP_REMOTE_WAITING, s_peer_name);
    }
}

/* ---------- NVS ---------- */

static void load_pairing(void)
{
    nvs_handle_t nvs;
    if (!s_nvs_ready || nvs_open(REMOTE_NVS_NAMESPACE, NVS_READONLY, &nvs) != ESP_OK) {
        return;
    }
    size_t len = sizeof s_peer;
    s_paired = nvs_get_blob(nvs, REMOTE_NVS_PEER, &s_peer, &len) == ESP_OK && len == sizeof s_peer;
    len = sizeof s_peer_name;
    if (!s_paired || nvs_get_str(nvs, REMOTE_NVS_NAME, s_peer_name, &len) != ESP_OK) {
        s_peer_name[0] = '\0';
    }
    len = sizeof s_peer_handles;
    s_have_handles = s_paired && nvs_get_blob(nvs, REMOTE_NVS_HANDLES, &s_peer_handles, &len) == ESP_OK &&
                     len == sizeof s_peer_handles && s_peer_handles.version == HANDLES_VERSION &&
                     s_peer_handles.count <= REPORTS_MAX;
    nvs_close(nvs);
}

/* A failure is logged: the pairing still holds until the board restarts. */
static void save_pairing(void)
{
    nvs_handle_t nvs;
    esp_err_t err = s_nvs_ready ? nvs_open(REMOTE_NVS_NAMESPACE, NVS_READWRITE, &nvs) : ESP_ERR_NVS_NOT_INITIALIZED;
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Pairing not saved (%s)", esp_err_to_name(err));
        return;
    }
    /* Each write lasts on its own: the peer goes last, so a save cut short never gives a new remote the handles kept
     * for the one before. */
    err = s_have_handles ? nvs_set_blob(nvs, REMOTE_NVS_HANDLES, &s_peer_handles, sizeof s_peer_handles)
                         : nvs_erase_key(nvs, REMOTE_NVS_HANDLES);
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        err = ESP_OK;
    }
    if (err == ESP_OK) {
        err = nvs_set_str(nvs, REMOTE_NVS_NAME, s_peer_name);
    }
    if (err == ESP_OK) {
        err = nvs_set_blob(nvs, REMOTE_NVS_PEER, &s_peer, sizeof s_peer);
    }
    if (err == ESP_OK) {
        err = nvs_commit(nvs);
    }
    nvs_close(nvs);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Pairing not saved (%s)", esp_err_to_name(err));
    }
}

static void erase_pairing(void)
{
    nvs_handle_t nvs;
    if (!s_nvs_ready || nvs_open(REMOTE_NVS_NAMESPACE, NVS_READWRITE, &nvs) != ESP_OK) {
        return;
    }
    esp_err_t err = nvs_erase_all(nvs);
    if (err == ESP_OK) {
        err = nvs_commit(nvs);
    }
    nvs_close(nvs);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Pairing not erased (%s)", esp_err_to_name(err));
    }
}

/* ---------- GATT steps, in NimBLE's host task ---------- */

static void setup_failed(void)
{
    notify_task(EV_SETUP_FAILED);
}

static void start_discovery(void);

static int on_battery_read(uint16_t conn, const struct ble_gatt_error *error, struct ble_gatt_attr *attr, void *arg)
{
    (void)conn;
    (void)arg;
    uint8_t level;
    if (error->status == 0 && attr != NULL && os_mbuf_copydata(attr->om, 0, 1, &level) == 0 && level <= 100) {
        set_battery((int8_t)level);
    }
    notify_task(EV_READY);
    return 0;
}

static void subscribe_next(void);

static void subscribe_failed(void)
{
    if (s_gatt.step >= s_gatt.handles.count) {
        /* Only the battery's step: the remote works without it. */
        ESP_LOGW(TAG, "Battery level not available");
        notify_task(EV_READY);
    } else if (s_gatt.cached) {
        /* The remote's handles changed (a firmware update, say): find them again. */
        ESP_LOGW(TAG, "Stored handles refused; reading the remote again");
        s_gatt.cached = false;
        start_discovery();
    } else {
        setup_failed();
    }
}

static int on_subscribed(uint16_t conn, const struct ble_gatt_error *error, struct ble_gatt_attr *attr, void *arg)
{
    (void)conn;
    (void)attr;
    (void)arg;
    if (error->status != 0) {
        subscribe_failed();
        return 0;
    }
    s_gatt.step++;
    subscribe_next();
    return 0;
}

/* Steps 0 to count - 1 turn the reports' notifications on, step count the battery's, then the level is read. */
static void subscribe_next(void)
{
    static const uint8_t k_notify_on[2] = {0x01, 0x00};
    const handles_t *h = &s_gatt.handles;
    while (s_gatt.step < h->count && h->reports[s_gatt.step].cccd == 0) {
        s_gatt.step++;
    }
    int rc = 0;
    if (s_gatt.step < h->count) {
        rc = ble_gattc_write_flat(s_gatt.conn, h->reports[s_gatt.step].cccd, k_notify_on, sizeof k_notify_on,
                                  on_subscribed, NULL);
    } else if (s_gatt.step == h->count && h->battery.cccd != 0) {
        rc = ble_gattc_write_flat(s_gatt.conn, h->battery.cccd, k_notify_on, sizeof k_notify_on, on_subscribed, NULL);
    } else if (s_gatt.step <= h->count + 1u && h->battery.val != 0) {
        s_gatt.step = (uint8_t)(h->count + 2u);
        rc = ble_gattc_read(s_gatt.conn, h->battery.val, on_battery_read, NULL);
    } else {
        notify_task(EV_READY);
    }
    if (rc != 0) {
        subscribe_failed();
    }
}

static void discover_next_descriptors(void);

static int on_descriptor(uint16_t conn, const struct ble_gatt_error *error, uint16_t chr_val_handle,
                         const struct ble_gatt_dsc *dsc, void *arg)
{
    (void)conn;
    (void)chr_val_handle;
    (void)arg;
    handles_t *h = &s_gatt.handles;
    if (error->status == 0) {
        if (ble_uuid_cmp(&dsc->uuid.u, BLE_UUID16_DECLARE(UUID_CCCD)) == 0) {
            if (s_gatt.step < h->count) {
                h->reports[s_gatt.step].cccd = dsc->handle;
            } else {
                h->battery.cccd = dsc->handle;
            }
        }
        return 0;
    }
    if (error->status != BLE_HS_EDONE) {
        setup_failed();
        return 0;
    }
    s_gatt.step++;
    discover_next_descriptors();
    return 0;
}

/* Steps 0 to count - 1 find each report's descriptors, step count the battery level's (when it notifies). */
static void discover_next_descriptors(void)
{
    const handles_t *h = &s_gatt.handles;
    while (s_gatt.step < h->count && s_gatt.ends[s_gatt.step] <= h->reports[s_gatt.step].val) {
        s_gatt.step++;
    }
    int rc = 0;
    if (s_gatt.step < h->count) {
        rc = ble_gattc_disc_all_dscs(s_gatt.conn, h->reports[s_gatt.step].val, s_gatt.ends[s_gatt.step],
                                     on_descriptor, NULL);
    } else if (s_gatt.step == h->count && h->battery.val != 0 && s_gatt.battery_notifies &&
               s_gatt.battery_end > h->battery.val) {
        rc = ble_gattc_disc_all_dscs(s_gatt.conn, h->battery.val, s_gatt.battery_end, on_descriptor, NULL);
    } else {
        s_gatt.step = 0;
        subscribe_next();
    }
    if (rc != 0) {
        setup_failed();
    }
}

static int on_battery_characteristic(uint16_t conn, const struct ble_gatt_error *error, const struct ble_gatt_chr *chr,
                                     void *arg)
{
    (void)conn;
    (void)arg;
    handles_t *h = &s_gatt.handles;
    if (error->status == 0) {
        if (h->battery.val != 0 && s_gatt.battery_end == 0) {
            s_gatt.battery_end = (uint16_t)(chr->def_handle - 1u);
        }
        if (h->battery.val == 0 && ble_uuid_cmp(&chr->uuid.u, BLE_UUID16_DECLARE(UUID_BATTERY_LEVEL)) == 0) {
            h->battery.val = chr->val_handle;
            s_gatt.battery_notifies = (chr->properties & BLE_GATT_CHR_PROP_NOTIFY) != 0;
        }
        return 0;
    }
    /* A battery that cannot be read is no reason to refuse the remote. */
    if (error->status != BLE_HS_EDONE) {
        h->battery.val = 0;
    } else if (h->battery.val != 0 && s_gatt.battery_end == 0) {
        s_gatt.battery_end = s_gatt.bas_end;
    }
    s_gatt.step = 0;
    discover_next_descriptors();
    return 0;
}

static int on_report_characteristic(uint16_t conn, const struct ble_gatt_error *error, const struct ble_gatt_chr *chr,
                                    void *arg)
{
    (void)conn;
    (void)arg;
    handles_t *h = &s_gatt.handles;
    if (error->status == 0) {
        if (h->count > 0 && s_gatt.ends[h->count - 1u] == 0) {
            s_gatt.ends[h->count - 1u] = (uint16_t)(chr->def_handle - 1u);
        }
        /* Only input reports notify. */
        if (h->count < REPORTS_MAX && (chr->properties & BLE_GATT_CHR_PROP_NOTIFY) != 0 &&
            ble_uuid_cmp(&chr->uuid.u, BLE_UUID16_DECLARE(UUID_REPORT)) == 0) {
            h->reports[h->count].val = chr->val_handle;
            s_gatt.ends[h->count] = 0;
            h->count++;
        }
        return 0;
    }
    if (error->status != BLE_HS_EDONE || h->count == 0) {
        ESP_LOGW(TAG, "No input reports found (%d)", error->status);
        setup_failed();
        return 0;
    }
    if (s_gatt.ends[h->count - 1u] == 0) {
        s_gatt.ends[h->count - 1u] = s_gatt.hid_end;
    }
    int rc = 0;
    if (s_gatt.bas_start != 0) {
        rc = ble_gattc_disc_all_chrs(s_gatt.conn, s_gatt.bas_start, s_gatt.bas_end, on_battery_characteristic, NULL);
    } else {
        s_gatt.step = 0;
        discover_next_descriptors();
    }
    if (rc != 0) {
        setup_failed();
    }
    return 0;
}

static int on_battery_service(uint16_t conn, const struct ble_gatt_error *error, const struct ble_gatt_svc *svc,
                              void *arg)
{
    (void)conn;
    (void)arg;
    if (error->status == 0) {
        if (s_gatt.bas_start == 0) {
            s_gatt.bas_start = svc->start_handle;
            s_gatt.bas_end = svc->end_handle;
        }
        return 0;
    }
    /* Done, or no Battery Service. */
    if (ble_gattc_disc_all_chrs(s_gatt.conn, s_gatt.hid_start, s_gatt.hid_end, on_report_characteristic, NULL) != 0) {
        setup_failed();
    }
    return 0;
}

static int on_hid_service(uint16_t conn, const struct ble_gatt_error *error, const struct ble_gatt_svc *svc,
                          void *arg)
{
    (void)conn;
    (void)arg;
    if (error->status == 0) {
        if (s_gatt.hid_start == 0) {
            s_gatt.hid_start = svc->start_handle;
            s_gatt.hid_end = svc->end_handle;
        }
        return 0;
    }
    if (error->status != BLE_HS_EDONE || s_gatt.hid_start == 0) {
        ESP_LOGW(TAG, "No HID service (%d)", error->status);
        setup_failed();
        return 0;
    }
    if (ble_gattc_disc_svc_by_uuid(s_gatt.conn, BLE_UUID16_DECLARE(UUID_BATTERY), on_battery_service, NULL) != 0) {
        setup_failed();
    }
    return 0;
}

static void start_discovery(void)
{
    memset(&s_gatt.handles, 0, sizeof s_gatt.handles);
    s_gatt.handles.version = HANDLES_VERSION;
    s_gatt.hid_start = s_gatt.hid_end = s_gatt.bas_start = s_gatt.bas_end = 0;
    s_gatt.battery_end = 0;
    s_gatt.battery_notifies = false;
    if (ble_gattc_disc_svc_by_uuid(s_gatt.conn, BLE_UUID16_DECLARE(UUID_HID), on_hid_service, NULL) != 0) {
        setup_failed();
    }
}

/* A report with any byte set after one with none set (or the first since the link opened) is a press. */
static void on_notification(uint16_t handle, const struct os_mbuf *om)
{
    const handles_t *h = &s_gatt.handles;
    uint8_t data[REPORT_BYTES_MAX];
    const uint16_t len = OS_MBUF_PKTLEN(om) < sizeof data ? OS_MBUF_PKTLEN(om) : (uint16_t)sizeof data;
    if (len == 0 || os_mbuf_copydata(om, 0, len, data) != 0) {
        return;
    }
    if (h->battery.val != 0 && handle == h->battery.val) {
        if (data[0] <= 100) {
            set_battery((int8_t)data[0]);
        }
        return;
    }
    for (uint8_t i = 0; i < h->count; i++) {
        if (h->reports[i].val != handle) {
            continue;
        }
        bool any = false;
        for (uint16_t b = 0; b < len; b++) {
            any = any || data[b] != 0;
        }
        if (any && s_gatt.released[i]) {
            add_press();
        }
        s_gatt.released[i] = !any;
        return;
    }
}

static int on_gap(struct ble_gap_event *event, void *arg)
{
    (void)arg;
    switch (event->type) {
    case BLE_GAP_EVENT_CONNECT:
        if (event->connect.status != 0) {
            atomic_store(&s_connect_status, event->connect.status);
            notify_task(EV_CONNECT_FAILED);
            return 0;
        }
        s_gatt.conn = event->connect.conn_handle;
        atomic_store(&s_conn, event->connect.conn_handle);
        for (uint8_t i = 0; i < REPORTS_MAX; i++) {
            s_gatt.released[i] = true;
        }
        notify_task(EV_CONNECTED);
        {
            const int rc = ble_gap_security_initiate(event->connect.conn_handle);
            if (rc != 0 && rc != BLE_HS_EALREADY) {
                ESP_LOGW(TAG, "Security did not start (%d)", rc);
                setup_failed();
            }
        }
        return 0;
    case BLE_GAP_EVENT_DISCONNECT:
        atomic_store(&s_conn, BLE_HS_CONN_HANDLE_NONE);
        atomic_store(&s_last_reason, event->disconnect.reason);
        notify_task(EV_DISCONNECTED);
        return 0;
    case BLE_GAP_EVENT_ENC_CHANGE:
        if (event->enc_change.status != 0) {
            struct ble_gap_conn_desc desc;
            if (s_gatt.pairing && !s_gatt.repaired &&
                ble_gap_conn_find(event->enc_change.conn_handle, &desc) == 0) {
                /* The keys kept from an earlier pairing no longer match (the remote was reset or paired to something
                 * else): drop them and pair afresh, as the user asked. */
                s_gatt.repaired = true;
                ble_store_util_delete_peer(&desc.peer_id_addr);
                if (ble_gap_security_initiate(event->enc_change.conn_handle) == 0) {
                    return 0;
                }
            }
            /* On a reconnection: the remote lost the bond (paired to something else since). */
            ESP_LOGW(TAG, "Link not encrypted (%d)", event->enc_change.status);
            setup_failed();
            return 0;
        }
        if (s_gatt.secured) {
            return 0;
        }
        s_gatt.secured = true;
        if (s_gatt.cached) {
            s_gatt.step = 0;
            subscribe_next();
        } else {
            start_discovery();
        }
        return 0;
    case BLE_GAP_EVENT_REPEAT_PAIRING: {
        /* The remote forgot the bond and pairs again: drop ours and let it. */
        struct ble_gap_conn_desc desc;
        if (ble_gap_conn_find(event->repeat_pairing.conn_handle, &desc) == 0) {
            ble_store_util_delete_peer(&desc.peer_id_addr);
        }
        return BLE_GAP_REPEAT_PAIRING_RETRY;
    }
    case BLE_GAP_EVENT_NOTIFY_RX:
        on_notification(event->notify_rx.attr_handle, event->notify_rx.om);
        return 0;
    default:
        return 0;
    }
}

/* ---------- Searching, in NimBLE's host task ---------- */

static bool is_hid(const struct ble_hs_adv_fields *fields)
{
    if (fields->appearance_is_present && fields->appearance >= APPEARANCE_HID_FIRST &&
        fields->appearance <= APPEARANCE_HID_LAST) {
        return true;
    }
    for (uint8_t i = 0; i < fields->num_uuids16; i++) {
        if (ble_uuid_u16(&fields->uuids16[i].u) == UUID_HID) {
            return true;
        }
    }
    return false;
}

/* Keeps the remote at its place in the list: a new one is added at the end, a known one gets its name (a scan response
 * may bring it later) and its latest signal. */
static void note_found(const ble_addr_t *addr, bool hid, const char *name, int8_t rssi)
{
    char fallback[LP_REMOTE_NAME_SIZE];
    snprintf(fallback, sizeof fallback, "Remote %02X%02X", addr->val[1], addr->val[0]);
    portENTER_CRITICAL(&s_mux);
    if (s_status.state != LP_REMOTE_SEARCHING) {
        portEXIT_CRITICAL(&s_mux);
        return;
    }
    int at = -1;
    for (uint8_t i = 0; i < s_status.found_count; i++) {
        if (ble_addr_cmp(&s_found_addr[i], addr) == 0) {
            at = i;
        }
    }
    if (at < 0) {
        if (!hid || s_status.found_count >= LP_REMOTE_FOUND_MAX) {
            portEXIT_CRITICAL(&s_mux);
            return;
        }
        at = s_status.found_count++;
        s_found_addr[at] = *addr;
        copy_name(s_status.found[at].name, fallback);
    }
    if (name[0] != '\0') {
        copy_name(s_status.found[at].name, name);
    }
    s_status.found[at].rssi = rssi;
    portEXIT_CRITICAL(&s_mux);
}

static int on_scan(struct ble_gap_event *event, void *arg)
{
    (void)arg;
    if (event->type == BLE_GAP_EVENT_DISC_COMPLETE) {
        notify_task(EV_SCAN_DONE);
        return 0;
    }
    if (event->type != BLE_GAP_EVENT_DISC) {
        return 0;
    }
    struct ble_hs_adv_fields fields;
    if (ble_hs_adv_parse_fields(&fields, event->disc.data, event->disc.length_data) != 0) {
        return 0;
    }
    char name[LP_REMOTE_NAME_SIZE] = {0};
    if (fields.name != NULL && fields.name_len > 0) {
        const size_t len = fields.name_len < sizeof name - 1 ? fields.name_len : sizeof name - 1;
        memcpy(name, fields.name, len);
    }
    note_found(&event->disc.addr, is_hid(&fields), name, event->disc.rssi);
    return 0;
}

/* ---------- Bluetooth on and off, in the lp_remote task ---------- */

static void on_sync(void)
{
    const int rc = ble_hs_util_ensure_addr(0);
    if (rc != 0) {
        ESP_LOGW(TAG, "No Bluetooth address (%d)", rc);
    }
    xSemaphoreGive(s_synced);
}

static void on_reset(int reason)
{
    ESP_LOGW(TAG, "NimBLE reset (%d)", reason);
}

static void host_task(void *arg)
{
    (void)arg;
    nimble_port_run();
    nimble_port_freertos_deinit();
}

/* nimble_port_stop closes the link and stops a scan or a connection attempt itself. */
static void bt_stop(void)
{
    const int rc = nimble_port_stop();
    if (rc != 0) {
        /* Its host task may still run: freeing it would crash. Bluetooth stays on, so Wi-Fi will not start. */
        ESP_LOGE(TAG, "NimBLE did not stop (%d)", rc);
        return;
    }
    const esp_err_t err = nimble_port_deinit();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "NimBLE not freed (%s)", esp_err_to_name(err));
    }
    atomic_store(&s_conn, BLE_HS_CONN_HANDLE_NONE);
    s_bt = false;
    s_link = LINK_NONE;
    s_scanning = false;
    atomic_store(&s_bt_on, false);
    log_memory("Bluetooth off");
}

static bool bt_start(void)
{
    /* On before the pause check, and lp_remote_pause sets its bit before it reads this: one of the two always sees
     * the other, so Wi-Fi never starts beside a starting controller. */
    atomic_store(&s_bt_on, true);
    if (atomic_load(&s_pause) != 0) {
        atomic_store(&s_bt_on, false);
        return false;
    }
    log_memory("Bluetooth starting");
    const esp_err_t err = nimble_port_init();
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Bluetooth did not start (%s)", esp_err_to_name(err));
        atomic_store(&s_bt_on, false);
        return false;
    }
    ble_hs_cfg.sync_cb = on_sync;
    ble_hs_cfg.reset_cb = on_reset;
    ble_hs_cfg.store_status_cb = ble_store_util_status_rr;
    /* "Just Works": a remote has no display or keys. Bonded, so a reconnection only encrypts. */
    ble_hs_cfg.sm_io_cap = BLE_HS_IO_NO_INPUT_OUTPUT;
    ble_hs_cfg.sm_bonding = 1;
    ble_hs_cfg.sm_mitm = 0;
    ble_hs_cfg.sm_sc = 1;
    ble_hs_cfg.sm_our_key_dist = BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID;
    ble_hs_cfg.sm_their_key_dist = BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID;
    ble_store_config_init();
    xSemaphoreTake(s_synced, 0);
    nimble_port_freertos_init(host_task);
    s_bt = true;
    bool synced = false;
    for (int waited = 0; waited < SYNC_TIMEOUT_MS && !synced && atomic_load(&s_pause) == 0; waited += STEP_MS) {
        synced = xSemaphoreTake(s_synced, pdMS_TO_TICKS(STEP_MS)) == pdTRUE;
    }
    if (!synced) {
        ESP_LOGW(TAG, "Bluetooth did not sync");
        bt_stop();
        return false;
    }
    if (!s_paired) {
        /* Only the paired remote keeps a bond: anything else is left from a Forget while Bluetooth was off. */
        ble_store_clear();
    }
    log_memory("Bluetooth on");
    return true;
}

/* ---------- Links and scans, in the lp_remote task ---------- */

static void stop_scan(void)
{
    if (s_scanning) {
        ble_gap_disc_cancel();
        s_scanning = false;
    }
}

static void start_scan(void)
{
    uint8_t own;
    if (ble_hs_id_infer_auto(0, &own) != 0) {
        s_retry_at_us = esp_timer_get_time() + (int64_t)RETRY_CONNECT_MS * 1000;
        return;
    }
    const struct ble_gap_disc_params params = {.itvl = 0x50, .window = 0x30, .passive = 0, .filter_duplicates = 0};
    const int rc = ble_gap_disc(own, BLE_HS_FOREVER, &params, on_scan, NULL);
    if (rc == 0) {
        s_scanning = true;
    } else {
        ESP_LOGW(TAG, "Search did not start (%d)", rc);
        s_retry_at_us = esp_timer_get_time() + (int64_t)RETRY_CONNECT_MS * 1000;
    }
}

/* Closes the link or cancels the attempt; the link is LINK_NONE once its event came. */
static void stop_link(void)
{
    if (s_link == LINK_CONNECTING) {
        /* EALREADY: the attempt has just ended, and its event (connected or failed) is on its way. */
        const int rc = ble_gap_conn_cancel();
        s_link = rc == 0 || rc == BLE_HS_EALREADY ? LINK_CANCELLING : LINK_NONE;
    } else if (s_link == LINK_UP || s_link == LINK_READY) {
        /* ENOTCONN or EALREADY: the link is already closing, and its event comes all the same. */
        const unsigned conn = atomic_load(&s_conn);
        const int rc = conn == BLE_HS_CONN_HANDLE_NONE ? BLE_HS_ENOTCONN
                                                       : ble_gap_terminate((uint16_t)conn, BLE_ERR_REM_USER_CONN_TERM);
        if (rc == 0 || rc == BLE_HS_ENOTCONN || rc == BLE_HS_EALREADY) {
            s_link = LINK_CLOSING;
        } else {
            ESP_LOGW(TAG, "Link not closed (%d)", rc);
            s_link = LINK_NONE;
        }
    }
}

static bool connect_to(const ble_addr_t *addr, int32_t duration_ms, bool pairing)
{
    uint8_t own;
    if (ble_hs_id_infer_auto(0, &own) != 0) {
        return false;
    }
    s_target = *addr;
    memset(&s_gatt, 0, sizeof s_gatt);
    s_gatt.conn = BLE_HS_CONN_HANDLE_NONE;
    s_gatt.pairing = pairing;
    s_gatt.cached = !pairing && s_have_handles;
    if (s_gatt.cached) {
        s_gatt.handles = s_peer_handles;
    }
    s_setup_failed = false;
    const struct ble_gap_conn_params params = {
        .scan_itvl = CONNECT_SCAN_ITVL,
        .scan_window = CONNECT_SCAN_WINDOW,
        .itvl_min = BLE_GAP_INITIAL_CONN_ITVL_MIN,
        .itvl_max = BLE_GAP_INITIAL_CONN_ITVL_MAX,
        .latency = BLE_GAP_INITIAL_CONN_LATENCY,
        .supervision_timeout = BLE_GAP_INITIAL_SUPERVISION_TIMEOUT,
        .min_ce_len = BLE_GAP_INITIAL_CONN_MIN_CE_LEN,
        .max_ce_len = BLE_GAP_INITIAL_CONN_MAX_CE_LEN,
    };
    const int rc = ble_gap_connect(own, addr, duration_ms, &params, on_gap, NULL);
    if (rc != 0) {
        ESP_LOGW(TAG, "Connection attempt did not start (%d)", rc);
        return false;
    }
    s_link = LINK_CONNECTING;
    return true;
}

/* The new bond of a pairing that did not finish, unless it is the remote already paired. */
static void drop_target_bond(void)
{
    if (s_bt && (!s_paired || ble_addr_cmp(&s_target, &s_peer) != 0)) {
        ble_store_util_delete_peer(&s_target);
    }
}

static void pair_failed(void)
{
    ESP_LOGW(TAG, "%s did not pair", s_target_name);
    stop_link();
    drop_target_bond();
    s_mode = MODE_FAILED;
    set_state(LP_REMOTE_FAILED, s_target_name);
}

static void paired(void)
{
    struct ble_gap_conn_desc desc;
    const ble_addr_t old = s_peer;
    const bool had = s_paired;
    s_peer = ble_gap_conn_find((uint16_t)atomic_load(&s_conn), &desc) == 0 ? desc.peer_id_addr : s_target;
    copy_name(s_peer_name, s_target_name);
    s_peer_handles = s_gatt.handles;
    s_have_handles = true;
    s_paired = true;
    s_closed_by_remote = false;
    s_mode = MODE_IDLE;
    save_pairing();
    if (had && ble_addr_cmp(&old, &s_peer) != 0) {
        ble_store_util_delete_peer(&old);
    }
    ESP_LOGI(TAG, "Paired with %s (%u input reports%s)", s_peer_name, (unsigned)s_peer_handles.count,
             s_peer_handles.battery.val != 0 ? ", battery" : "");
}

static void on_link_ready(void)
{
    s_link = LINK_READY;
    if (s_mode == MODE_PAIR) {
        paired();
    } else if (!s_gatt.cached) {
        s_peer_handles = s_gatt.handles;
        s_have_handles = true;
        save_pairing();
    }
    /* The press that woke a sleeping remote is not sent: its reconnection stands for it. */
    if (s_closed_by_remote) {
        add_press();
        s_closed_by_remote = false;
    }
    show_idle();
}

static void on_link_closed(link_state_t was)
{
    const int reason = atomic_load(&s_last_reason);
    s_link = LINK_NONE;
    if (s_setup_failed) {
        s_retry_at_us = esp_timer_get_time() + (int64_t)RETRY_SETUP_MS * 1000;
    }
    if (s_mode == MODE_PAIR) {
        /* Before the attempt started, the link closing is the paired remote's, closed to make way. */
        if (s_pair_started) {
            pair_failed();
        }
        return;
    }
    s_closed_by_remote = (was == LINK_UP || was == LINK_READY) && reason == REASON_REMOTE_CLOSED;
    if (s_mode == MODE_IDLE) {
        show_idle();
    }
}

/* NimBLE's host task runs each event to its end before this task wakes, so one wake can bring several bits: a link
 * that opened and closed, or a setup step that failed because the link dropped. The link's own events go first, so a
 * step reported for a link already gone is ignored. */
static void handle_events(uint32_t bits)
{
    if ((bits & EV_CONNECTED) != 0) {
        if (s_link == LINK_CONNECTING) {
            s_link = LINK_UP;
        } else if (s_link == LINK_CANCELLING ||
                   (s_link == LINK_NONE && s_bt && atomic_load(&s_conn) != BLE_HS_CONN_HANDLE_NONE)) {
            /* Connected while it was being cancelled: close it. */
            s_link = LINK_UP;
            stop_link();
        }
    }
    if ((bits & EV_CONNECT_FAILED) != 0) {
        if (s_link == LINK_CONNECTING) {
            s_link = LINK_NONE;
            if (s_mode == MODE_PAIR) {
                pair_failed();
            } else {
                ESP_LOGW(TAG, "Connection attempt ended (%d)", atomic_load(&s_connect_status));
                s_retry_at_us = esp_timer_get_time() + (int64_t)RETRY_CONNECT_MS * 1000;
            }
        } else if (s_link == LINK_CANCELLING) {
            s_link = LINK_NONE;
        }
    }
    if ((bits & EV_DISCONNECTED) != 0 &&
        (s_link == LINK_UP || s_link == LINK_READY || s_link == LINK_CLOSING)) {
        on_link_closed(s_link);
    }
    if ((bits & EV_READY) != 0 && s_link == LINK_UP) {
        on_link_ready();
    }
    if ((bits & EV_SETUP_FAILED) != 0 && s_link == LINK_UP) {
        s_setup_failed = true;
        stop_link();
    }
    if ((bits & EV_SCAN_DONE) != 0) {
        s_scanning = false;
    }
}

static void forget(void)
{
    stop_scan();
    stop_link();
    if (s_paired) {
        /* With Bluetooth off, the bond goes at the next start, when no remote is paired. */
        if (s_bt) {
            ble_store_util_delete_peer(&s_peer);
        }
        erase_pairing();
        ESP_LOGI(TAG, "Forgot %s", s_peer_name);
    }
    s_paired = false;
    s_have_handles = false;
    s_peer_name[0] = '\0';
    s_mode = MODE_IDLE;
    show_idle();
}

static void handle_request(void)
{
    if (atomic_exchange(&s_forget, false)) {
        forget();
    }
    const request_t request = (request_t)atomic_exchange(&s_request, REQ_NONE);
    switch (request) {
    case REQ_SEARCH:
        if (s_mode == MODE_PAIR) {
            stop_link();
            drop_target_bond();
        }
        s_mode = MODE_SEARCH;
        set_state(LP_REMOTE_SEARCHING, s_paired ? s_peer_name : "");
        break;
    case REQ_PAIR: {
        const unsigned index = atomic_load(&s_pick);
        bool ok = false;
        portENTER_CRITICAL(&s_mux);
        if (s_mode == MODE_SEARCH && index < s_status.found_count) {
            s_target = s_found_addr[index];
            copy_name(s_target_name, s_status.found[index].name);
            s_status.state = LP_REMOTE_PAIRING;
            copy_name(s_status.name, s_target_name);
            ok = true;
        }
        portEXIT_CRITICAL(&s_mux);
        if (ok) {
            stop_scan();
            s_mode = MODE_PAIR;
            s_pair_started = false;
            s_pair_deadline_us = esp_timer_get_time() + (int64_t)PAIR_TIMEOUT_MS * 1000;
        }
        break;
    }
    case REQ_STOP:
        stop_scan();
        if (s_mode == MODE_PAIR) {
            stop_link();
            drop_target_bond();
        }
        /* Always: the hook showed SEARCHING at once, even when the search never reached this task. */
        s_mode = MODE_IDLE;
        show_idle();
        break;
    default:
        break;
    }
}

static void run(void)
{
    const bool paused = atomic_load(&s_pause) != 0;
    if (paused && s_mode != MODE_IDLE) {
        stop_scan();
        if (s_mode == MODE_PAIR) {
            stop_link();
            drop_target_bond();
        }
        s_mode = MODE_IDLE;
    }
    const bool want_bt = atomic_load(&s_go) && !paused && (s_paired || s_mode != MODE_IDLE);
    if (!want_bt) {
        if (s_bt) {
            bt_stop();
        }
        if (s_mode == MODE_IDLE) {
            show_idle();
        }
        return;
    }
    const int64_t now = esp_timer_get_time();
    if (!s_bt) {
        if (now < s_retry_at_us) {
            return;
        }
        if (!bt_start()) {
            /* A start cut short by a pause is no failure: it starts again as soon as the pause ends. */
            if (atomic_load(&s_pause) == 0) {
                s_retry_at_us = now + (int64_t)RETRY_START_MS * 1000;
            }
            return;
        }
    }
    switch (s_mode) {
    case MODE_SEARCH:
        if (s_link != LINK_NONE) {
            stop_link();
        } else if (!s_scanning && now >= s_retry_at_us) {
            start_scan();
        }
        break;
    case MODE_PAIR:
        if (now >= s_pair_deadline_us) {
            pair_failed();
        } else if (!s_pair_started && s_link == LINK_NONE) {
            s_pair_started = true;
            if (!connect_to(&s_target, PAIR_TIMEOUT_MS, true)) {
                pair_failed();
            }
        }
        break;
    case MODE_FAILED:
        stop_link();
        break;
    case MODE_IDLE:
        stop_scan();
        if (s_paired && s_link == LINK_NONE && now >= s_retry_at_us &&
            !connect_to(&s_peer, BLE_HS_FOREVER, false)) {
            s_retry_at_us = now + (int64_t)RETRY_CONNECT_MS * 1000;
        }
        break;
    }
}

static TickType_t next_wait(void)
{
    if (s_mode == MODE_PAIR) {
        return pdMS_TO_TICKS(PAIR_TICK_MS);
    }
    const int64_t left_us = s_retry_at_us - esp_timer_get_time();
    if (left_us > 0) {
        return pdMS_TO_TICKS((uint32_t)(left_us / 1000) + 1u);
    }
    return portMAX_DELAY;
}

static void remote_task(void *arg)
{
    (void)arg;
    for (;;) {
        uint32_t bits = 0;
        xTaskNotifyWait(0, UINT32_MAX, &bits, next_wait());
        handle_events(bits);
        handle_request();
        run();
    }
}

/* ---------- Public ---------- */

esp_err_t lp_remote_init(void)
{
    ESP_RETURN_ON_FALSE(!s_started, ESP_ERR_INVALID_STATE, TAG, "already called");
    s_started = true;
    /* lp_wifi_init opened (or erased) the partition before; a second init only checks it. */
    const esp_err_t err = nvs_flash_init();
    s_nvs_ready = err == ESP_OK;
    if (!s_nvs_ready) {
        ESP_LOGW(TAG, "No NVS for the pairing (%s)", esp_err_to_name(err));
    }
    load_pairing();
    s_status.battery = -1;
    show_idle();
    s_synced = xSemaphoreCreateBinary();
    ESP_RETURN_ON_FALSE(s_synced != NULL, ESP_ERR_NO_MEM, TAG, "semaphore");
    ESP_RETURN_ON_FALSE(xTaskCreatePinnedToCore(remote_task, "lp_remote", REMOTE_TASK_STACK, NULL,
                                                REMOTE_TASK_PRIORITY, &s_task, REMOTE_TASK_CORE) == pdPASS,
                        ESP_ERR_NO_MEM, TAG, "task");
    if (s_paired) {
        ESP_LOGI(TAG, "Paired with %s", s_peer_name);
    }
    return ESP_OK;
}

void lp_remote_start(void)
{
    atomic_store(&s_go, true);
    notify_task(EV_REQUEST);
}

bool lp_remote_pause(lp_remote_pause_t why)
{
    if (s_task == NULL) {
        return true;
    }
    atomic_fetch_or(&s_pause, (unsigned)why);
    notify_task(EV_PAUSE);
    for (int waited = 0; waited < PAUSE_WAIT_MS && atomic_load(&s_bt_on); waited += STEP_MS) {
        vTaskDelay(pdMS_TO_TICKS(STEP_MS));
    }
    if (atomic_load(&s_bt_on)) {
        ESP_LOGW(TAG, "Bluetooth still on after %d ms", PAUSE_WAIT_MS);
        return false;
    }
    return true;
}

void lp_remote_resume(lp_remote_pause_t why)
{
    if (s_task == NULL) {
        return;
    }
    atomic_fetch_and(&s_pause, ~(unsigned)why);
    notify_task(EV_PAUSE);
}

bool lp_remote_read(lp_remote_status_t *status)
{
    if (status == NULL || s_task == NULL) {
        return false;
    }
    portENTER_CRITICAL(&s_mux);
    *status = s_status;
    portEXIT_CRITICAL(&s_mux);
    return true;
}

static void request(request_t what)
{
    atomic_store(&s_request, what);
    notify_task(EV_REQUEST);
}

void lp_remote_search(void)
{
    if (s_task == NULL) {
        return;
    }
    portENTER_CRITICAL(&s_mux);
    s_status.state = LP_REMOTE_SEARCHING;
    s_status.found_count = 0;
    portEXIT_CRITICAL(&s_mux);
    request(REQ_SEARCH);
}

void lp_remote_search_stop(void)
{
    if (s_task != NULL) {
        request(REQ_STOP);
    }
}

void lp_remote_pair(uint8_t index)
{
    if (s_task == NULL) {
        return;
    }
    bool ok = false;
    portENTER_CRITICAL(&s_mux);
    if (s_status.state == LP_REMOTE_SEARCHING && index < s_status.found_count) {
        s_status.state = LP_REMOTE_PAIRING;
        copy_name(s_status.name, s_status.found[index].name);
        ok = true;
    }
    portEXIT_CRITICAL(&s_mux);
    if (ok) {
        atomic_store(&s_pick, index);
        request(REQ_PAIR);
    }
}

void lp_remote_forget(void)
{
    if (s_task == NULL) {
        return;
    }
    set_state(LP_REMOTE_NONE, "");
    /* A search or a stop asked before it no longer applies. */
    atomic_store(&s_request, REQ_NONE);
    atomic_store(&s_forget, true);
    notify_task(EV_REQUEST);
}
