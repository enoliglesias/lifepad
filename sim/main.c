/* Desktop simulator: runs the same UI as the firmware in an SDL window, mouse acting as touch. */
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <direct.h>
#include <windows.h>
#else
#include <sys/stat.h>
#endif
#include <errno.h>

#include "lifepad/archive.h"
#include "lifepad/ui.h"
#include "lvgl.h"

/* The saved game and settings, and the playgroup records, in the working directory: the repository root when
 * launched with scripts/sim.ps1 (ignored by git). Delete them to start from the defaults. */
#define SAVE_FILE "lifepad.sav"
#define SAVE_TEMP "lifepad.sav.tmp"
#define RECORDS_FILE "lifepad_records.sav"
#define RECORDS_TEMP "lifepad_records.sav.tmp"
/* A folder `sdcard` in the working directory stands for the board's microSD card, with the board's file names in
 * it. Create it to try the game archive and the settings backup; without it the simulator has no card. */
#define CARD_DIR "sdcard/lifepad"
#define ARCHIVE_FILE CARD_DIR "/GAMES.CSV"
#define BACKUP_FILE CARD_DIR "/SETTINGS.TXT"
#define BACKUP_TEMP CARD_DIR "/SETTINGS.NEW"

static lv_obj_t *s_backlight;

/* The SDL window has no backlight, so a black overlay that ignores touches stands in for it. */
static void set_backlight(uint8_t percent)
{
    const uint32_t clamped = percent > 100 ? 100 : percent;
    lv_obj_set_style_bg_opa(s_backlight, (lv_opa_t)((100 - clamped) * 230 / 100), 0);
}

static bool read_blob(const char *path, void *blob, size_t size)
{
    SDL_RWops *file = SDL_RWFromFile(path, "rb");
    if (file == NULL) {
        return false;
    }
    /* A file of another size comes from a build with a different layout. */
    const Sint64 stored = SDL_RWsize(file);
    const size_t read = stored == (Sint64)size ? SDL_RWread(file, blob, size, 1) : 0;
    SDL_RWclose(file);
    return read == 1;
}

/* Replaces `to` with `from` in one step, so the old save stays until the new one is complete. */
static bool replace_file(const char *from, const char *to)
{
#ifdef _WIN32
    return MoveFileExA(from, to, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
    return rename(from, to) == 0;
#endif
}

/* Written to a temporary file first, so a crash mid-write never leaves a half-written save. */
static bool write_blob(const char *path, const char *temp, const void *blob, size_t size)
{
    SDL_RWops *file = SDL_RWFromFile(temp, "wb");
    if (file == NULL) {
        SDL_Log("Could not write %s: %s", temp, SDL_GetError());
        return false;
    }
    const size_t written = SDL_RWwrite(file, blob, size, 1);
    if (SDL_RWclose(file) != 0 || written != 1) {
        SDL_Log("Could not write %s", temp);
        remove(temp);
        return false;
    }
    if (!replace_file(temp, path)) {
        SDL_Log("Could not replace %s", path);
        return false;
    }
    return true;
}

static bool load_state(lp_save_t *save)
{
    return read_blob(SAVE_FILE, save, sizeof *save);
}

static bool save_state(const lp_save_t *save)
{
    return write_blob(SAVE_FILE, SAVE_TEMP, save, sizeof *save);
}

static bool load_records(lp_records_save_t *save)
{
    return read_blob(RECORDS_FILE, save, sizeof *save);
}

static bool save_records(const lp_records_save_t *save)
{
    return write_blob(RECORDS_FILE, RECORDS_TEMP, save, sizeof *save);
}

/* Whether the card folder is there, creating its `lifepad` folder as the board does. */
static bool card_present(void)
{
#ifdef _WIN32
    const int made = _mkdir(CARD_DIR);
#else
    const int made = mkdir(CARD_DIR, 0775);
#endif
    return made == 0 || errno == EEXIST;
}

static bool archive_game(const char *line)
{
    SDL_RWops *file = SDL_RWFromFile(ARCHIVE_FILE, "ab");
    if (file == NULL) {
        SDL_Log("Could not open %s: %s", ARCHIVE_FILE, SDL_GetError());
        return false;
    }
    const char *header = lp_archive_header();
    bool ok = SDL_RWsize(file) > 0 || SDL_RWwrite(file, header, strlen(header), 1) == 1;
    ok = ok && SDL_RWwrite(file, line, strlen(line), 1) == 1;
    ok = SDL_RWclose(file) == 0 && ok;
    if (!ok) {
        SDL_Log("Could not write %s", ARCHIVE_FILE);
    }
    return ok;
}

static bool load_backup(char *text, size_t size)
{
    SDL_RWops *file = SDL_RWFromFile(BACKUP_FILE, "rb");
    if (file == NULL || size == 0) {
        if (file != NULL) {
            SDL_RWclose(file);
        }
        return false;
    }
    const size_t read = SDL_RWread(file, text, 1, size - 1);
    SDL_RWclose(file);
    text[read] = '\0';
    return read > 0;
}

static bool save_backup(const char *text)
{
    return write_blob(BACKUP_FILE, BACKUP_TEMP, text, strlen(text));
}

/* Days from 1970-01-01 to a date of the proleptic Gregorian calendar (Howard Hinnant's days_from_civil). */
static int64_t days_from_civil(int64_t year, int64_t month, int64_t day)
{
    year -= month <= 2;
    const int64_t era = (year >= 0 ? year : year - 399) / 400;
    const int64_t yoe = year - era * 400;
    const int64_t doy = (153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1;
    const int64_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

/* The computer's local wall clock, as seconds since 1970-01-01 00:00 of that clock; it fits 32 bits until 2106. */
static bool read_time(uint32_t *seconds)
{
    const time_t now = time(NULL);
    struct tm local = {0};
#ifdef _WIN32
    const bool ok = now > 0 && localtime_s(&local, &now) == 0;
#else
    const bool ok = now > 0 && localtime_r(&now, &local) != NULL;
#endif
    if (!ok) {
        return false;
    }
    const int64_t days = days_from_civil(local.tm_year + 1900, local.tm_mon + 1, local.tm_mday);
    const int64_t wall = days * 86400 + local.tm_hour * 3600 + local.tm_min * 60 + local.tm_sec;
    if (wall <= 0 || wall > UINT32_MAX) {
        return false;
    }
    *seconds = (uint32_t)wall;
    return true;
}

/* The computer's own battery, if it has one. LIFEPAD_BATTERY replaces it to show any state: a whole percent
 * from 0 to 100 with a trailing "+" for external power ("12", "47+"; a leading sign, as in "+47", is just
 * the number's sign), or anything else (such as "none") for no battery. LIFEPAD_BATTERY_MV sets the voltage the
 * Battery screen shows, in millivolts (none without it). */
static uint16_t forced_mv(void)
{
    const char *value = SDL_getenv("LIFEPAD_BATTERY_MV");
    char *end = NULL;
    const long mv = value != NULL ? strtol(value, &end, 10) : 0;
    return value != NULL && end != value && *end == '\0' && mv > 0 && mv <= UINT16_MAX ? (uint16_t)mv : 0;
}

static bool read_battery(lp_battery_t *battery)
{
    const char *forced = SDL_getenv("LIFEPAD_BATTERY");
    if (forced != NULL) {
        char *end = NULL;
        const long percent = strtol(forced, &end, 10);
        if (end == forced || percent < 0 || percent > 100 || (*end != '\0' && strcmp(end, "+") != 0)) {
            return false;
        }
        *battery = (lp_battery_t){
            .present = true, .external_power = *end == '+', .percent = (uint8_t)percent, .mv = forced_mv()};
        return true;
    }
    int percent = -1;
    const SDL_PowerState state = SDL_GetPowerInfo(NULL, &percent);
    const bool known = state == SDL_POWERSTATE_ON_BATTERY || state == SDL_POWERSTATE_CHARGING || state == SDL_POWERSTATE_CHARGED;
    if (!known || percent < 0 || percent > 100) {
        return false;
    }
    *battery = (lp_battery_t){.present = true, .external_power = state != SDL_POWERSTATE_ON_BATTERY, .percent = (uint8_t)percent};
    return true;
}

/* The simulator has no buzzer: the log shows what the board would play. */
static void play_sound(lp_sound_t sound)
{
    static const char *const k_names[LP_SOUND_COUNT] = {
        [LP_SOUND_ALERT] = "alert", [LP_SOUND_FANFARE] = "fanfare", [LP_SOUND_TURN] = "turn",
        [LP_SOUND_TICK] = "tick",   [LP_SOUND_LAND] = "land",
    };
    SDL_Log("Sound: %s", (unsigned)sound < LP_SOUND_COUNT ? k_names[sound] : "unknown");
}

/* The simulator has no network: Wi-Fi "comes on" half a second after it is started, with a fixed network and no
 * server, so the Wi-Fi screen can be designed. LIFEPAD_WIFI_PHONES sets the phones it reports, and
 * LIFEPAD_WIFI_UPDATE a firmware update's state: a percent, "restart" or "failed". */
static void fake_update(lp_update_status_t *update)
{
    const char *value = SDL_getenv("LIFEPAD_WIFI_UPDATE");
    if (value == NULL || value[0] == '\0') {
        return;
    }
    snprintf(update->version, sizeof update->version, "0.3.0");
    if (strcmp(value, "restart") == 0) {
        update->state = LP_UPDATE_RESTARTING;
    } else if (strcmp(value, "failed") == 0) {
        update->state = LP_UPDATE_FAILED;
        update->error = LP_UPDATE_BAD_IMAGE;
    } else {
        const int percent = atoi(value);
        update->state = LP_UPDATE_RUNNING;
        update->percent = (uint8_t)(percent < 0 ? 0 : percent > 100 ? 100 : percent);
    }
}

static uint32_t s_wifi_since;
static lp_wifi_state_t s_wifi_state = LP_WIFI_OFF;

static bool wifi_start(void)
{
    s_wifi_state = LP_WIFI_STARTING;
    s_wifi_since = SDL_GetTicks();
    return true;
}

static void wifi_stop(void)
{
    s_wifi_state = LP_WIFI_OFF;
}

/* Same password every time, kept until the simulator closes; LIFEPAD_WIFI_SAME=1 starts with it on. */
static int s_wifi_same = -1;

static bool wifi_same_on(void)
{
    if (s_wifi_same < 0) {
        const char *value = SDL_getenv("LIFEPAD_WIFI_SAME");
        s_wifi_same = value != NULL && strcmp(value, "1") == 0;
    }
    return s_wifi_same == 1;
}

static bool wifi_same(bool on)
{
    s_wifi_same = on;
    return true;
}

static bool read_wifi(lp_wifi_status_t *status)
{
    const uint32_t now = SDL_GetTicks();
    if (s_wifi_state == LP_WIFI_STARTING && now - s_wifi_since >= 500) {
        s_wifi_state = LP_WIFI_ON;
        s_wifi_since = now;
    }
    memset(status, 0, sizeof *status);
    status->state = s_wifi_state;
    status->same = wifi_same_on();
    if (s_wifi_state == LP_WIFI_ON) {
        static const uint8_t mac[6] = {0x02, 0x00, 0x00, 0x00, 0x7f, 0x3a};
        static const uint8_t random[LP_WIFI_PASSWORD_LEN] = {9, 17, 10, 23, 12, 30, 13, 0, 24, 20};
        lp_wifi_network_name(mac, status->name);
        lp_wifi_make_password(random, status->password);
        snprintf(status->url, sizeof status->url, "http://192.168.4.1/");
        const char *phones = SDL_getenv("LIFEPAD_WIFI_PHONES");
        status->phones = phones != NULL ? (uint8_t)atoi(phones) : 0;
        status->idle_s = (now - s_wifi_since) / 1000u;
        fake_update(&status->update);
    }
    return true;
}

/* The simulator has no radio: a fake remote (knowledge/domain/remote.md, "In the simulator"). A search finds two
 * remotes, a pick pairs a second and a half later, and F8 is the paired remote's button. LIFEPAD_REMOTE=connected, asleep
 * or failed starts in that state. Wi-Fi pauses it, as on the board. */
#define REMOTE_FIRST_FOUND_MS 1000u
#define REMOTE_SECOND_FOUND_MS 1500u
#define REMOTE_PAIR_MS 1500u
#define REMOTE_BATTERY 80

static lp_remote_status_t s_remote;
static bool s_remote_paired;
static char s_remote_paired_name[LP_REMOTE_NAME_SIZE];
static uint32_t s_remote_since;
static bool s_remote_key_down;

static void remote_set_paired_state(void)
{
    s_remote.found_count = 0;
    if (!s_remote_paired) {
        s_remote.state = LP_REMOTE_NONE;
        s_remote.name[0] = '\0';
        s_remote.battery = -1;
        return;
    }
    snprintf(s_remote.name, sizeof s_remote.name, "%s", s_remote_paired_name);
    if (s_wifi_state != LP_WIFI_OFF) {
        s_remote.state = LP_REMOTE_PAUSED;
        s_remote.battery = -1;
    } else if (s_remote.state != LP_REMOTE_WAITING) {
        s_remote.state = LP_REMOTE_CONNECTED;
        s_remote.battery = REMOTE_BATTERY;
    }
}

static void remote_init(void)
{
    s_remote.battery = -1;
    const char *value = SDL_getenv("LIFEPAD_REMOTE");
    if (value == NULL) {
        return;
    }
    if (strcmp(value, "connected") == 0 || strcmp(value, "asleep") == 0) {
        s_remote_paired = true;
        snprintf(s_remote_paired_name, sizeof s_remote_paired_name, "TupSelfie");
        s_remote.state = strcmp(value, "asleep") == 0 ? LP_REMOTE_WAITING : LP_REMOTE_CONNECTED;
        remote_set_paired_state();
    } else if (strcmp(value, "failed") == 0) {
        s_remote.state = LP_REMOTE_FAILED;
        snprintf(s_remote.name, sizeof s_remote.name, "TupSelfie");
    }
}

static void remote_search(void)
{
    s_remote.state = LP_REMOTE_SEARCHING;
    s_remote.found_count = 0;
    s_remote_since = SDL_GetTicks();
}

static void remote_search_stop(void)
{
    if (s_remote.state == LP_REMOTE_SEARCHING || s_remote.state == LP_REMOTE_PAIRING ||
        s_remote.state == LP_REMOTE_FAILED) {
        s_remote.state = LP_REMOTE_NONE;
        remote_set_paired_state();
    }
}

static void remote_pair(uint8_t index)
{
    if (s_remote.state != LP_REMOTE_SEARCHING || index >= s_remote.found_count) {
        return;
    }
    s_remote.state = LP_REMOTE_PAIRING;
    snprintf(s_remote.name, sizeof s_remote.name, "%s", s_remote.found[index].name);
    s_remote_since = SDL_GetTicks();
}

static void remote_forget(void)
{
    s_remote_paired = false;
    s_remote.state = LP_REMOTE_NONE;
    remote_set_paired_state();
}

static bool read_remote(lp_remote_status_t *status)
{
    const uint32_t elapsed = SDL_GetTicks() - s_remote_since;
    if (s_remote.state == LP_REMOTE_SEARCHING) {
        static const lp_remote_found_t k_found[] = {{"TupSelfie", -47}, {"Remote 9EFE", -78}};
        s_remote.found_count = elapsed >= REMOTE_SECOND_FOUND_MS ? 2u : elapsed >= REMOTE_FIRST_FOUND_MS ? 1u : 0u;
        memcpy(s_remote.found, k_found, sizeof k_found);
    } else if (s_remote.state == LP_REMOTE_PAIRING && elapsed >= REMOTE_PAIR_MS) {
        s_remote_paired = true;
        snprintf(s_remote_paired_name, sizeof s_remote_paired_name, "%s", s_remote.name);
        s_remote.state = LP_REMOTE_CONNECTED;
        remote_set_paired_state();
    } else if (s_remote_paired && s_remote.state != LP_REMOTE_PAUSED && s_wifi_state != LP_WIFI_OFF) {
        remote_set_paired_state();
    } else if (s_remote.state == LP_REMOTE_PAUSED && s_wifi_state == LP_WIFI_OFF) {
        s_remote.state = LP_REMOTE_CONNECTED;
        remote_set_paired_state();
    }
    const bool down = SDL_GetKeyboardState(NULL)[SDL_SCANCODE_F8] != 0;
    if (down && !s_remote_key_down &&
        (s_remote.state == LP_REMOTE_CONNECTED || s_remote.state == LP_REMOTE_WAITING)) {
        s_remote.presses++;
        /* The press that wakes a sleeping remote counts, as the board counts its reconnection. */
        s_remote.state = LP_REMOTE_CONNECTED;
        remote_set_paired_state();
    }
    s_remote_key_down = down;
    *status = s_remote;
    return true;
}

/* F9 stands for the board's power key (F12 breaks into an attached debugger on Windows). */
static bool read_power_key(void)
{
    return SDL_GetKeyboardState(NULL)[SDL_SCANCODE_F9] != 0;
}

/* The saves are written as they are asked for, so the window only has to show the card for a moment. */
#define POWER_OFF_SHOW_MS 1500u
static uint32_t s_power_off_at;
static bool s_power_off;

static void power_off(void)
{
    SDL_Log("Switching off");
    s_power_off = true;
    s_power_off_at = SDL_GetTicks();
}

int main(void)
{
    lv_init();
    lv_tick_set_cb(SDL_GetTicks);

    lv_display_t *display = lv_sdl_window_create(LP_SCREEN_W, LP_SCREEN_H);
    if (display == NULL) {
        SDL_Log("Could not create the SDL window: %s", SDL_GetError());
        return 1;
    }
    lv_sdl_mouse_create();

    s_backlight = lv_obj_create(lv_layer_sys());
    lv_obj_remove_style_all(s_backlight);
    lv_obj_set_size(s_backlight, LP_SCREEN_W, LP_SCREEN_H);
    lv_obj_set_style_bg_color(s_backlight, lv_color_black(), 0);
    lv_obj_remove_flag(s_backlight, LV_OBJ_FLAG_CLICKABLE);

    static lp_game_t game;
    static lp_settings_t settings;
    static lp_ui_platform_t platform = {
        .set_backlight = set_backlight,
        .load = load_state,
        .save = save_state,
        .read_battery = read_battery,
        .load_records = load_records,
        .save_records = save_records,
        .read_time = read_time,
        .play_sound = play_sound,
        .read_power_key = read_power_key,
        .power_off = power_off,
        .wifi_start = wifi_start,
        .wifi_stop = wifi_stop,
        .read_wifi = read_wifi,
        .wifi_same = wifi_same,
        .read_remote = read_remote,
        .remote_search = remote_search,
        .remote_search_stop = remote_search_stop,
        .remote_pair = remote_pair,
        .remote_forget = remote_forget,
        .build_date = __DATE__,
    };
    remote_init();
    if (card_present()) {
        platform.archive_game = archive_game;
        platform.load_backup = load_backup;
        platform.save_backup = save_backup;
    }
    lp_settings_defaults(&settings);
    if (!lp_ui_create(&game, &settings, &platform, (uint32_t)time(NULL) ^ SDL_GetTicks())) {
        SDL_Log("Could not build the UI");
        return 1;
    }

    while (!s_power_off || SDL_GetTicks() - s_power_off_at < POWER_OFF_SHOW_MS) {
        const uint32_t wait_ms = lv_timer_handler();
        SDL_Delay(wait_ms);
    }
    return 0;
}
