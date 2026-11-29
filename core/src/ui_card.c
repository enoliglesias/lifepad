/* The microSD card as the UI sees it: the settings backup (knowledge/domain/backup.md), the game archive
 * (knowledge/domain/archive.md), the microSD card sub-screen and the restore offer at boot. */
#include "ui_internal.h"

#include <string.h>

#include "lifepad/archive.h"
#include "lifepad/backup.h"

#define CONTENT_X 40
#define CONTENT_W 400
#define KV_Y 110
#define KV_STEP 31
#define KV_ROWS 4
#define NOTE_GAP 14
#define BUTTON_Y 396
#define RESTORE_ARM_MS 3000
/* Names listed on the screen and the offer before "+N". */
#define NAMES_SHOWN 3
#define NAMES_TEXT_SIZE (NAMES_SHOWN * (LP_NAME_SIZE + 2) + 8)
#define OFFER_X 20
#define OFFER_Y 96
#define OFFER_W (LP_SCREEN_W - 2 * OFFER_X)
#define OFFER_PAD 20
#define OFFER_BUTTON_GAP 10
/* Where the board keeps the archive, from the card's root; the simulator's card folder has the same layout. */
#define ARCHIVE_PATH "lifepad/GAMES.CSV"

typedef struct {
    lv_obj_t *key;
    lv_obj_t *value;
    lv_obj_t *line;
} kv_row_t;

/* The settings on the card: read at boot, then the last copy handed to the host. */
static lp_settings_t s_card;
static bool s_card_valid;
/* The card holds a copy this build cannot read (a newer firmware's, a damaged or cut one): kept until a change. */
static bool s_card_unreadable;
/* The text the card holds or is about to: a check writes when the settings' text differs. "" makes the next
 * check write, for a card with no readable copy. */
static char s_reference[LP_BACKUP_TEXT_MAX];
static char s_text[LP_BACKUP_TEXT_MAX];
static char s_card_text[LP_BACKUP_TEXT_MAX];
static bool s_offer;

static lv_obj_t *s_status;
static kv_row_t s_rows[KV_ROWS];
static lv_obj_t *s_note;
static lv_obj_t *s_restore;
static lv_obj_t *s_restore_label;
static lv_timer_t *s_restore_timer;
static bool s_restore_armed;
static lv_obj_t *s_offer_scrim;
static lv_obj_t *s_offer_sheet;
static lv_obj_t *s_offer_text;

static bool has_card(void)
{
    return lpui_state.platform != NULL && lpui_state.platform->save_backup != NULL;
}

/* Compared as text, since struct padding may differ between equal settings. */
static bool card_differs(void)
{
    return s_card_valid && lp_backup_write(s_text, sizeof s_text, lpui_state.settings) > 0 &&
           lp_backup_write(s_card_text, sizeof s_card_text, &s_card) > 0 && strcmp(s_text, s_card_text) != 0;
}

/* "ANA, LUIS, MARTA +2", or None. */
static const char *names_text(const lp_settings_t *settings, char buf[NAMES_TEXT_SIZE])
{
    size_t used = 0;
    unsigned shown = 0;
    unsigned more = 0;
    buf[0] = '\0';
    for (uint8_t slot = 0; slot < LP_NAME_SLOTS; slot++) {
        const char *name = lp_settings_name(settings, slot);
        if (name[0] == '\0') {
            continue;
        }
        if (shown == NAMES_SHOWN) {
            more++;
            continue;
        }
        const int n = lv_snprintf(buf + used, NAMES_TEXT_SIZE - used, "%s%s", shown > 0 ? ", " : "", name);
        if (n < 0 || (size_t)n >= NAMES_TEXT_SIZE - used) {
            buf[used] = '\0';
            break;
        }
        used += (size_t)n;
        shown++;
    }
    if (shown == 0) {
        return lpui_text(LP_TEXT_NONE);
    }
    if (more > 0) {
        lv_snprintf(buf + used, NAMES_TEXT_SIZE - used, " +%u", more);
    }
    return buf;
}

static void refresh_status(void)
{
    if (s_status == NULL) {
        return;
    }
    lp_text_t status = LP_TEXT_CARD_SUB_NO_CARD;
    if (has_card()) {
        status = s_card_unreadable ? LP_TEXT_CARD_SUB_UNREADABLE
                 : !s_card_valid    ? LP_TEXT_CARD_SUB_NO_COPY
                 : card_differs() ? LP_TEXT_CARD_SUB_DIFFERS
                                  : LP_TEXT_CARD_SUB_SAME;
    }
    lpui_set_text(s_status, status);
}

/* ---------- Backup and archive ---------- */

void lpui_card_load(bool settings_loaded)
{
    const lp_ui_platform_t *platform = lpui_state.platform;
    s_reference[0] = '\0';
    if (platform == NULL || platform->load_backup == NULL || !platform->load_backup(s_text, sizeof s_text)) {
        return;
    }
    s_text[sizeof s_text - 1] = '\0';
    s_card_valid = lp_backup_read(s_text, &s_card);
    s_card_unreadable = !s_card_valid;
    /* Not written at boot: the card may hold another pad's settings, kept until restored or replaced, or a copy this
     * build cannot read, kept until a change made here replaces it. */
    lp_backup_write(s_reference, sizeof s_reference, lpui_state.settings);
    s_offer = !settings_loaded && card_differs();
}

void lpui_card_save_check(void)
{
    const lp_ui_platform_t *platform = lpui_state.platform;
    if (!has_card() || lp_backup_write(s_text, sizeof s_text, lpui_state.settings) == 0 ||
        strcmp(s_text, s_reference) == 0) {
        return;
    }
    /* Remembered only once taken, so a refused copy is offered again at the next check. */
    if (platform->save_backup(s_text)) {
        memcpy(s_reference, s_text, sizeof s_reference);
        s_card = *lpui_state.settings;
        s_card_valid = true;
        s_card_unreadable = false;
        refresh_status();
    }
}

void lpui_card_game_ended(void)
{
    static char s_line[LP_ARCHIVE_LINE_MAX];
    const lp_ui_platform_t *platform = lpui_state.platform;
    if (platform != NULL && platform->archive_game != NULL &&
        lp_archive_line(s_line, sizeof s_line, lpui_state.stats, lpui_state.game, lpui_state.format,
                        lpui_state.match, lpui_local_time())) {
        platform->archive_game(s_line);
    }
}

/* Puts the card's settings in place of the current ones, then shows the Settings page. */
static void restore(void)
{
    if (s_card_valid) {
        *lpui_state.settings = s_card;
        /* The card already holds them. */
        lp_backup_write(s_reference, sizeof s_reference, lpui_state.settings);
        lpui_apply_settings();
        refresh_status();
    }
    lpui_show_menu();
}

/* ---------- microSD card screen ---------- */

static void set_restore_armed(bool armed)
{
    s_restore_armed = armed;
    lv_obj_set_style_bg_color(s_restore, lv_color_hex(armed ? UI_DANGER : UI_SURFACE_2), 0);
    lv_obj_set_style_text_color(s_restore_label, lv_color_hex(armed ? UI_ON_DANGER : UI_DANGER), 0);
    lpui_set_text(s_restore_label, armed ? LP_TEXT_TAP_AGAIN : LP_TEXT_RESTORE_SETTINGS);
    if (armed) {
        lv_timer_reset(s_restore_timer);
        lv_timer_resume(s_restore_timer);
    } else {
        lv_timer_pause(s_restore_timer);
    }
}

static void on_restore_timeout(lv_timer_t *timer)
{
    (void)timer;
    set_restore_armed(false);
}

static void on_restore(lv_event_t *e)
{
    (void)e;
    if (!s_restore_armed) {
        set_restore_armed(true);
        return;
    }
    set_restore_armed(false);
    restore();
}

static uint8_t set_row(uint8_t at, lp_text_t key, const char *value)
{
    lpui_set_text(s_rows[at].key, key);
    lv_label_set_text(s_rows[at].value, value);
    return (uint8_t)(at + 1);
}

void lpui_card_refresh(void)
{
    char names[NAMES_TEXT_SIZE];
    const bool card = has_card();
    const bool differs = card_differs();
    uint8_t at = set_row(0, LP_TEXT_CARD, lpui_text(card ? LP_TEXT_CARD_READY : LP_TEXT_CARD_NOT_FOUND));
    if (card) {
        at = set_row(at, LP_TEXT_GAMES, ARCHIVE_PATH);
        at = set_row(at, LP_TEXT_CARD_COPY,
                     lpui_text(s_card_unreadable ? LP_TEXT_CARD_COPY_UNREADABLE
                               : !s_card_valid   ? LP_TEXT_CARD_COPY_NONE
                               : differs     ? LP_TEXT_CARD_COPY_DIFFERS
                                             : LP_TEXT_CARD_COPY_SAME));
        if (s_card_valid) {
            at = set_row(at, LP_TEXT_CARD_NAMES, names_text(&s_card, names));
        }
    }
    for (uint8_t i = 0; i < KV_ROWS; i++) {
        lpui_set_flag(s_rows[i].key, LV_OBJ_FLAG_HIDDEN, i >= at);
        lpui_set_flag(s_rows[i].value, LV_OBJ_FLAG_HIDDEN, i >= at);
        lpui_set_flag(s_rows[i].line, LV_OBJ_FLAG_HIDDEN, i + 1 >= at);
    }
    lpui_set_text(s_note, !card ? LP_TEXT_CARD_NOTE_NO_CARD : differs ? LP_TEXT_CARD_NOTE_DIFFERS : LP_TEXT_CARD_NOTE);
    lv_obj_set_y(s_note, KV_Y + at * KV_STEP + NOTE_GAP);
    lpui_set_flag(s_restore, LV_OBJ_FLAG_HIDDEN, !card);
    lv_obj_set_state(s_restore, LV_STATE_DISABLED, !differs);
    set_restore_armed(false);
    refresh_status();
}

void lpui_card_build(lv_obj_t *screen, lv_event_cb_t on_back)
{
    lpui_sub_header(screen, LP_TEXT_MICROSD_CARD, on_back);
    for (uint8_t i = 0; i < KV_ROWS; i++) {
        const int32_t y = KV_Y + i * KV_STEP;
        s_rows[i].key = lpui_label(screen, &lp_font_bold_14, UI_TEXT_2, "");
        lv_obj_set_pos(s_rows[i].key, CONTENT_X + 2, y + 6);
        s_rows[i].value = lpui_label(screen, &lp_font_bold_14, UI_TEXT, "");
        lv_obj_align(s_rows[i].value, LV_ALIGN_TOP_RIGHT, -(CONTENT_X + 2), y + 6);
        s_rows[i].line = lpui_box(screen, CONTENT_W, 1);
        lpui_fill(s_rows[i].line, UI_LINE, LV_OPA_COVER, 0);
        lv_obj_set_pos(s_rows[i].line, CONTENT_X, y + KV_STEP - 1);
    }
    s_note = lpui_label(screen, &lp_font_bold_14, UI_TEXT_2, "");
    lv_obj_set_width(s_note, CONTENT_W);
    lv_label_set_long_mode(s_note, LV_LABEL_LONG_WRAP);
    lv_obj_set_x(s_note, CONTENT_X);
    s_restore = lpui_button(screen, UI_BTN_SECONDARY, CONTENT_W, 60, on_restore, NULL);
    lv_obj_set_pos(s_restore, CONTENT_X, BUTTON_Y);
    s_restore_label = lpui_button_text(s_restore, &lp_font_bold_16, "");
    s_restore_timer = lv_timer_create(on_restore_timeout, RESTORE_ARM_MS, NULL);
    lv_timer_pause(s_restore_timer);
    set_restore_armed(false);
}

void lpui_card_set_status_label(lv_obj_t *label)
{
    s_status = label;
    refresh_status();
}

/* ---------- Offer at boot ---------- */

static void close_offer(void)
{
    lv_obj_add_flag(s_offer_scrim, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(s_offer_sheet, LV_OBJ_FLAG_HIDDEN);
}

static void on_keep(lv_event_t *e)
{
    (void)e;
    close_offer();
}

static void on_offer_restore(lv_event_t *e)
{
    (void)e;
    close_offer();
    restore();
}

static lv_obj_t *offer_button(lv_obj_t *row, lpui_btn_kind_t kind, lv_event_cb_t cb, lp_text_t text)
{
    lv_obj_t *button = lpui_button(row, kind, (OFFER_W - 2 * OFFER_PAD - OFFER_BUTTON_GAP) / 2, 60, cb, NULL);
    lpui_button_text_id(button, &lp_font_bold_16, text);
    return button;
}

void lpui_card_offer_create(void)
{
    /* Its own scrim, which takes taps without closing it: the sheet asks a question that needs an answer. */
    s_offer_scrim = lpui_box(lv_layer_top(), LP_SCREEN_W, LP_SCREEN_H);
    lpui_fill(s_offer_scrim, UI_SCRIM, UI_SCRIM_OPA, 0);
    lv_obj_add_flag(s_offer_scrim, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_HIDDEN);

    s_offer_sheet = lpui_box(lv_layer_top(), OFFER_W, LV_SIZE_CONTENT);
    lpui_fill(s_offer_sheet, UI_SURFACE, LV_OPA_COVER, 22);
    lv_obj_set_style_border_width(s_offer_sheet, 1, 0);
    lv_obj_set_style_border_color(s_offer_sheet, lv_color_hex(UI_LINE), 0);
    lv_obj_set_style_pad_all(s_offer_sheet, OFFER_PAD, 0);
    lv_obj_set_style_pad_row(s_offer_sheet, 16, 0);
    lv_obj_set_flex_flow(s_offer_sheet, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_pos(s_offer_sheet, OFFER_X, OFFER_Y);
    lv_obj_add_flag(s_offer_sheet, LV_OBJ_FLAG_HIDDEN);

    lpui_label_text(s_offer_sheet, &lp_font_bold_18, UI_TEXT, LP_TEXT_CARD_OFFER_TITLE);
    s_offer_text = lpui_label(s_offer_sheet, &lp_font_bold_14, UI_TEXT, "");
    lv_obj_set_width(s_offer_text, OFFER_W - 2 * OFFER_PAD);
    lv_label_set_long_mode(s_offer_text, LV_LABEL_LONG_WRAP);
    lv_obj_t *row = lpui_box(s_offer_sheet, OFFER_W - 2 * OFFER_PAD, 60);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(row, OFFER_BUTTON_GAP, 0);
    offer_button(row, UI_BTN_SECONDARY, on_keep, LP_TEXT_KEEP_DEFAULTS);
    offer_button(row, UI_BTN_PRIMARY, on_offer_restore, LP_TEXT_RESTORE);
}

void lpui_card_offer_show(void)
{
    if (!s_offer || !card_differs()) {
        return;
    }
    s_offer = false;
    char names[NAMES_TEXT_SIZE];
    /* Longer than lpui_set_text_fmt takes; the sheet is closed before the language can change. */
    lv_label_set_text_fmt(s_offer_text, lpui_text(LP_TEXT_CARD_OFFER), names_text(&s_card, names));
    lv_obj_remove_flag(s_offer_scrim, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(s_offer_sheet, LV_OBJ_FLAG_HIDDEN);
}
