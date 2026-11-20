#include "ui_internal.h"

#include <string.h>

#include "lifepad/records.h"

#define CONTENT_X 40
#define CONTENT_W 400
#define ROW_Y 110
#define ROW_H 60
#define GRID_Y (ROW_Y + ROW_H + 10)
#define CARD_W ((CONTENT_W - CARD_GAP) / 2)
#define CARD_H 58
#define CARD_GAP 8
#define CARD_TEXT_X 34
/* Room left for the name between the rank and the win rate. */
#define CARD_NAME_W 104
#define TILE_Y 100
#define TILE_W ((CONTENT_W - 2 * TILE_GAP) / 3)
#define TILE_H 72
#define TILE_GAP 8
#define KV_Y 186
#define KV_STEP 31
#define PLAYER_ROWS 8
#define GROUP_ROWS 6
#define BUTTON_Y 396
#define BUTTON_W ((CONTENT_W - CARD_GAP) / 2)
#define RESET_ARM_MS 3000
/* How many ways out the player screen lists, most frequent first. */
#define OUT_SHOWN 3

typedef struct {
    lv_obj_t *key;
    lv_obj_t *value;
    lv_obj_t *line;
} kv_row_t;

typedef struct {
    lv_obj_t *button;
    lv_obj_t *rank;
    lv_obj_t *name;
    lv_obj_t *sub;
    lv_obj_t *pct;
} card_t;

static const char *const k_kind_names[LP_RECORD_KIND_COUNT] = {"Commander", "Standard", "Best of three"};
static const char *const k_out_names[LP_OUT_COUNT] = {"", "Life", "Poison", "Commander", "Conceded", "Lost"};
static const char *const k_weekdays[7] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};
static const char *const k_months[12] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                         "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};

/* The records with the copy before the last counted game, and the bytes last stored. */
static lp_records_book_t s_book;
static lp_records_save_t s_stored;
/* Large, so not on the stack: the blob being compared. */
static lp_records_save_t s_packed;

static lv_obj_t *s_row;
static lv_obj_t *s_row_title;
static lv_obj_t *s_row_sub;
static lv_obj_t *s_empty;
static card_t s_cards[LP_NAME_SLOTS];
static uint8_t s_order[LP_NAME_SLOTS];
static uint8_t s_card_ctx[LP_NAME_SLOTS];

static lv_obj_t *s_player_screen;
static lv_obj_t *s_player_title;
static lv_obj_t *s_player_tiles[3];
static kv_row_t s_player_rows[PLAYER_ROWS];

static lv_obj_t *s_group_screen;
static lv_obj_t *s_group_tiles[3];
static kv_row_t s_group_rows[GROUP_ROWS];
static lv_obj_t *s_delete;
static lv_obj_t *s_reset;
static lv_obj_t *s_reset_label;
static lv_timer_t *s_reset_timer;
static bool s_reset_armed;

/* ---------- Records ---------- */

static uint32_t now(void)
{
    const lp_ui_platform_t *platform = lpui_state.platform;
    uint32_t seconds = 0;
    if (platform == NULL || platform->read_time == NULL || !platform->read_time(&seconds)) {
        return 0;
    }
    return seconds;
}

void lpui_records_load(void)
{
    const lp_ui_platform_t *platform = lpui_state.platform;
    lp_records_book_clear(&s_book);
    /* lp_records_unpack leaves the book empty when it rejects the blob. */
    if (platform != NULL && platform->load_records != NULL && platform->load_records(&s_packed)) {
        lp_records_unpack(&s_packed, &s_book);
    }
    /* The reference: records that did not change since the boot are not written again. */
    lp_records_pack(&s_stored, &s_book);
}

void lpui_records_save_check(void)
{
    const lp_ui_platform_t *platform = lpui_state.platform;
    if (platform == NULL || platform->save_records == NULL ||
        !lp_records_pack(&s_packed, &s_book) ||
        memcmp(&s_packed, &s_stored, sizeof s_packed) == 0) {
        return;
    }
    if (platform->save_records(&s_packed)) {
        s_stored = s_packed;
    }
}

/* The game on the table as the records count it, or NULL when it does not count. */
static const lp_record_game_t *ended_game(lp_record_game_t *game)
{
    return lp_records_game(game, lpui_state.stats, lpui_state.game, lpui_state.format, lpui_state.match, now())
               ? game
               : NULL;
}

void lpui_records_game_ended(void)
{
    lp_record_game_t game;
    const lp_record_game_t *counted = ended_game(&game);
    if (counted != NULL) {
        lp_records_book_count(&s_book, counted, lpui_state.settings);
    }
}

void lpui_records_winner_fixed(bool match_was_decided)
{
    lp_record_game_t game;
    const lp_record_game_t *counted = ended_game(&game);
    const bool newly_counts = counted != NULL && lp_match_on(lpui_state.match) && !match_was_decided;
    lp_records_book_fix_winner(&s_book, lp_records_game_key(lpui_state.stats), counted, newly_counts,
                               lpui_state.settings);
}

/* ---------- Text ---------- */

static unsigned percent(uint32_t part, uint32_t whole)
{
    return whole == 0 ? 0 : (unsigned)(((uint64_t)part * 100u + whole / 2u) / whole);
}

static uint16_t single_games(void)
{
    const lp_records_t *r = &s_book.records;
    return (uint16_t)LV_MIN(UINT16_MAX, (uint32_t)r->kind_games[LP_RECORD_COMMANDER] + r->kind_games[LP_RECORD_STANDARD]);
}

/* ---------- Records page ---------- */

static void open_player(uint8_t entry);
static void open_group(void);

static void on_card(lv_event_t *e)
{
    const uint8_t i = *(const uint8_t *)lv_event_get_user_data(e);
    open_player(s_order[i]);
}

static void on_row(lv_event_t *e)
{
    (void)e;
    open_group();
}

void lpui_records_page_create(lv_obj_t *page)
{
    lpui_page_header(page, "PLAYGROUP", "Records");

    s_row = lpui_button(page, UI_BTN_ROW, CONTENT_W, ROW_H, on_row, NULL);
    lv_obj_set_pos(s_row, CONTENT_X, ROW_Y);
    s_row_title = lpui_label(s_row, &lp_font_bold_16, UI_TEXT, "");
    lv_obj_set_pos(s_row_title, 16, 10);
    s_row_sub = lpui_label(s_row, &lp_font_bold_14, UI_TEXT_2, "");
    lv_obj_set_pos(s_row_sub, 16, 32);
    lv_obj_t *chevron = lpui_label(s_row, &lv_font_montserrat_16, UI_TEXT_2, LV_SYMBOL_RIGHT);
    lv_obj_align(chevron, LV_ALIGN_RIGHT_MID, -16, 0);

    for (uint8_t i = 0; i < LP_NAME_SLOTS; i++) {
        card_t *card = &s_cards[i];
        s_card_ctx[i] = i;
        card->button = lpui_button(page, UI_BTN_ROW, CARD_W, CARD_H, on_card, &s_card_ctx[i]);
        lv_obj_set_pos(card->button, CONTENT_X + (i % 2) * (CARD_W + CARD_GAP), GRID_Y + (i / 2) * (CARD_H + CARD_GAP));
        card->rank = lpui_label(card->button, &lp_font_bold_14, i == 0 ? UI_ACCENT : UI_TEXT_2, "");
        lv_obj_align(card->rank, LV_ALIGN_LEFT_MID, 12, 0);
        card->name = lpui_label(card->button, &lp_font_bold_16, UI_TEXT, "");
        lv_obj_set_width(card->name, CARD_NAME_W);
        lv_label_set_long_mode(card->name, LV_LABEL_LONG_DOT);
        lv_obj_set_pos(card->name, CARD_TEXT_X, 9);
        card->sub = lpui_label(card->button, &lp_font_bold_14, UI_TEXT_2, "");
        lv_obj_set_pos(card->sub, CARD_TEXT_X, 31);
        card->pct = lpui_label(card->button, &lp_font_bold_18, UI_TEXT, "");
        lv_obj_align(card->pct, LV_ALIGN_RIGHT_MID, -14, 0);
    }

    s_empty = lpui_box(page, CONTENT_W, LV_SIZE_CONTENT);
    lpui_fill(s_empty, UI_SURFACE, LV_OPA_COVER, 14);
    lv_obj_set_style_pad_all(s_empty, 18, 0);
    lv_obj_set_pos(s_empty, CONTENT_X, ROW_Y);
    lv_obj_t *text = lpui_label(s_empty, &lp_font_bold_14, UI_TEXT_2,
                                "No records yet. A game counts here when it ends with a winner, for each player "
                                "with a saved name (Settings, Players, Name).");
    lv_obj_set_width(text, CONTENT_W - 36);
    lv_label_set_long_mode(text, LV_LABEL_LONG_WRAP);
}

void lpui_records_refresh(void)
{
    if (s_row == NULL) {
        return;
    }
    const lp_records_t *records = &s_book.records;
    const uint8_t count = lp_records_rank(records, lpui_state.settings, s_order);
    const uint32_t games = records->games;
    /* By the games, not the cards: records of names no longer saved keep the Group screen, and its Reset,
     * within reach. */
    lpui_set_flag(s_empty, LV_OBJ_FLAG_HIDDEN, games > 0);
    lpui_set_flag(s_row, LV_OBJ_FLAG_HIDDEN, games == 0);
    lv_label_set_text_fmt(s_row_title, "%lu %s", (unsigned long)games, games == 1 ? "game" : "games");
    const uint16_t singles = single_games();
    if (singles > 0) {
        char duration[UI_DURATION_SIZE];
        lv_label_set_text_fmt(s_row_sub, "First player won %u %% \xC2\xB7 average game %s",
                              percent(records->first_won, singles),
                              lpui_format_duration(records->game_ms / singles, duration));
    } else {
        lv_label_set_text(s_row_sub, "Best-of-three matches only");
    }
    for (uint8_t i = 0; i < LP_NAME_SLOTS; i++) {
        const card_t *card = &s_cards[i];
        lpui_set_flag(card->button, LV_OBJ_FLAG_HIDDEN, i >= count);
        if (i >= count) {
            continue;
        }
        const lp_record_t *rec = &records->entries[s_order[i]];
        const uint32_t played = lp_record_played(rec);
        const uint32_t won = lp_record_won(rec);
        lv_label_set_text_fmt(card->rank, "%u", (unsigned)i + 1);
        lv_label_set_text(card->name, rec->name);
        lv_label_set_text_fmt(card->sub, "%lu of %lu won", (unsigned long)won, (unsigned long)played);
        lv_label_set_text_fmt(card->pct, "%u%%", percent(won, played));
    }
}

/* ---------- Sub-screens ---------- */

static void on_back(lv_event_t *e)
{
    (void)e;
    lpui_show_menu();
}

static void add_tiles(lv_obj_t *screen, lv_obj_t *values[3], const char *const captions[3])
{
    for (int i = 0; i < 3; i++) {
        lv_obj_t *tile = lpui_box(screen, TILE_W, TILE_H);
        lpui_fill(tile, UI_SURFACE_2, LV_OPA_COVER, 14);
        lv_obj_set_pos(tile, CONTENT_X + i * (TILE_W + TILE_GAP), TILE_Y);
        values[i] = lpui_label(tile, &lp_font_value_28, UI_TEXT, "");
        lv_obj_align(values[i], LV_ALIGN_CENTER, 0, -9);
        lv_obj_t *caption = lpui_label(tile, &lv_font_montserrat_12, UI_TEXT_2, captions[i]);
        lv_obj_align(caption, LV_ALIGN_CENTER, 0, 20);
    }
}

static void add_rows(lv_obj_t *screen, kv_row_t *rows, uint8_t count)
{
    for (uint8_t i = 0; i < count; i++) {
        const int32_t y = KV_Y + i * KV_STEP;
        rows[i].key = lpui_label(screen, &lp_font_bold_14, UI_TEXT_2, "");
        lv_obj_set_pos(rows[i].key, CONTENT_X + 2, y + 6);
        rows[i].value = lpui_label(screen, &lp_font_bold_14, UI_TEXT, "");
        lv_obj_align(rows[i].value, LV_ALIGN_TOP_RIGHT, -(CONTENT_X + 2), y + 6);
        rows[i].line = lpui_box(screen, CONTENT_W, 1);
        lpui_fill(rows[i].line, UI_LINE, LV_OPA_COVER, 0);
        lv_obj_set_pos(rows[i].line, CONTENT_X, y + KV_STEP - 1);
    }
}

/* Fills the next row: `key` (static text) and a value. Returns the next row's index. */
static uint8_t set_row(kv_row_t *rows, uint8_t at, const char *key, const char *value)
{
    lv_label_set_text_static(rows[at].key, key);
    lv_label_set_text(rows[at].value, value);
    return (uint8_t)(at + 1);
}

/* Shows the first `used` rows, with a line under each but the last. */
static void show_rows(kv_row_t *rows, uint8_t count, uint8_t used)
{
    for (uint8_t i = 0; i < count; i++) {
        lpui_set_flag(rows[i].key, LV_OBJ_FLAG_HIDDEN, i >= used);
        lpui_set_flag(rows[i].value, LV_OBJ_FLAG_HIDDEN, i >= used);
        lpui_set_flag(rows[i].line, LV_OBJ_FLAG_HIDDEN, i + 1 >= used);
    }
}

/* ---------- Player screen ---------- */

/* "Life 4 · Commander 2 · Poison 1": the most frequent ways out, or "Never". */
static void format_out(const lp_record_t *rec, char *buf, size_t size)
{
    bool shown[LP_OUT_COUNT] = {false};
    size_t len = 0;
    buf[0] = '\0';
    for (int n = 0; n < OUT_SHOWN; n++) {
        int best = -1;
        for (int r = LP_OUT_NONE + 1; r < LP_OUT_COUNT; r++) {
            if (!shown[r] && rec->out[r] > 0 && (best < 0 || rec->out[r] > rec->out[best])) {
                best = r;
            }
        }
        if (best < 0) {
            break;
        }
        shown[best] = true;
        const int written = lv_snprintf(buf + len, size - len, "%s%s %u", len > 0 ? " \xC2\xB7 " : "",
                                        k_out_names[best], (unsigned)rec->out[best]);
        if (written < 0 || (size_t)written >= size - len) {
            /* Drop the part that did not fit, which may end inside the two bytes of the dot. */
            buf[len] = '\0';
            break;
        }
        len += (size_t)written;
    }
    if (len == 0) {
        lv_snprintf(buf, size, "Never");
    }
}

static void format_streak(int16_t streak, char *buf, size_t size)
{
    if (streak == 0) {
        lv_snprintf(buf, size, "None");
    } else if (streak > 0) {
        lv_snprintf(buf, size, "%d %s", streak, streak == 1 ? "win" : "wins");
    } else {
        lv_snprintf(buf, size, "%d %s", -streak, streak == -1 ? "loss" : "losses");
    }
}

static void open_player(uint8_t entry)
{
    if (entry >= LP_RECORDS_NAMES) {
        return;
    }
    const lp_records_t *records = &s_book.records;
    const lp_record_t *rec = &records->entries[entry];
    const uint32_t played = lp_record_played(rec);
    const uint32_t won = lp_record_won(rec);
    lv_label_set_text(s_player_title, rec->name);
    lv_label_set_text_fmt(s_player_tiles[0], "%lu", (unsigned long)played);
    lv_label_set_text_fmt(s_player_tiles[1], "%lu", (unsigned long)won);
    lv_label_set_text_fmt(s_player_tiles[2], "%u%%", percent(won, played));

    char text[64];
    char duration[UI_DURATION_SIZE];
    uint8_t at = 0;
    for (int k = 0; k < LP_RECORD_KIND_COUNT; k++) {
        if (rec->played[k] > 0) {
            lv_snprintf(text, sizeof text, k == LP_RECORD_MATCH ? "%u of %u matches won" : "%u of %u won",
                        (unsigned)rec->won[k], (unsigned)rec->played[k]);
            at = set_row(s_player_rows, at, k_kind_names[k], text);
        }
    }
    if (rec->turns > 0) {
        at = set_row(s_player_rows, at, "Average turn", lpui_format_duration(lp_record_average_turn_ms(rec), duration));
    }
    if (rec->longest_game_ms > 0) {
        at = set_row(s_player_rows, at, "Longest game", lpui_format_duration(rec->longest_game_ms, duration));
    }
    format_out(rec, text, sizeof text);
    at = set_row(s_player_rows, at, "Out by", text);
    uint16_t beaten = 0;
    const uint8_t nemesis = lp_records_nemesis(records, entry, &beaten);
    if (nemesis != LP_RECORDS_NONE) {
        lv_snprintf(text, sizeof text, "%s \xC2\xB7 %u", records->entries[nemesis].name, (unsigned)beaten);
    } else {
        lv_snprintf(text, sizeof text, "Nobody");
    }
    at = set_row(s_player_rows, at, "Beaten most by", text);
    format_streak(rec->streak, text, sizeof text);
    at = set_row(s_player_rows, at, "Streak", text);
    show_rows(s_player_rows, PLAYER_ROWS, at);
    lv_screen_load(s_player_screen);
}

/* ---------- Group screen ---------- */

static void set_reset_armed(bool armed)
{
    s_reset_armed = armed;
    lv_obj_set_style_bg_color(s_reset, lv_color_hex(armed ? UI_DANGER : UI_SURFACE_2), 0);
    lv_obj_set_style_text_color(s_reset_label, lv_color_hex(armed ? UI_ON_DANGER : UI_DANGER), 0);
    lv_label_set_text_static(s_reset_label, armed ? "Tap again" : "Reset records");
    if (armed) {
        lv_timer_reset(s_reset_timer);
        lv_timer_resume(s_reset_timer);
    } else {
        lv_timer_pause(s_reset_timer);
    }
}

static void on_reset_timeout(lv_timer_t *timer)
{
    (void)timer;
    set_reset_armed(false);
}

static void on_delete(lv_event_t *e)
{
    (void)e;
    lp_records_book_delete_last(&s_book);
    lpui_show_menu();
}

static void on_reset(lv_event_t *e)
{
    (void)e;
    if (!s_reset_armed) {
        set_reset_armed(true);
        return;
    }
    set_reset_armed(false);
    lp_records_book_clear(&s_book);
    lpui_show_menu();
}

static void open_group(void)
{
    const lp_records_t *records = &s_book.records;
    char text[64];
    char duration[UI_DURATION_SIZE];
    const uint16_t singles = single_games();
    lv_label_set_text_fmt(s_group_tiles[0], "%lu", (unsigned long)records->games);
    lv_label_set_text(s_group_tiles[1], singles > 0 ? lpui_format_duration(records->game_ms / singles, duration) : "-");
    lv_label_set_text(s_group_tiles[2], singles > 0 ? lpui_format_duration(records->longest_game_ms, duration) : "-");

    uint8_t at = 0;
    for (int k = 0; k < LP_RECORD_KIND_COUNT; k++) {
        const unsigned n = records->kind_games[k];
        if (n > 0) {
            lv_snprintf(text, sizeof text, "%u %s", n,
                        k == LP_RECORD_MATCH ? (n == 1 ? "match" : "matches") : (n == 1 ? "game" : "games"));
            at = set_row(s_group_rows, at, k_kind_names[k], text);
        }
    }
    if (singles > 0) {
        lv_snprintf(text, sizeof text, "%u of %u (%u %%)", (unsigned)records->first_won, (unsigned)singles,
                    percent(records->first_won, singles));
        at = set_row(s_group_rows, at, "First player won", text);
    }
    if (records->games > 0) {
        lp_date_t date;
        const char *kind = records->last_kind < LP_RECORD_KIND_COUNT ? k_kind_names[records->last_kind] : "";
        if (lp_records_date(records->last_time, &date)) {
            lv_snprintf(text, sizeof text, "%s %u %s \xC2\xB7 %s", k_weekdays[date.weekday], (unsigned)date.day,
                        k_months[date.month - 1], kind);
        } else {
            lv_snprintf(text, sizeof text, "Game %lu \xC2\xB7 %s", (unsigned long)records->games, kind);
        }
        at = set_row(s_group_rows, at, "Last game", text);
        if (records->last_winner[0] != '\0') {
            at = set_row(s_group_rows, at, "Won by", records->last_winner);
        }
    }
    show_rows(s_group_rows, GROUP_ROWS, at);
    lv_obj_set_state(s_delete, LV_STATE_DISABLED, !s_book.can_undo);
    set_reset_armed(false);
    lv_screen_load(s_group_screen);
}

void lpui_records_create(void)
{
    static const char *const k_player_captions[3] = {"Played", "Won", "Win rate"};
    static const char *const k_group_captions[3] = {"Games", "Average", "Longest"};

    s_player_screen = lpui_screen_create();
    s_player_title = lpui_sub_header(s_player_screen, "", on_back);
    add_tiles(s_player_screen, s_player_tiles, k_player_captions);
    add_rows(s_player_screen, s_player_rows, PLAYER_ROWS);

    s_group_screen = lpui_screen_create();
    lpui_sub_header(s_group_screen, "Group", on_back);
    add_tiles(s_group_screen, s_group_tiles, k_group_captions);
    add_rows(s_group_screen, s_group_rows, GROUP_ROWS);
    s_delete = lpui_button(s_group_screen, UI_BTN_SECONDARY, BUTTON_W, 60, on_delete, NULL);
    lv_obj_set_pos(s_delete, CONTENT_X, BUTTON_Y);
    lpui_button_text(s_delete, &lp_font_bold_16, "Delete last game");
    s_reset = lpui_button(s_group_screen, UI_BTN_SECONDARY, BUTTON_W, 60, on_reset, NULL);
    lv_obj_set_pos(s_reset, CONTENT_X + BUTTON_W + CARD_GAP, BUTTON_Y);
    s_reset_label = lpui_button_text(s_reset, &lp_font_bold_16, "");
    s_reset_timer = lv_timer_create(on_reset_timeout, RESET_ARM_MS, NULL);
    lv_timer_pause(s_reset_timer);
    set_reset_armed(false);
}
