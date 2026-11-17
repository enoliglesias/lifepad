#include "ui_internal.h"

#define IDLE_CHECK_MS 1000
#define DIM_AFTER_MS 60000u
#define LONG_PRESS_MS 500
#define MS_PER_MINUTE 60000u

lpui_state_t lpui_state;

static lv_obj_t *s_sleep_overlay;
static bool s_sleeping;
static bool s_dimmed;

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

void lpui_show_menu(void)
{
    lpui_sheets_close();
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

/* The touch that wakes the screen lands on this overlay, so it never reaches the game below. */
static void on_wake(lv_event_t *e)
{
    (void)e;
    s_sleeping = false;
    lv_obj_add_flag(s_sleep_overlay, LV_OBJ_FLAG_HIDDEN);
    lpui_apply_brightness();
}

static void on_idle_check(lv_timer_t *timer)
{
    (void)timer;
    if (s_sleeping) {
        return;
    }
    const lp_settings_t *settings = lpui_state.settings;
    const uint32_t inactive = lv_display_get_inactive_time(NULL);
    const bool keep_awake = settings->stay_awake_in_game && lpui_table_is_screen(lv_screen_active());
    const uint32_t sleep_ms = (uint32_t)settings->sleep_minutes * MS_PER_MINUTE;

    if (sleep_ms > 0 && !keep_awake && inactive >= sleep_ms) {
        s_sleeping = true;
        lv_obj_remove_flag(s_sleep_overlay, LV_OBJ_FLAG_HIDDEN);
        set_backlight(0);
    } else if (settings->dim_when_idle && inactive >= DIM_AFTER_MS) {
        if (!s_dimmed) {
            s_dimmed = true;
            set_backlight((uint8_t)LV_MAX(settings->brightness / 4, 5));
        }
    } else if (s_dimmed) {
        lpui_apply_brightness();
    }
}

bool lp_ui_create(lp_game_t *game, lp_settings_t *settings, const lp_ui_platform_t *platform, uint32_t seed)
{
    static bool s_created;
    if (s_created || game == NULL || settings == NULL) {
        return false;
    }
    s_created = true;
    /* Settings may come from storage; out-of-range values would index past the UI's tables. */
    if (!lp_settings_is_valid(settings)) {
        lp_settings_defaults(settings);
    }
    lpui_state = (lpui_state_t){
        .game = game,
        .settings = settings,
        .platform = platform,
        .format = LP_FORMAT_COMMANDER,
        .in_game = false,
    };
    lp_rng_seed(&lpui_state.rng, seed);

    /* Holding a life zone repeats in steps of 10 after half a second, as the user guide says. */
    for (lv_indev_t *indev = lv_indev_get_next(NULL); indev != NULL; indev = lv_indev_get_next(indev)) {
        lv_indev_set_long_press_time(indev, LONG_PRESS_MS);
    }

    lpui_theme_init();
    lpui_menu_create();
    lpui_tools_create();
    lpui_tables_create();
    lpui_settings_create();
    lpui_sheets_create();

    s_sleep_overlay = lpui_box(lv_layer_sys(), LP_SCREEN_W, LP_SCREEN_H);
    lpui_fill(s_sleep_overlay, 0x000000, LV_OPA_COVER, 0);
    lv_obj_add_flag(s_sleep_overlay, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(s_sleep_overlay, on_wake, LV_EVENT_CLICKED, NULL);
    lv_timer_create(on_idle_check, IDLE_CHECK_MS, NULL);

    lpui_apply_brightness();
    lpui_show_menu();
    return true;
}
