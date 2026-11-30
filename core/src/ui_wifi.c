/* Settings → Wi-Fi: the board's own network for the companion page, up only while this screen is shown, and the
 * functions the page's server calls (see knowledge/architecture/companion.md and screens.md). */
#include <string.h>

#include "lifepad/backup.h"
#include "lifepad/export.h"
#include "lp_assets.h"
#include "ui_internal.h"

#define CONTENT_X 40
#define CONTENT_W 400
#define COLUMN_W 196
#define COLUMN_GAP 8
#define TILE 140
/* 116 px holds a 29-module code (version 3, the join text) at 4 px a module, leaving a 12 px quiet zone. */
#define QR_SIZE 116
#define STEP_Y 92
#define TILE_Y 114
#define VALUE_Y 262
#define BUTTON_Y 400
#define BUTTON_H 56
/* Same password every time: a Settings switch row, 12 px above Turn on Wi-Fi. */
#define SAME_ROW_H 58
#define SAME_ROW_Y (BUTTON_Y - 12 - SAME_ROW_H)
#define POLL_MS 1000
/* The update's layout: title, caption, percent over the bar, and the note at the bottom. */
#define UPDATE_TITLE_Y 118
#define UPDATE_CAPTION_Y 162
#define UPDATE_PERCENT_Y 226
#define UPDATE_BAR_Y 254
#define UPDATE_BAR_H 14
#define UPDATE_NOTE_BOTTOM 40
/* The note above Turn off ends here, so a two-line failure grows upwards. */
#define OFF_NOTE_BOTTOM (LP_SCREEN_H - BUTTON_Y + 12)

/* What the screen shows; the platform's state while Wi-Fi runs, otherwise how the last session ended. */
typedef enum {
    SHOW_OFF,
    SHOW_STARTING,
    SHOW_ON,
    SHOW_FAILED,
    SHOW_TIMEOUT,
    SHOW_UPDATING, /* on, with an update running or restarting */
} show_t;

static lv_obj_t *s_status;
static lv_obj_t *s_back;
static lv_obj_t *s_update;
static lv_obj_t *s_update_title;
static lv_obj_t *s_update_caption;
static lv_obj_t *s_update_percent;
static lv_obj_t *s_update_fill;
static lv_obj_t *s_text;
static lv_obj_t *s_note;
static lv_obj_t *s_on_button;
static lv_obj_t *s_on_label;
static lv_obj_t *s_off_button;
static lv_obj_t *s_off_note;
static lv_obj_t *s_same_row;
static lv_obj_t *s_same_switch;
static lv_obj_t *s_password_caption;
static lv_obj_t *s_chip;
static lv_obj_t *s_chip_label;
static lv_obj_t *s_columns;
static lv_obj_t *s_join_qr;
static lv_obj_t *s_open_qr;
static lv_obj_t *s_name;
static lv_obj_t *s_password;
static lv_obj_t *s_url;
static lv_timer_t *s_poll;
static show_t s_show = SHOW_OFF;
/* The texts the codes were last drawn from, so an unchanged status does not redraw them every second. */
static char s_join_text[96];
static char s_url_text[LP_WIFI_URL_SIZE];

static const lp_ui_platform_t *wifi_platform(void)
{
    const lp_ui_platform_t *p = lpui_state.platform;
    return p != NULL && p->wifi_start != NULL && p->wifi_stop != NULL && p->read_wifi != NULL ? p : NULL;
}

/* The platform, when it also offers Same password every time. */
static const lp_ui_platform_t *same_platform(void)
{
    const lp_ui_platform_t *p = wifi_platform();
    return p != NULL && p->wifi_same != NULL ? p : NULL;
}

static void refresh_status(void)
{
    if (s_status != NULL) {
        lpui_set_text(s_status, wifi_platform() != NULL ? LP_TEXT_WIFI_SUB_OFF : LP_TEXT_WIFI_SUB_NONE);
    }
}

static void set_qr(lv_obj_t *qr, char *last, size_t last_size, const char *text)
{
    if (strcmp(last, text) == 0) {
        return;
    }
    const size_t len = strlen(text);
    if (len >= last_size) {
        return;
    }
    if (lv_qrcode_update(qr, text, (uint32_t)len) == LV_RESULT_OK) {
        memcpy(last, text, len + 1);
    }
}

/* The address as people type it: without "http://" and the final slash. */
static const char *shown_url(const char *url, char *out, size_t size)
{
    static const char scheme[] = "http://";
    const char *start = strncmp(url, scheme, sizeof scheme - 1) == 0 ? url + sizeof scheme - 1 : url;
    size_t len = strlen(start);
    if (len > 0 && start[len - 1] == '/') {
        len--;
    }
    if (len >= size) {
        len = size - 1;
    }
    memcpy(out, start, len);
    out[len] = '\0';
    return out;
}

static void show_phones(uint8_t phones)
{
    if (phones == 0) {
        lpui_set_text(s_chip_label, LP_TEXT_WIFI_NO_PHONES);
    } else {
        lpui_set_text_fmt(s_chip_label, lpui_text(phones == 1 ? LP_TEXT_WIFI_PHONE_ONE : LP_TEXT_WIFI_PHONE_MANY),
                          (unsigned)phones);
    }
}

static lp_text_t update_failure(lp_update_error_t error)
{
    switch (error) {
    case LP_UPDATE_NOT_LIFEPAD:
        return LP_TEXT_UPDATE_NOT_LIFEPAD;
    case LP_UPDATE_BAD_IMAGE:
        return LP_TEXT_UPDATE_BAD_IMAGE;
    case LP_UPDATE_TOO_BIG:
        return LP_TEXT_UPDATE_TOO_BIG;
    case LP_UPDATE_TOO_OLD:
        return LP_TEXT_UPDATE_TOO_OLD;
    case LP_UPDATE_LOST:
        return LP_TEXT_UPDATE_LOST;
    default:
        return LP_TEXT_UPDATE_FLASH;
    }
}

static void show_update(const lp_update_status_t *update)
{
    const bool restarting = update->state == LP_UPDATE_RESTARTING;
    const unsigned percent = restarting ? 100u : update->percent > 100 ? 100u : update->percent;
    lpui_set_text_fmt(s_update_title, lpui_text(restarting ? LP_TEXT_UPDATE_RESTARTING : LP_TEXT_UPDATE_TITLE),
                      update->version);
    lpui_set_text(s_update_caption, restarting ? LP_TEXT_UPDATE_DONE : LP_TEXT_UPDATE_SENDING);
    lpui_set_text_fmt(s_update_percent, lpui_text(LP_TEXT_UPDATE_PERCENT), percent);
    const int32_t width = (int32_t)(CONTENT_W * percent / 100u);
    /* Narrower than its height, the round fill would not read as a bar. */
    lpui_set_flag(s_update_fill, LV_OBJ_FLAG_HIDDEN, width < UPDATE_BAR_H);
    lv_obj_set_width(s_update_fill, width < UPDATE_BAR_H ? UPDATE_BAR_H : width);
}

/* The switch follows what the platform reports, so it matches the board's NVS even if a change could not be made. */
static void show_same(bool starting)
{
    const lp_ui_platform_t *p = same_platform();
    lp_wifi_status_t status;
    if (p == NULL || !p->read_wifi(&status)) {
        return;
    }
    lv_obj_set_state(s_same_switch, LV_STATE_CHECKED, status.same);
    lpui_set_flag(s_same_row, LV_OBJ_FLAG_CLICKABLE, !starting);
    lv_obj_set_state(s_same_row, LV_STATE_DISABLED, starting);
}

/* The note above Turn off: the timeout reminder, or why the last update failed. */
static void show_off_note(const lp_update_status_t *update)
{
    if (update->state == LP_UPDATE_FAILED) {
        lpui_set_text_fmt(s_off_note, lpui_text(update_failure(update->error)), UI_VERSION);
        lv_obj_set_style_text_color(s_off_note, lv_color_hex(UI_LOSS), 0);
    } else {
        lpui_set_text(s_off_note, LP_TEXT_WIFI_OFF_NOTE);
        lv_obj_set_style_text_color(s_off_note, lv_color_hex(UI_TEXT_2), 0);
    }
}

static void show(show_t what, const lp_wifi_status_t *status)
{
    s_show = what;
    const bool updating = what == SHOW_UPDATING;
    const bool on = what == SHOW_ON;
    const bool available = wifi_platform() != NULL;
    lpui_set_flag(s_back, LV_OBJ_FLAG_HIDDEN, updating);
    lpui_set_flag(s_update, LV_OBJ_FLAG_HIDDEN, !updating);
    lpui_set_flag(s_columns, LV_OBJ_FLAG_HIDDEN, !on);
    lpui_set_flag(s_chip, LV_OBJ_FLAG_HIDDEN, !on && !updating);
    lpui_set_flag(s_off_button, LV_OBJ_FLAG_HIDDEN, !on);
    lpui_set_flag(s_off_note, LV_OBJ_FLAG_HIDDEN, !on);
    lpui_set_flag(s_text, LV_OBJ_FLAG_HIDDEN, on || updating);
    lpui_set_flag(s_note, LV_OBJ_FLAG_HIDDEN, on || updating);
    lpui_set_flag(s_on_button, LV_OBJ_FLAG_HIDDEN, on || updating || !available);
    lpui_set_flag(s_same_row, LV_OBJ_FLAG_HIDDEN, on || updating || same_platform() == NULL);
    if (updating && status != NULL) {
        show_update(&status->update);
        show_phones(status->phones);
        return;
    }
    if (on && status != NULL) {
        char join[sizeof s_join_text];
        char address[LP_WIFI_URL_SIZE];
        if (lp_wifi_join_qr(status->name, status->password, join, sizeof join) > 0) {
            set_qr(s_join_qr, s_join_text, sizeof s_join_text, join);
        }
        set_qr(s_open_qr, s_url_text, sizeof s_url_text, status->url);
        lpui_set_text_fmt(s_name, "%s", status->name);
        lpui_set_text_fmt(s_password, "%s", status->password);
        lpui_set_text(s_password_caption, status->same ? LP_TEXT_WIFI_PASSWORD_SAME : LP_TEXT_WIFI_PASSWORD);
        lpui_set_text_fmt(s_url, "%s", shown_url(status->url, address, sizeof address));
        show_phones(status->phones);
        show_off_note(&status->update);
        return;
    }
    lp_text_t note = LP_TEXT_WIFI_NOTE;
    uint32_t note_color = UI_TEXT_2;
    if (!available) {
        note = LP_TEXT_WIFI_NOTE_NONE;
    } else if (what == SHOW_FAILED) {
        note = LP_TEXT_WIFI_FAILED;
        note_color = UI_LOSS;
    } else if (what == SHOW_TIMEOUT) {
        note = LP_TEXT_WIFI_TIMEOUT;
        note_color = UI_ACCENT;
    }
    lpui_set_text(s_note, note);
    lv_obj_set_style_text_color(s_note, lv_color_hex(note_color), 0);
    lpui_set_text(s_on_label, what == SHOW_STARTING ? LP_TEXT_WIFI_STARTING
                              : what == SHOW_FAILED ? LP_TEXT_WIFI_TRY_AGAIN
                                                    : LP_TEXT_WIFI_TURN_ON);
    lpui_set_flag(s_on_button, LV_OBJ_FLAG_CLICKABLE, what != SHOW_STARTING);
    lv_obj_set_state(s_on_button, LV_STATE_DISABLED, what == SHOW_STARTING);
    show_same(what == SHOW_STARTING);
}

static void stop(show_t then)
{
    const lp_ui_platform_t *p = wifi_platform();
    if (p != NULL && s_show != SHOW_OFF && s_show != SHOW_FAILED && s_show != SHOW_TIMEOUT) {
        p->wifi_stop();
    }
    lv_timer_pause(s_poll);
    show(then, NULL);
}

static void on_poll(lv_timer_t *timer)
{
    (void)timer;
    const lp_ui_platform_t *p = wifi_platform();
    lp_wifi_status_t status;
    if (p == NULL || !p->read_wifi(&status)) {
        return;
    }
    switch (status.state) {
    case LP_WIFI_ON:
        if (status.update.state == LP_UPDATE_RUNNING || status.update.state == LP_UPDATE_RESTARTING) {
            show(SHOW_UPDATING, &status);
        } else if (status.idle_s >= LP_WIFI_IDLE_OFF_S) {
            stop(SHOW_TIMEOUT);
        } else {
            show(SHOW_ON, &status);
        }
        break;
    case LP_WIFI_FAILED:
        lv_timer_pause(s_poll);
        show(SHOW_FAILED, NULL);
        break;
    case LP_WIFI_OFF:
        /* Stopped by the host itself: shown as off, like a stop from here. */
        if (s_show != SHOW_STARTING) {
            lv_timer_pause(s_poll);
            show(SHOW_OFF, NULL);
        }
        break;
    default:
        break;
    }
}

static void on_turn_on(lv_event_t *e)
{
    (void)e;
    const lp_ui_platform_t *p = wifi_platform();
    if (p == NULL || s_show == SHOW_STARTING || s_show == SHOW_ON) {
        return;
    }
    if (!p->wifi_start()) {
        show(SHOW_FAILED, NULL);
        return;
    }
    show(SHOW_STARTING, NULL);
    lv_timer_reset(s_poll);
    lv_timer_resume(s_poll);
}

static void on_same(lv_event_t *e)
{
    (void)e;
    const lp_ui_platform_t *p = same_platform();
    if (p == NULL || s_show == SHOW_STARTING || s_show == SHOW_ON || s_show == SHOW_UPDATING) {
        return;
    }
    p->wifi_same(!lv_obj_has_state(s_same_switch, LV_STATE_CHECKED));
    show_same(false);
}

static void on_turn_off(lv_event_t *e)
{
    (void)e;
    stop(SHOW_OFF);
}

/* Any way out of the screen turns Wi-Fi off. While an update runs the screen has no way out (no back button). */
static void on_unload(lv_event_t *e)
{
    (void)e;
    if (s_show == SHOW_STARTING || s_show == SHOW_ON) {
        stop(SHOW_OFF);
    }
}

static lv_obj_t *add_column(lv_obj_t *parent, int32_t x, const char *number, lp_text_t step, lv_obj_t **qr)
{
    lv_obj_t *num = lpui_label(parent, &lp_font_bold_14, UI_ACCENT, number);
    lv_obj_set_pos(num, x, STEP_Y);
    lv_obj_t *label = lpui_label_text(parent, &lp_font_bold_14, UI_TEXT_2, step);
    lv_obj_align_to(label, num, LV_ALIGN_OUT_RIGHT_MID, 4, 0);

    lv_obj_t *tile = lpui_box(parent, TILE, TILE);
    lpui_fill(tile, 0xffffff, LV_OPA_COVER, 14);
    lv_obj_set_pos(tile, x + (COLUMN_W - TILE) / 2, TILE_Y);
    *qr = lv_qrcode_create(tile);
    lv_qrcode_set_size(*qr, QR_SIZE);
    lv_qrcode_set_dark_color(*qr, lv_color_hex(UI_BG));
    lv_qrcode_set_light_color(*qr, lv_color_white());
    lv_obj_center(*qr);

    lv_obj_t *value = lpui_label(parent, &lp_font_bold_18, UI_TEXT, "");
    lv_obj_set_width(value, COLUMN_W);
    lv_obj_set_style_text_align(value, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(value, x, VALUE_Y);
    return value;
}

void lpui_wifi_build(lv_obj_t *screen, lv_event_cb_t on_back)
{
    lpui_sub_header(screen, LP_TEXT_WIFI, on_back);
    /* lpui_sub_header makes the back button first; an update hides it. */
    s_back = lv_obj_get_child(screen, 0);
    lv_obj_add_event_cb(screen, on_unload, LV_EVENT_SCREEN_UNLOAD_START, NULL);

    /* A column, so the note stays under the text whatever its length in each language. */
    lv_obj_t *texts = lpui_box(screen, CONTENT_W, LV_SIZE_CONTENT);
    lv_obj_set_pos(texts, CONTENT_X, 104);
    lv_obj_set_flex_flow(texts, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(texts, 20, 0);
    s_text = lpui_label_text(texts, &lp_font_bold_16, UI_TEXT, LP_TEXT_WIFI_TEXT);
    lv_obj_set_width(s_text, CONTENT_W);
    lv_label_set_long_mode(s_text, LV_LABEL_LONG_WRAP);
    s_note = lpui_label_text(texts, &lp_font_bold_14, UI_TEXT_2, LP_TEXT_WIFI_NOTE);
    lv_obj_set_width(s_note, CONTENT_W);
    lv_label_set_long_mode(s_note, LV_LABEL_LONG_WRAP);
    s_on_button = lpui_button(screen, UI_BTN_PRIMARY, CONTENT_W, BUTTON_H, on_turn_on, NULL);
    lv_obj_set_pos(s_on_button, CONTENT_X, BUTTON_Y);
    s_on_label = lpui_button_text_id(s_on_button, &lp_font_bold_18, LP_TEXT_WIFI_TURN_ON);

    /* The whole row is the touch target; the switch only shows the state. */
    s_same_row = lpui_button(screen, UI_BTN_ROW, CONTENT_W, SAME_ROW_H, on_same, NULL);
    lv_obj_set_pos(s_same_row, CONTENT_X, SAME_ROW_Y);
    lv_obj_t *same_name = lpui_label_text(s_same_row, &lp_font_bold_16, UI_TEXT, LP_TEXT_WIFI_SAME);
    lv_obj_set_pos(same_name, 16, 9);
    lv_obj_t *same_sub = lpui_label_text(s_same_row, &lp_font_caption_12, UI_TEXT_2, LP_TEXT_WIFI_SAME_SUB);
    lv_obj_set_pos(same_sub, 16, 32);
    s_same_switch = lpui_switch(s_same_row, false);
    lv_obj_align(s_same_switch, LV_ALIGN_RIGHT_MID, -16, 0);

    s_chip = lpui_box(screen, LV_SIZE_CONTENT, 32);
    lpui_fill(s_chip, UI_SURFACE_2, LV_OPA_COVER, LV_RADIUS_CIRCLE);
    lv_obj_set_style_pad_hor(s_chip, 12, 0);
    lv_obj_set_flex_flow(s_chip, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(s_chip, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(s_chip, 8, 0);
    lv_obj_t *dot = lpui_box(s_chip, 8, 8);
    lpui_fill(dot, UI_GAIN, LV_OPA_COVER, LV_RADIUS_CIRCLE);
    s_chip_label = lpui_label(s_chip, &lp_font_bold_14, UI_TEXT, "");
    lv_obj_align(s_chip, LV_ALIGN_TOP_RIGHT, -CONTENT_X, 36);

    s_columns = lpui_box(screen, LP_SCREEN_W, LP_SCREEN_H);
    s_name = add_column(s_columns, CONTENT_X, "1", LP_TEXT_WIFI_JOIN, &s_join_qr);
    s_password_caption = lpui_label_text(s_columns, &lp_font_caption_12, UI_TEXT_2, LP_TEXT_WIFI_PASSWORD);
    lv_obj_set_width(s_password_caption, COLUMN_W);
    lv_obj_set_style_text_align(s_password_caption, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(s_password_caption, CONTENT_X, VALUE_Y + 26);
    s_password = lpui_label(s_columns, &lp_font_bold_18, UI_TEXT, "");
    lv_obj_set_width(s_password, COLUMN_W);
    lv_obj_set_style_text_align(s_password, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(s_password, CONTENT_X, VALUE_Y + 42);
    s_url = add_column(s_columns, CONTENT_X + COLUMN_W + COLUMN_GAP, "2", LP_TEXT_WIFI_OPEN, &s_open_qr);

    s_off_note = lpui_label_text(screen, &lp_font_bold_14, UI_TEXT_2, LP_TEXT_WIFI_OFF_NOTE);
    lv_obj_set_width(s_off_note, CONTENT_W);
    lv_label_set_long_mode(s_off_note, LV_LABEL_LONG_WRAP);
    lv_obj_align(s_off_note, LV_ALIGN_BOTTOM_LEFT, CONTENT_X, -OFF_NOTE_BOTTOM);
    s_off_button = lpui_button(screen, UI_BTN_SECONDARY, CONTENT_W, BUTTON_H, on_turn_off, NULL);
    lv_obj_set_pos(s_off_button, CONTENT_X, BUTTON_Y);
    lpui_button_text_id(s_off_button, &lp_font_bold_18, LP_TEXT_WIFI_TURN_OFF);

    s_update = lpui_box(screen, LP_SCREEN_W, LP_SCREEN_H);
    s_update_title = lpui_label(s_update, &lp_font_value_28, UI_TEXT, "");
    lv_obj_set_pos(s_update_title, CONTENT_X, UPDATE_TITLE_Y);
    s_update_caption = lpui_label(s_update, &lp_font_bold_14, UI_TEXT_2, "");
    lv_obj_set_pos(s_update_caption, CONTENT_X, UPDATE_CAPTION_Y);
    s_update_percent = lpui_label(s_update, &lp_font_bold_18, UI_TEXT, "");
    lv_obj_set_width(s_update_percent, CONTENT_W);
    lv_obj_set_style_text_align(s_update_percent, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_pos(s_update_percent, CONTENT_X, UPDATE_PERCENT_Y);
    lv_obj_t *track = lpui_box(s_update, CONTENT_W, UPDATE_BAR_H);
    lpui_fill(track, UI_SURFACE_2, LV_OPA_COVER, LV_RADIUS_CIRCLE);
    lv_obj_set_pos(track, CONTENT_X, UPDATE_BAR_Y);
    s_update_fill = lpui_box(track, UPDATE_BAR_H, UPDATE_BAR_H);
    lpui_fill(s_update_fill, UI_ACCENT, LV_OPA_COVER, LV_RADIUS_CIRCLE);
    lv_obj_t *note = lpui_label_text(s_update, &lp_font_bold_14, UI_TEXT_2, LP_TEXT_UPDATE_NOTE);
    lv_obj_set_width(note, CONTENT_W);
    lv_label_set_long_mode(note, LV_LABEL_LONG_WRAP);
    lv_obj_align(note, LV_ALIGN_BOTTOM_LEFT, CONTENT_X, -UPDATE_NOTE_BOTTOM);

    s_poll = lv_timer_create(on_poll, POLL_MS, NULL);
    lv_timer_pause(s_poll);
    show(SHOW_OFF, NULL);
}

void lpui_wifi_refresh(void)
{
    if (s_show != SHOW_STARTING && s_show != SHOW_ON && s_show != SHOW_UPDATING) {
        show(s_show, NULL);
    }
}

void lpui_wifi_set_status_label(lv_obj_t *label)
{
    s_status = label;
    refresh_status();
}

bool lpui_wifi_is_on(void)
{
    return s_show == SHOW_STARTING || s_show == SHOW_ON || s_show == SHOW_UPDATING;
}

/* ---------- Companion page access ---------- */

size_t lp_ui_settings_text(char *out, size_t size)
{
    return lpui_state.settings != NULL ? lp_backup_write(out, size, lpui_state.settings) : 0;
}

bool lp_ui_apply_settings_text(const char *text)
{
    lp_settings_t settings;
    if (lpui_state.settings == NULL || !lp_backup_read(text, &settings)) {
        return false;
    }
    *lpui_state.settings = settings;
    lpui_apply_settings();
    return true;
}

size_t lp_ui_records_json(char *out, size_t size)
{
    return lpui_state.settings != NULL ? lp_export_records(out, size, lpui_records_current()) : 0;
}

size_t lp_ui_game_json(char *out, size_t size)
{
    if (lpui_state.game == NULL || !lpui_state.in_game) {
        return 0;
    }
    return lp_export_game(out, size, lpui_state.game, lpui_state.format, lpui_state.stats, lpui_state.settings);
}

lp_language_t lp_ui_language(void)
{
    return lpui_state.settings != NULL ? lpui_state.settings->language : LP_LANGUAGE_ENGLISH;
}
