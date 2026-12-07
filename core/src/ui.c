#include "ui_internal.h"

#include <string.h>

#include "lifepad/power.h"

#define IDLE_CHECK_MS 1000
#define DIM_AFTER_MS 60000u
#define LONG_PRESS_MS 500
#define MS_PER_MINUTE 60000u
#define SAVE_CHECK_MS 3000
/* When only the statistics' clocks moved, saves wait this long, so a quiet table writes rarely. */
#define CLOCK_SAVE_MS 30000u
/* The boot screen stays at least this long, so the logo can be seen: on the board, building the screens alone
 * takes about 1.3 s. */
#define BOOT_MIN_MS 2500u
#define MS_PER_SECOND 1000u
#define SECONDS_PER_MINUTE 60u
#define MINUTES_PER_HOUR 60u

lpui_state_t lpui_state;

static lv_obj_t *s_sleep_overlay;
static bool s_sleeping;
/* When the screen started sleeping on battery: reset while the board is on external power. */
static uint32_t s_asleep_on_battery_since;
static bool s_dimmed;

static lp_stats_t s_stats;
static lp_history_t s_history;
static lp_match_t s_match;

/* The last state stored or loaded; a save happens only when the packed state differs from it. */
static lp_save_t s_saved;
static uint32_t s_saved_at;

static void set_backlight(uint8_t percent)
{
    if (lpui_state.platform != NULL && lpui_state.platform->set_backlight != NULL) {
        lpui_state.platform->set_backlight(percent);
    }
}

void lpui_apply_brightness(void)
{
    s_dimmed = false;
    set_backlight(lpui_state.settings->brightness);
}

const char *lpui_seat_label(uint8_t seat, char buf[UI_SEAT_LABEL_SIZE])
{
    /* A finished game keeps the names it was played with, whatever the settings say now. */
    const char *name = lpui_state.stats->ended ? lp_stats_name(lpui_state.stats, seat)
                                               : lp_settings_seat_name(lpui_state.settings, seat);
    if (name[0] != '\0') {
        return name;
    }
    lv_snprintf(buf, UI_SEAT_LABEL_SIZE, lpui_text(LP_TEXT_PLAYER_N), (unsigned)seat + 1);
    return buf;
}

bool lpui_is_sleeping(void)
{
    return s_sleeping;
}

const char *lpui_format_duration(uint32_t ms, char buf[UI_DURATION_SIZE])
{
    const uint32_t seconds = ms / MS_PER_SECOND;
    const uint32_t minutes = seconds / SECONDS_PER_MINUTE;
    if (minutes < MINUTES_PER_HOUR) {
        lv_snprintf(buf, UI_DURATION_SIZE, "%u:%02u", (unsigned)minutes, (unsigned)(seconds % SECONDS_PER_MINUTE));
    } else {
        lv_snprintf(buf, UI_DURATION_SIZE, "%u:%02u:%02u", (unsigned)(minutes / MINUTES_PER_HOUR),
                    (unsigned)(minutes % MINUTES_PER_HOUR), (unsigned)(seconds % SECONDS_PER_MINUTE));
    }
    return buf;
}

void lpui_play_sound(lp_sound_t sound)
{
    const lp_ui_platform_t *platform = lpui_state.platform;
    if (lp_sound_plays(sound, (lp_sound_level_t)lpui_state.settings->sound) && platform != NULL &&
        platform->play_sound != NULL && !lpui_is_sleeping()) {
        platform->play_sound(sound);
    }
}

/* After any change to life or counters: record who went out and announce a decided game. A player newly out
 * gets the alert; a decided game then asks for the fanfare, which replaces it. */
void lpui_after_change(void)
{
    /* Undo would now take back this change, not the pass. */
    lpui_table_end_take_back();
    const uint8_t was_out = lp_stats_out_mask(lpui_state.stats);
    lp_stats_update_out(lpui_state.stats, lpui_state.game);
    if ((lp_stats_out_mask(lpui_state.stats) & (uint8_t)~was_out) != 0) {
        lpui_play_sound(LP_SOUND_ALERT);
    }
    lpui_sheets_check_decided();
}

uint32_t lpui_local_time(void)
{
    const lp_ui_platform_t *platform = lpui_state.platform;
    uint32_t seconds = 0;
    if (platform == NULL || platform->read_time == NULL || !platform->read_time(&seconds)) {
        return 0;
    }
    return seconds;
}

static void retext_all(void)
{
    lpui_retext_labels();
    /* What the labels cannot follow on their own: texts built from numbers or names, and the keyboard's keys. The
     * menu's refresh includes the records page. */
    lpui_menu_retext();
    lpui_tools_retext();
    lpui_settings_retext();
}

void lpui_set_language(lp_language_t language)
{
    if (language == lpui_state.settings->language || !lp_settings_set_language(lpui_state.settings, language)) {
        return;
    }
    retext_all();
}

void lpui_apply_settings(void)
{
    /* The retext also redraws the battery, for Battery fitted. */
    retext_all();
    lpui_apply_brightness();
}

void lpui_show_menu(void)
{
    lpui_sheets_close();
    lpui_menu_close_goto();
    lpui_table_cancel_pick();
    lpui_menu_refresh();
    lv_screen_load(lpui_menu_screen());
}

void lpui_start_game(lp_format_t format, uint8_t players)
{
    if (!lp_format_new_game(lpui_state.game, format, players)) {
        return;
    }
    lpui_state.format = format;
    lpui_state.in_game = true;
    lp_stats_reset(lpui_state.stats, lpui_state.game);
    lp_history_clear(lpui_state.history);
    lp_match_start(lpui_state.match, format == LP_FORMAT_STANDARD && players == LP_MATCH_PLAYERS &&
                                         lpui_state.settings->match_play);
    lpui_sheets_reset_game();
    lpui_table_clear_reminders();
    lpui_table_reset_tallies();
    lpui_resume_game();
}

void lpui_resume_game(void)
{
    if (!lpui_state.in_game) {
        return;
    }
    lpui_sheets_close();
    lv_screen_load(lpui_table_show());
}

void lpui_open_tool(lpui_tool_t tool)
{
    lpui_sheets_close();
    lv_screen_load(lpui_tool_screen(tool));
}

void lpui_show_settings(lpui_settings_screen_t screen)
{
    lpui_settings_refresh(screen);
    lv_screen_load(lpui_settings_screen(screen));
}

void lpui_sleep_now(void)
{
    if (s_sleeping) {
        return;
    }
    s_sleeping = true;
    s_asleep_on_battery_since = lv_tick_get();
    lv_obj_remove_flag(s_sleep_overlay, LV_OBJ_FLAG_HIDDEN);
    set_backlight(0);
}

void lpui_wake(void)
{
    if (!s_sleeping) {
        return;
    }
    s_sleeping = false;
    lv_obj_add_flag(s_sleep_overlay, LV_OBJ_FLAG_HIDDEN);
    /* A wake by the power key or a card is activity too, or the idle check would put the screen back to sleep. */
    lv_display_trigger_activity(NULL);
    lpui_apply_brightness();
}

/* The touch that wakes the screen lands on this overlay, so it never reaches the game below. */
static void on_wake(lv_event_t *e)
{
    (void)e;
    lpui_wake();
}

static void on_idle_check(lv_timer_t *timer)
{
    (void)timer;
    if (s_sleeping) {
        /* A pad left asleep on battery would run flat: it switches off instead, its game saved. */
        if (!lpui_battery_on_battery()) {
            s_asleep_on_battery_since = lv_tick_get();
        } else if (lv_tick_elaps(s_asleep_on_battery_since) >= LP_POWER_SLEEP_OFF_MIN * MS_PER_MINUTE) {
            lpui_power_off();
        }
        return;
    }
    const lp_settings_t *settings = lpui_state.settings;
    const uint32_t inactive = lv_display_get_inactive_time(NULL);
    /* While Wi-Fi is on, the screen showing its codes stays as it is. */
    if (lpui_wifi_is_on()) {
        if (s_dimmed) {
            lpui_apply_brightness();
        }
        return;
    }
    const bool keep_awake = settings->stay_awake_in_game && lpui_table_is_screen(lv_screen_active());
    const uint32_t sleep_ms = (uint32_t)settings->sleep_minutes * MS_PER_MINUTE;

    if (sleep_ms > 0 && !keep_awake && inactive >= sleep_ms) {
        lpui_sleep_now();
    } else if (settings->dim_when_idle && inactive >= DIM_AFTER_MS) {
        if (!s_dimmed) {
            s_dimmed = true;
            set_backlight((uint8_t)LV_MAX(settings->brightness / 4, 5));
        }
    } else if (s_dimmed) {
        lpui_apply_brightness();
    }
}

/* Whether two packed states differ only in the statistics' clocks (and so in the checksum). */
static bool only_clocks_differ(const lp_save_t *a, const lp_save_t *b)
{
    static lp_save_t s_a;
    static lp_save_t s_b;
    /* memcpy, not assignment: assignment may leave padding unspecified, and padding is compared. */
    memcpy(&s_a, a, sizeof s_a);
    memcpy(&s_b, b, sizeof s_b);
    lp_stats_clear_clocks(&s_a.stats);
    lp_stats_clear_clocks(&s_b.stats);
    s_a.checksum = 0;
    s_b.checksum = 0;
    return memcmp(&s_a, &s_b, sizeof s_a) == 0;
}

/* `now`: also when only the clocks moved, however recent the last save. */
static void save_game_check(bool now)
{
    static lp_save_t s_current;
    if (lpui_state.platform->save == NULL ||
        !lp_save_pack(&s_current, lpui_state.settings, lpui_state.game, lpui_state.stats, lpui_state.history,
                      lpui_state.match, lpui_state.format, lpui_state.in_game) ||
        memcmp(&s_current, &s_saved, sizeof s_current) == 0) {
        return;
    }
    if (!now && only_clocks_differ(&s_current, &s_saved) && lv_tick_elaps(s_saved_at) < CLOCK_SAVE_MS) {
        return;
    }
    /* Remembered only once stored, so a failed save is retried on the next check. */
    if (lpui_state.platform->save(&s_current)) {
        s_saved = s_current;
        s_saved_at = lv_tick_get();
    }
}

static void on_save_check(lv_timer_t *timer)
{
    (void)timer;
    /* Switching off saved everything once; a later write could be cut by the power. */
    if (lpui_power_is_off()) {
        return;
    }
    save_game_check(false);
    lpui_records_save_check();
    lpui_card_save_check();
}

void lpui_save_now(void)
{
    if (lpui_state.platform == NULL) {
        return;
    }
    save_game_check(true);
    lpui_records_save_check();
    lpui_card_save_check();
}

/* Restores the stored state, if any, and returns whether it did. Unpacks into copies first so a rejected blob
 * changes nothing. */
static bool load_saved_state(void)
{
    const lp_ui_platform_t *platform = lpui_state.platform;
    if (platform == NULL || platform->load == NULL || !platform->load(&s_saved)) {
        return false;
    }
    static lp_settings_t s_settings;
    static lp_game_t s_game;
    static lp_stats_t s_loaded_stats;
    static lp_history_t s_loaded_history;
    lp_match_t match;
    lp_format_t format;
    bool in_game;
    if (!lp_save_unpack(&s_saved, &s_settings, &s_game, &s_loaded_stats, &s_loaded_history, &match, &format,
                        &in_game)) {
        return false;
    }
    *lpui_state.settings = s_settings;
    *lpui_state.game = s_game;
    *lpui_state.stats = s_loaded_stats;
    *lpui_state.history = s_loaded_history;
    *lpui_state.match = match;
    lpui_state.format = format;
    lpui_state.in_game = in_game;
    /* Compare later saves with the state as restored (a finished game's bytes are dropped on load),
     * so an unchanged state is not written again at every boot. */
    lp_save_pack(&s_saved, lpui_state.settings, lpui_state.game, lpui_state.stats, lpui_state.history,
                 lpui_state.match, lpui_state.format, lpui_state.in_game);
    s_saved_at = lv_tick_get();
    return true;
}

/* Shows the logo and the name, drawn at once, while the other screens are built. Returns when it showed. */
static uint32_t show_boot(void)
{
    lv_obj_t *screen = lpui_screen_create();
    lv_obj_t *column = lpui_box(screen, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(column, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(column, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(column, 26, 0);
    lv_obj_center(column);
    lv_image_set_src(lv_image_create(column), &lp_logo_150);
    lpui_label(column, &lp_font_wordmark_46, UI_TEXT, "Lifepad");
    /* Shown once, at startup: no language switch reaches it, so it can be a copy. */
    lv_obj_t *version = lpui_label(screen, &lp_font_bold_14, UI_TEXT_2, "");
    lv_label_set_text_fmt(version, lpui_text(LP_TEXT_BOOT_TAGLINE), UI_VERSION);
    lv_obj_set_style_text_letter_space(version, 3, 0);
    lv_obj_align(version, LV_ALIGN_BOTTOM_MID, 0, -28);
    lv_screen_load(screen);
    lv_refr_now(NULL);
    return lv_tick_get();
}

/* The menu, and over it the card's offer to restore the settings when it applies. */
static void show_first_screen(void)
{
    lpui_show_menu();
    lpui_card_offer_show();
}

static void on_boot_done(lv_timer_t *timer)
{
    (void)timer;
    show_first_screen();
}

/* Shows the menu once the boot screen has had BOOT_MIN_MS. */
static void end_boot(uint32_t shown_at)
{
    const uint32_t elapsed = lv_tick_elaps(shown_at);
    lv_timer_t *timer = elapsed < BOOT_MIN_MS ? lv_timer_create(on_boot_done, BOOT_MIN_MS - elapsed, NULL) : NULL;
    if (timer == NULL) {
        show_first_screen();
        return;
    }
    lv_timer_set_repeat_count(timer, 1);
}

bool lp_ui_create(lp_game_t *game, lp_settings_t *settings, const lp_ui_platform_t *platform, uint32_t seed)
{
    static bool s_created;
    if (s_created || game == NULL || settings == NULL) {
        return false;
    }
    s_created = true;
    lpui_state = (lpui_state_t){
        .game = game,
        .settings = settings,
        .stats = &s_stats,
        .history = &s_history,
        .match = &s_match,
        .platform = platform,
        .format = LP_FORMAT_COMMANDER,
        .in_game = false,
    };
    const bool loaded = load_saved_state();
    /* Settings may come from the host's own storage; out-of-range values would index past the UI's tables. */
    if (!lp_settings_is_valid(settings)) {
        lp_settings_defaults(settings);
    }
    lpui_card_load(loaded);
    lp_rng_seed(&lpui_state.rng, seed);

    /* Holding a life zone starts repeating after half a second, as the user guide says. */
    for (lv_indev_t *indev = lv_indev_get_next(NULL); indev != NULL; indev = lv_indev_get_next(indev)) {
        lv_indev_set_long_press_time(indev, LONG_PRESS_MS);
    }

    lpui_theme_init();
    const uint32_t boot_shown_at = show_boot();
    /* After the boot screen's first frame, so the backlight never lights an old or blank framebuffer. */
    lpui_apply_brightness();
    lpui_records_load();
    lpui_menu_create();
    lpui_tools_create();
    lpui_tables_create();
    lpui_settings_create();
    lpui_records_create();
    lpui_sheets_create();
    lpui_card_offer_create();
    lpui_power_create();
    lpui_battery_start();
    lpui_remote_start();

    s_sleep_overlay = lpui_box(lv_layer_sys(), LP_SCREEN_W, LP_SCREEN_H);
    lpui_fill(s_sleep_overlay, 0x000000, LV_OPA_COVER, 0);
    lv_obj_add_flag(s_sleep_overlay, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(s_sleep_overlay, on_wake, LV_EVENT_CLICKED, NULL);
    lv_timer_create(on_idle_check, IDLE_CHECK_MS, NULL);
    if (platform != NULL && (platform->save != NULL || platform->save_records != NULL || platform->save_backup != NULL)) {
        lv_timer_create(on_save_check, SAVE_CHECK_MS, NULL);
    }

    end_boot(boot_shown_at);
    return true;
}
