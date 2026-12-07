/* The Bluetooth remote: the reading timer that turns its presses into End turns, the Settings tile's caption and
 * Settings → Remote (see knowledge/domain/remote.md and screens.md). */
#include <string.h>

#include "lifepad/remote.h"
#include "lp_assets.h"
#include "ui_internal.h"

#define POLL_MS 100
#define CONTENT_X 40
#define CONTENT_W 400
#define TEXT_Y 104
#define BUTTON_Y 400
#define BUTTON_H 56
#define HALF_W 196
#define BUTTON_GAP 8
/* Searching and pairing: the caption, the list's label, then one row per remote found. */
#define LIST_LABEL_Y 150
#define LIST_Y 172
#define ROW_H 58
#define ROW_GAP 8
#define BAR_W 5
#define BAR_GAP 3
#define BAR_COUNT 3
#define BARS_H 16
/* Connected, waiting and paused: key and value rows, the test row and the note. */
#define KV_Y 104
#define KV_STEP 31
#define KV_ROWS 3
#define TEST_Y 214
#define NOTE_Y 286
#define FLASH_MS 600
#define FORGET_ARM_MS 3000
/* Signal bars: three above -60 dBm, two above -75, one below. */
#define RSSI_THREE (-60)
#define RSSI_TWO (-75)

typedef struct {
    lv_obj_t *button;
    lv_obj_t *name;
    lv_obj_t *sub;
    lv_obj_t *bars[BAR_COUNT];
} found_row_t;

typedef struct {
    lv_obj_t *key;
    lv_obj_t *value;
    lv_obj_t *line;
} kv_row_t;

static lp_remote_tracker_t s_tracker;
static lp_remote_status_t s_status;
static bool s_have_status;
/* The row tapped to pair, for its "Pairing..." line. */
static uint8_t s_picked;
static bool s_forget_armed;

static lv_obj_t *s_tile_label;
static lv_obj_t *s_screen;
static lv_obj_t *s_texts;
static lv_obj_t *s_caption;
static lv_obj_t *s_pair;
static lv_obj_t *s_pair_label;
static lv_obj_t *s_search;
static lv_obj_t *s_list_label;
static found_row_t s_found[LP_REMOTE_FOUND_MAX];
static uint8_t s_found_ctx[LP_REMOTE_FOUND_MAX];
static lv_obj_t *s_paired;
static kv_row_t s_rows[KV_ROWS];
static lv_obj_t *s_state_value;
static lv_obj_t *s_state_dot;
static lv_obj_t *s_state_label;
static lv_obj_t *s_test;
static lv_obj_t *s_test_title;
static lv_obj_t *s_test_sub;
static lv_obj_t *s_forget;
static lv_obj_t *s_forget_label;
static lv_timer_t *s_flash_timer;
static lv_timer_t *s_forget_timer;

static const lp_ui_platform_t *remote_platform(void)
{
    const lp_ui_platform_t *p = lpui_state.platform;
    return p != NULL && p->read_remote != NULL && p->remote_search != NULL && p->remote_search_stop != NULL &&
                   p->remote_pair != NULL && p->remote_forget != NULL
               ? p
               : NULL;
}

static bool is_searching(lp_remote_state_t state)
{
    return state == LP_REMOTE_SEARCHING || state == LP_REMOTE_PAIRING;
}

static bool is_paired(lp_remote_state_t state)
{
    return state == LP_REMOTE_CONNECTED || state == LP_REMOTE_WAITING || state == LP_REMOTE_PAUSED;
}

/* Whether the two statuses look the same on screen: the press counter is left out. */
static bool same_view(const lp_remote_status_t *a, const lp_remote_status_t *b)
{
    if (a->state != b->state || a->battery != b->battery || a->found_count != b->found_count ||
        strncmp(a->name, b->name, LP_REMOTE_NAME_SIZE) != 0) {
        return false;
    }
    for (uint8_t i = 0; i < a->found_count && i < LP_REMOTE_FOUND_MAX; i++) {
        if (a->found[i].rssi != b->found[i].rssi ||
            strncmp(a->found[i].name, b->found[i].name, LP_REMOTE_NAME_SIZE) != 0) {
            return false;
        }
    }
    return true;
}

static void refresh_tile(void)
{
    if (s_tile_label == NULL) {
        return;
    }
    lp_text_t caption = LP_TEXT_REMOTE_SUB_UNAVAILABLE;
    if (remote_platform() != NULL) {
        switch (s_status.state) {
        case LP_REMOTE_CONNECTED:
            caption = LP_TEXT_REMOTE_SUB_CONNECTED;
            break;
        case LP_REMOTE_WAITING:
            caption = LP_TEXT_REMOTE_SUB_ASLEEP;
            break;
        case LP_REMOTE_PAUSED:
            caption = LP_TEXT_REMOTE_SUB_PAUSED;
            break;
        default:
            caption = LP_TEXT_REMOTE_SUB_NONE;
            break;
        }
    }
    lpui_set_text(s_tile_label, caption);
}

/* ---------- Remote screen ---------- */

static void set_forget_armed(bool armed)
{
    s_forget_armed = armed;
    lv_obj_set_style_bg_color(s_forget, lv_color_hex(armed ? UI_DANGER : UI_SURFACE_2), 0);
    lv_obj_set_style_text_color(s_forget_label, lv_color_hex(armed ? UI_ON_DANGER : UI_DANGER), 0);
    lpui_set_text(s_forget_label, armed ? LP_TEXT_TAP_AGAIN : LP_TEXT_REMOTE_FORGET);
    if (armed) {
        lv_timer_reset(s_forget_timer);
        lv_timer_resume(s_forget_timer);
    } else {
        lv_timer_pause(s_forget_timer);
    }
}

static void set_flash(bool on)
{
    lv_obj_set_style_bg_color(s_test, lv_color_hex(on ? UI_ACCENT : UI_SURFACE), 0);
    lv_obj_set_style_text_color(s_test_title, lv_color_hex(on ? UI_ON_ACCENT : UI_TEXT), 0);
    lv_obj_set_style_text_color(s_test_sub, lv_color_hex(on ? UI_ON_ACCENT : UI_TEXT_2), 0);
    lpui_set_text(s_test_title, on ? LP_TEXT_REMOTE_RECEIVED : LP_TEXT_REMOTE_TEST);
    if (on) {
        lv_timer_reset(s_flash_timer);
        lv_timer_resume(s_flash_timer);
    } else {
        lv_timer_pause(s_flash_timer);
    }
}

static void show_bars(const found_row_t *row, int8_t rssi, bool dim)
{
    const uint8_t lit = rssi > RSSI_THREE ? 3u : rssi > RSSI_TWO ? 2u : 1u;
    for (uint8_t b = 0; b < BAR_COUNT; b++) {
        lv_obj_set_style_bg_color(row->bars[b], lv_color_hex(b < lit ? UI_TEXT_2 : UI_LINE), 0);
        lv_obj_set_style_bg_opa(row->bars[b], dim ? LV_OPA_40 : LV_OPA_COVER, 0);
    }
}

static void show_search(void)
{
    const bool pairing = s_status.state == LP_REMOTE_PAIRING;
    const uint8_t count = s_status.found_count < LP_REMOTE_FOUND_MAX ? s_status.found_count : LP_REMOTE_FOUND_MAX;
    lpui_set_text(s_list_label, pairing      ? LP_TEXT_REMOTE_NEARBY
                                : count > 0 ? LP_TEXT_REMOTE_NEARBY_SEARCHING
                                            : LP_TEXT_REMOTE_SEARCHING);
    for (uint8_t i = 0; i < LP_REMOTE_FOUND_MAX; i++) {
        const found_row_t *row = &s_found[i];
        lpui_set_flag(row->button, LV_OBJ_FLAG_HIDDEN, i >= count);
        if (i >= count) {
            continue;
        }
        const bool picked = pairing && i == s_picked;
        const bool off = pairing && !picked;
        lpui_set_text_fmt(row->name, "%s", s_status.found[i].name);
        lpui_set_flag(row->sub, LV_OBJ_FLAG_HIDDEN, !picked);
        if (picked) {
            lv_obj_align(row->name, LV_ALIGN_TOP_LEFT, 16, 9);
        } else {
            lv_obj_align(row->name, LV_ALIGN_LEFT_MID, 16, 0);
        }
        lpui_set_flag(row->button, LV_OBJ_FLAG_CLICKABLE, !pairing);
        lv_obj_set_state(row->button, LV_STATE_DISABLED, off);
        show_bars(row, s_status.found[i].rssi, off);
    }
}

static void show_paired(void)
{
    lpui_set_text(s_rows[0].key, LP_TEXT_REMOTE);
    lpui_set_text_fmt(s_rows[0].value, "%s", s_status.name);
    lpui_set_text(s_rows[1].key, LP_TEXT_REMOTE_STATE);
    const bool connected = s_status.state == LP_REMOTE_CONNECTED;
    lpui_set_flag(s_state_dot, LV_OBJ_FLAG_HIDDEN, !connected);
    lpui_set_text(s_state_label, connected                                ? LP_TEXT_REMOTE_SUB_CONNECTED
                                 : s_status.state == LP_REMOTE_PAUSED ? LP_TEXT_REMOTE_PAUSED_LONG
                                                                      : LP_TEXT_REMOTE_ASLEEP_LONG);
    lpui_set_text(s_rows[2].key, LP_TEXT_BATTERY);
    if (s_status.battery >= 0 && s_status.battery <= 100) {
        lpui_set_text_fmt(s_rows[2].value, lpui_text(LP_TEXT_BATTERY_PERCENT), (unsigned)s_status.battery);
    } else {
        lv_label_set_text(s_rows[2].value, "-");
    }
}

static void show_unpaired(bool available)
{
    const bool failed = s_status.state == LP_REMOTE_FAILED;
    lpui_set_flag(s_pair, LV_OBJ_FLAG_HIDDEN, !available);
    lpui_set_text(s_pair_label, failed ? LP_TEXT_REMOTE_TRY_AGAIN : LP_TEXT_REMOTE_PAIR);
    lv_obj_set_style_text_color(s_caption, lv_color_hex(failed && available ? UI_LOSS : UI_TEXT_2), 0);
    if (!available) {
        lpui_set_text(s_caption, LP_TEXT_REMOTE_NOTE_NONE);
    } else if (failed) {
        lpui_set_text_fmt(s_caption, lpui_text(LP_TEXT_REMOTE_FAILED),
                          s_status.name[0] != '\0' ? s_status.name : lpui_text(LP_TEXT_REMOTE));
    } else {
        lpui_set_text(s_caption, LP_TEXT_REMOTE_NOTE);
    }
}

/* Shows the last status read. Without the hooks, the screen only says the build has no Bluetooth. */
static void show_screen(void)
{
    if (s_screen == NULL) {
        return;
    }
    const bool available = remote_platform() != NULL;
    const lp_remote_state_t state = available ? s_status.state : LP_REMOTE_NONE;
    const bool searching = is_searching(state);
    const bool paired = is_paired(state);
    lpui_set_flag(s_texts, LV_OBJ_FLAG_HIDDEN, searching || paired);
    lpui_set_flag(s_pair, LV_OBJ_FLAG_HIDDEN, searching || paired);
    lpui_set_flag(s_search, LV_OBJ_FLAG_HIDDEN, !searching);
    lpui_set_flag(s_paired, LV_OBJ_FLAG_HIDDEN, !paired);
    if (searching) {
        show_search();
    } else if (paired) {
        show_paired();
    } else {
        show_unpaired(available);
    }
    if (!paired) {
        set_forget_armed(false);
        set_flash(false);
    }
}

static void on_flash_timeout(lv_timer_t *timer)
{
    (void)timer;
    set_flash(false);
}

static void on_forget_timeout(lv_timer_t *timer)
{
    (void)timer;
    set_forget_armed(false);
}

static void on_pair(lv_event_t *e)
{
    (void)e;
    const lp_ui_platform_t *p = remote_platform();
    if (p != NULL) {
        set_forget_armed(false);
        p->remote_search();
    }
}

static void on_pick(lv_event_t *e)
{
    const uint8_t index = *(const uint8_t *)lv_event_get_user_data(e);
    const lp_ui_platform_t *p = remote_platform();
    if (p == NULL || s_status.state != LP_REMOTE_SEARCHING || index >= s_status.found_count) {
        return;
    }
    s_picked = index;
    p->remote_pair(index);
}

static void on_cancel(lv_event_t *e)
{
    (void)e;
    const lp_ui_platform_t *p = remote_platform();
    if (p != NULL) {
        p->remote_search_stop();
    }
}

static void on_forget(lv_event_t *e)
{
    (void)e;
    const lp_ui_platform_t *p = remote_platform();
    if (p == NULL) {
        return;
    }
    if (!s_forget_armed) {
        set_forget_armed(true);
        return;
    }
    set_forget_armed(false);
    p->remote_forget();
}

/* Any way out of the screen stops a search, a pairing or a failure, so the remote paired before comes back. */
static void on_unload(lv_event_t *e)
{
    (void)e;
    /* Always: the copy of the status is up to one poll old, and a search asked just before would go on. */
    const lp_ui_platform_t *p = remote_platform();
    if (p != NULL) {
        p->remote_search_stop();
    }
    set_forget_armed(false);
    set_flash(false);
}

static void build_found_row(lv_obj_t *parent, uint8_t i)
{
    found_row_t *row = &s_found[i];
    s_found_ctx[i] = i;
    row->button = lpui_button(parent, UI_BTN_ROW, CONTENT_W, ROW_H, on_pick, &s_found_ctx[i]);
    lv_obj_set_pos(row->button, CONTENT_X, LIST_Y + i * (ROW_H + ROW_GAP));
    row->name = lpui_label(row->button, &lp_font_bold_16, UI_TEXT, "");
    lv_obj_set_width(row->name, CONTENT_W - 2 * 16 - BAR_COUNT * (BAR_W + BAR_GAP) - 16);
    lpui_label_dot(row->name);
    row->sub = lpui_label_text(row->button, &lp_font_caption_12, UI_ACCENT, LP_TEXT_REMOTE_PAIRING);
    lv_obj_set_pos(row->sub, 16, 32);
    lv_obj_t *bars = lpui_box(row->button, BAR_COUNT * BAR_W + (BAR_COUNT - 1) * BAR_GAP, BARS_H);
    lv_obj_align(bars, LV_ALIGN_RIGHT_MID, -16, 0);
    for (uint8_t b = 0; b < BAR_COUNT; b++) {
        const int32_t h = 6 + 5 * b;
        row->bars[b] = lpui_box(bars, BAR_W, h);
        lpui_fill(row->bars[b], UI_LINE, LV_OPA_COVER, 2);
        lv_obj_set_pos(row->bars[b], b * (BAR_W + BAR_GAP), BARS_H - h);
    }
}

static void build_paired(lv_obj_t *screen)
{
    s_paired = lpui_box(screen, LP_SCREEN_W, LP_SCREEN_H);
    for (uint8_t i = 0; i < KV_ROWS; i++) {
        const int32_t y = KV_Y + i * KV_STEP;
        s_rows[i].key = lpui_label(s_paired, &lp_font_bold_14, UI_TEXT_2, "");
        lv_obj_set_pos(s_rows[i].key, CONTENT_X + 2, y + 6);
        s_rows[i].line = lpui_box(s_paired, CONTENT_W, 1);
        lpui_fill(s_rows[i].line, UI_LINE, LV_OPA_COVER, 0);
        lv_obj_set_pos(s_rows[i].line, CONTENT_X, y + KV_STEP - 1);
        lpui_set_flag(s_rows[i].line, LV_OBJ_FLAG_HIDDEN, i + 1 >= KV_ROWS);
        if (i == 1) {
            /* The state's value: a dot while connected, then its text. */
            s_state_value = lpui_box(s_paired, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
            lv_obj_set_flex_flow(s_state_value, LV_FLEX_FLOW_ROW);
            lv_obj_set_flex_align(s_state_value, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
            lv_obj_set_style_pad_column(s_state_value, 6, 0);
            s_state_dot = lpui_box(s_state_value, 8, 8);
            lpui_fill(s_state_dot, UI_GAIN, LV_OPA_COVER, LV_RADIUS_CIRCLE);
            s_state_label = lpui_label(s_state_value, &lp_font_bold_14, UI_TEXT, "");
            lv_obj_align(s_state_value, LV_ALIGN_TOP_RIGHT, -(CONTENT_X + 2), y + 6);
            s_rows[i].value = s_state_label;
            continue;
        }
        s_rows[i].value = lpui_label(s_paired, &lp_font_bold_14, UI_TEXT, "");
        lv_obj_align(s_rows[i].value, LV_ALIGN_TOP_RIGHT, -(CONTENT_X + 2), y + 6);
    }
    /* Cut so a long name never runs into its key. */
    lv_obj_set_width(s_rows[0].value, CONTENT_W - 120);
    lv_obj_set_style_text_align(s_rows[0].value, LV_TEXT_ALIGN_RIGHT, 0);
    lpui_label_dot(s_rows[0].value);

    s_test = lpui_box(s_paired, CONTENT_W, ROW_H);
    lpui_fill(s_test, UI_SURFACE, LV_OPA_COVER, 14);
    lv_obj_set_pos(s_test, CONTENT_X, TEST_Y);
    s_test_title = lpui_label_text(s_test, &lp_font_bold_16, UI_TEXT, LP_TEXT_REMOTE_TEST);
    lv_obj_set_pos(s_test_title, 16, 9);
    s_test_sub = lpui_label_text(s_test, &lp_font_caption_12, UI_TEXT_2, LP_TEXT_REMOTE_TEST_SUB);
    lv_obj_set_pos(s_test_sub, 16, 32);

    lv_obj_t *note = lpui_label_text(s_paired, &lp_font_bold_14, UI_TEXT_2, LP_TEXT_REMOTE_TABLE_NOTE);
    lv_obj_set_width(note, CONTENT_W);
    lv_label_set_long_mode(note, LV_LABEL_LONG_WRAP);
    lv_obj_set_pos(note, CONTENT_X, NOTE_Y);

    s_forget = lpui_button(s_paired, UI_BTN_SECONDARY, HALF_W, BUTTON_H, on_forget, NULL);
    lv_obj_set_pos(s_forget, CONTENT_X, BUTTON_Y);
    s_forget_label = lpui_button_text(s_forget, &lp_font_bold_16, "");
    lv_obj_t *another = lpui_button(s_paired, UI_BTN_SECONDARY, HALF_W, BUTTON_H, on_pair, NULL);
    lv_obj_set_pos(another, CONTENT_X + HALF_W + BUTTON_GAP, BUTTON_Y);
    lpui_button_text_id(another, &lp_font_bold_16, LP_TEXT_REMOTE_PAIR_ANOTHER);
}

void lpui_remote_build(lv_obj_t *screen, lv_event_cb_t on_back)
{
    s_screen = screen;
    lpui_sub_header(screen, LP_TEXT_REMOTE, on_back);
    lv_obj_add_event_cb(screen, on_unload, LV_EVENT_SCREEN_UNLOAD_START, NULL);

    /* A column, so the caption stays under the text whatever its length in each language. */
    s_texts = lpui_box(screen, CONTENT_W, LV_SIZE_CONTENT);
    lv_obj_set_pos(s_texts, CONTENT_X, TEXT_Y);
    lv_obj_set_flex_flow(s_texts, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(s_texts, 20, 0);
    lv_obj_t *text = lpui_label_text(s_texts, &lp_font_bold_16, UI_TEXT, LP_TEXT_REMOTE_TEXT);
    lv_obj_set_width(text, CONTENT_W);
    lv_label_set_long_mode(text, LV_LABEL_LONG_WRAP);
    s_caption = lpui_label_text(s_texts, &lp_font_bold_14, UI_TEXT_2, LP_TEXT_REMOTE_NOTE);
    lv_obj_set_width(s_caption, CONTENT_W);
    lv_label_set_long_mode(s_caption, LV_LABEL_LONG_WRAP);
    s_pair = lpui_button(screen, UI_BTN_PRIMARY, CONTENT_W, BUTTON_H, on_pair, NULL);
    lv_obj_set_pos(s_pair, CONTENT_X, BUTTON_Y);
    s_pair_label = lpui_button_text_id(s_pair, &lp_font_bold_18, LP_TEXT_REMOTE_PAIR);

    s_search = lpui_box(screen, LP_SCREEN_W, LP_SCREEN_H);
    lv_obj_t *wake = lpui_label_text(s_search, &lp_font_bold_14, UI_TEXT_2, LP_TEXT_REMOTE_WAKE);
    lv_obj_set_width(wake, CONTENT_W);
    lv_label_set_long_mode(wake, LV_LABEL_LONG_WRAP);
    lv_obj_set_pos(wake, CONTENT_X, TEXT_Y);
    s_list_label = lpui_label_text(s_search, &lp_font_caption_12, UI_TEXT_2, LP_TEXT_REMOTE_SEARCHING);
    lv_obj_set_pos(s_list_label, CONTENT_X, LIST_LABEL_Y);
    for (uint8_t i = 0; i < LP_REMOTE_FOUND_MAX; i++) {
        build_found_row(s_search, i);
    }
    lv_obj_t *cancel = lpui_button(s_search, UI_BTN_SECONDARY, CONTENT_W, BUTTON_H, on_cancel, NULL);
    lv_obj_set_pos(cancel, CONTENT_X, BUTTON_Y);
    lpui_button_text_id(cancel, &lp_font_bold_18, LP_TEXT_CANCEL);

    build_paired(screen);
    s_flash_timer = lv_timer_create(on_flash_timeout, FLASH_MS, NULL);
    lv_timer_pause(s_flash_timer);
    s_forget_timer = lv_timer_create(on_forget_timeout, FORGET_ARM_MS, NULL);
    lv_timer_pause(s_forget_timer);
    show_screen();
}

void lpui_remote_refresh(void)
{
    show_screen();
    refresh_tile();
}

void lpui_remote_set_status_label(lv_obj_t *label)
{
    s_tile_label = label;
    refresh_tile();
}

/* ---------- Presses ---------- */

static void on_press(void)
{
    /* A press is activity, as a touch is: it wakes the screen and undoes a dim. */
    lpui_wake();
    lv_display_trigger_activity(NULL);
    if (s_screen != NULL && lv_screen_active() == s_screen) {
        set_flash(true);
        return;
    }
    lpui_table_remote_end_turn();
}

static void on_poll(lv_timer_t *timer)
{
    (void)timer;
    const lp_ui_platform_t *p = remote_platform();
    lp_remote_status_t status;
    if (p == NULL || !p->read_remote(&status)) {
        return;
    }
    status.name[LP_REMOTE_NAME_SIZE - 1] = '\0';
    for (uint8_t i = 0; i < LP_REMOTE_FOUND_MAX; i++) {
        status.found[i].name[LP_REMOTE_NAME_SIZE - 1] = '\0';
    }
    const bool changed = !s_have_status || !same_view(&status, &s_status);
    s_status = status;
    s_have_status = true;
    if (changed) {
        refresh_tile();
        if (s_screen != NULL && lv_screen_active() == s_screen) {
            show_screen();
        }
    }
    if (lp_remote_take(&s_tracker, status.presses, lv_tick_get()) && !lpui_power_is_off()) {
        on_press();
    }
}

void lpui_remote_start(void)
{
    lp_remote_tracker_init(&s_tracker);
    const lp_ui_platform_t *p = remote_platform();
    if (p == NULL) {
        refresh_tile();
        return;
    }
    on_poll(NULL);
    lv_timer_create(on_poll, POLL_MS, NULL);
}
