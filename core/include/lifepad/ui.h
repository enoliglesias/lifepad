/* LVGL screens. Hardware-independent: the simulator and the firmware both call lp_ui_create(). */
#ifndef LIFEPAD_UI_H
#define LIFEPAD_UI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lifepad/battery.h"
#include "lifepad/game.h"
#include "lifepad/records.h"
#include "lifepad/remote.h"
#include "lifepad/save.h"
#include "lifepad/settings.h"
#include "lifepad/sound.h"
#include "lifepad/wifi.h"

/* Native resolution of the Waveshare ESP32-S3-Touch-LCD-4. */
#define LP_SCREEN_W 480
#define LP_SCREEN_H 480

/* What the host provides to the UI. */
typedef struct {
    /* Sets the backlight in percent (0 = off). May be NULL when the target cannot control it.
     * Called from LVGL context, possibly many times per second while the slider moves: it must not
     * block or take the LVGL lock. */
    void (*set_backlight)(uint8_t percent);
    /* Reads the last blob passed to `save` into `save`; returns false when there is none. On false `save` may
     * hold part of a blob (a read that failed partway), which the UI ignores. Called once, from lp_ui_create.
     * May be NULL. */
    bool (*load)(lp_save_t *save);
    /* Stores `save` (sizeof(lp_save_t) raw bytes) and returns whether it did, or queued it for a task
     * that will. Called from LVGL context at most every 3 s and only after the state changed; it must
     * not block (on the board, hand the bytes to another task), and `save` is valid only during the
     * call, so copy it. On false the UI tries again 3 s later. May be NULL. */
    bool (*save)(const lp_save_t *save);
    /* Fills `battery` with the last battery reading and returns true, or returns false when there is no
     * reading or the last one is stale (the UI then shows no battery); a reading with `present` false means
     * the charger answered but sees no battery. Called from LVGL context at startup and every 5 s: it must
     * not block or take the LVGL lock, only copy the last reading (on the board, a task polls the charger;
     * copy its reading atomically, it may be written from another core). `battery` may be left untouched on
     * false. May be NULL. */
    bool (*read_battery)(lp_battery_t *battery);
    /* Like `load`, for the playgroup records, stored apart from the game so that neither blob's version change
     * touches the other. Called once, from lp_ui_create. May be NULL (the records then start empty). */
    bool (*load_records)(lp_records_save_t *save);
    /* Like `save`, for the records (sizeof(lp_records_save_t) raw bytes): from LVGL context, at most every 3 s
     * and only after they changed (a game counted, a winner fixed, the last game deleted, a reset); it must not
     * block, and `save` is valid only during the call. On false the UI tries again 3 s later. May be NULL. */
    bool (*save_records)(const lp_records_save_t *save);
    /* Writes the current local time (the wall clock where the table is) as seconds since 1970-01-01 00:00 of
     * that same clock, and returns true; returns false when the clock is not set. The UI shows dates from it
     * with no time zone of its own. Called from LVGL context when a game ends or its winner is fixed: it must
     * not block (on the board, the RTC is read by another task, or kept by the system clock). May be NULL:
     * games are then numbered, not dated. */
    bool (*read_time)(uint32_t *unix_seconds);
    /* Plays `sound` (lp_sound_steps gives its rhythm) and returns at once; a new sound replaces one still
     * playing. Called from LVGL context only when the Sound setting lets the sound play (lp_sound_plays) and the screen
     * is awake: it must not
     * block (on the board, a task switches the buzzer). May be NULL: nothing sounds. */
    void (*play_sound)(lp_sound_t sound);
    /* Whether the power key is pressed now. Called from LVGL context every 30 ms: it must not block (on the board, a
     * GPIO read). May be NULL: no key (knowledge/domain/power.md). */
    bool (*read_power_key)(void);
    /* Switches the board off and returns at once. Called from LVGL context once, after the UI asked for its last
     * saves (`save`, `save_records`, `save_backup`) and drew the Switching off card; the host lets those saves
     * finish, then cuts the power, or, when it cannot (on USB), sleeps until the power key is pressed and starts
     * again from the beginning. The UI changes nothing after it. May be NULL: nothing switches off. */
    void (*power_off)(void);
    /* Appends `line` (from lp_archive_line: one finished game, ending in "\r\n") to the game archive, writing
     * lp_archive_header() first when the archive is new, and returns whether it took the line. Called from LVGL
     * context when a game ends and after its winner is fixed: it must not block (on the board, a task writes the
     * card), and `line` is valid only during the call, so copy it. On false the line is lost. May be NULL: games
     * are not archived. */
    bool (*archive_game)(const char *line);
    /* Reads the settings backup (a text lp_backup_write wrote) into `text`, at most `size` - 1 bytes and a NUL,
     * and returns true; false when there is none or it cannot be read. Called once, from lp_ui_create. May be
     * NULL. */
    bool (*load_backup)(char *text, size_t size);
    /* Stores `text` (from lp_backup_write, NUL-terminated) as the settings backup in place of the last one, and
     * returns whether it did, or queued it for a task that will. Called from LVGL context at most every 3 s and
     * only after the settings changed: it must not block, and `text` is valid only during the call. On false the
     * UI tries again 3 s later. May be NULL: no backup, and the screens show no card. */
    bool (*save_backup)(const char *text);
    /* Starts the board's own Wi-Fi network and the companion page's server (knowledge/architecture/companion.md) and
     * returns at once: `read_wifi` then reports starting, then on or failed. Returns false when it cannot even try.
     * Called from LVGL context: it must not block (on the board, a task starts the network). May be NULL: the build
     * has no Wi-Fi, and so must `wifi_stop` and `read_wifi` be. */
    bool (*wifi_start)(void);
    /* Stops the network and the server, and returns at once. Called from LVGL context; harmless when already off. */
    void (*wifi_stop)(void);
    /* Copies the last Wi-Fi status into `status` and returns true. Called from LVGL context every second while the
     * Wi-Fi screen is shown: it must not block or take the LVGL lock, only copy. */
    bool (*read_wifi)(lp_wifi_status_t *status);
    /* Turns Same password every time on or off for the next starts (on: the next start draws a password that every
     * start after it reuses; off: that password is forgotten) and returns at once with true, or false when it cannot.
     * `read_wifi` reports the option in `same`. Called from LVGL context while Wi-Fi is off; it must not block. May be
     * NULL: the Wi-Fi screen does not offer the option. */
    bool (*wifi_same)(bool on);
    /* Copies the Bluetooth remote's last status (knowledge/domain/remote.md) into `status` and returns true; false
     * leaves `status` untouched and the UI keeps the last one. Called from LVGL context every 100 ms: it must not block
     * or take the LVGL lock, only copy. May be NULL: the build has no Bluetooth, and so must the four requests below
     * be. */
    bool (*read_remote)(lp_remote_status_t *status);
    /* Starts listing the remotes nearby in the status's `found` (Bluetooth comes on for it if no remote is paired)
     * and returns at once. Called from LVGL context while the Remote screen shows. */
    void (*remote_search)(void);
    /* Stops a search or a pairing, or clears a failure, and returns at once: the remote paired before, if any, stays
     * paired and its state comes back. Called from LVGL context; harmless when there is nothing to stop. */
    void (*remote_search_stop)(void);
    /* Stops the search and pairs `found[index]` of the current search, which replaces the remote paired before once
     * it has paired, and returns at once. An index the search has not listed is ignored. Called from LVGL context. */
    void (*remote_pair)(uint8_t index);
    /* Unpairs the remote, turns Bluetooth off and returns at once. Called from LVGL context. */
    void (*remote_forget)(void);
    /* The date the running firmware was built, as __DATE__ writes it ("Dec  4 2026"), which About shows beside the
     * version. Must outlive the UI. May be NULL: About shows the version alone. */
    const char *build_date;
} lp_ui_platform_t;

/* Builds every screen once on the active LVGL display and shows the main menu. Call it once, after
 * the display and input devices exist (it sets their long-press time), holding the LVGL lock; the UI
 * then runs in LVGL context only, so other tasks must take that lock before touching `game` or
 * `settings`. `game`, `settings` and `platform` must outlive the UI; `platform` may be NULL.
 * A blob from `platform->load` that lp_save_unpack accepts replaces `settings` and `game` and restores
 * the game in progress; otherwise settings that fail lp_settings_is_valid are reset to the defaults.
 * `seed` seeds the dice, the coin
 * and the first-player pick. Returns false (building nothing) if `game` or `settings` is NULL or the
 * UI was already created. */
bool lp_ui_create(lp_game_t *game, lp_settings_t *settings, const lp_ui_platform_t *platform, uint32_t seed);

/* For the companion page's server. Each must be called holding the LVGL lock, after lp_ui_create, and none blocks. */

/* Writes the current settings and saved names as the backup text (lp_backup_write) and returns its length; 0 when
 * it does not fit in `size` (LP_BACKUP_TEXT_MAX always does). */
size_t lp_ui_settings_text(char *out, size_t size);

/* Reads a backup text (lp_backup_read) and, when it is valid, applies it as Restore does, without leaving the
 * screen shown; returns whether it applied. A game in progress keeps going with the new names and colors. */
bool lp_ui_apply_settings_text(const char *text);

/* The playgroup records (lp_export_records) and the current game (lp_export_game) as JSON; returns the length, or 0
 * when there is no game or the text does not fit in `size` (LP_EXPORT_RECORDS_MAX, LP_EXPORT_GAME_MAX). */
size_t lp_ui_records_json(char *out, size_t size);
size_t lp_ui_game_json(char *out, size_t size);

/* The language the screens show. */
lp_language_t lp_ui_language(void);

#endif
