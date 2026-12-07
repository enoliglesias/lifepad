---
title: Wi-Fi and the companion page
status: active
---

# Wi-Fi and the companion page

The board can open its own Wi-Fi network and serve a small web page to a phone: the **companion page**. The phone does the typing and the reading the 480x480 screen is bad at, and the board only answers short requests. Why an access point of its own and not the home network: [ADR 0006](../adr/0006-wifi-access-point-companion-page.md).

## What it does

- **Names**: the eight saved names, typed on the phone's keyboard, and each seat's name and color.
- **Settings**: every setting of the Settings screens (table, rules, display, sound, language, layouts, Battery fitted).
- **Records**: the playgroup records ([records](../domain/records.md)), read only.
- **Games**: downloads `lifepad/GAMES.CSV` (the game archive, [archive](../domain/archive.md)) and `lifepad/SETTINGS.TXT` from the microSD card, when there is one, lists the last 10 games of the archive, and shows the screenshots the BOOT key saved (`lifepad/SHOTS`), newest first, to open or download.
- **System**: a status page with everything the board knows about itself, refreshed every 2 s, and its log (see Status), the pad's clock with **Set from this phone**, and the firmware update (see Updating the firmware).

The page shows the pad's language: it reads it when it loads and after each save, so a change made on the pad shows after a reload.

The page also sets the pad's clock: when it loads, if the pad's clock is not set or is more than 2 minutes away from the phone's, it sends the phone's local time (`PUT /api/time`) without asking. A phone keeps its own clock right, so opening the page is enough to fix a pad whose backup cell ran out or a change of daylight saving time.

## Turning it on

- **Settings → Wi-Fi** is the only place: the network is up only while that screen is shown ([screens](screens.md)). Leaving the screen any way (Back, Go to, the boot sheet) turns it off, and so do 10 minutes without a request from a phone. Wi-Fi is off at every boot and is not a setting.
- **On**: the board starts the access point and shows two QR codes: **1 · Join**, the network (`WIFI:T:WPA;S:<name>;P:<password>;;`, which phone cameras offer to join) and **2 · Open**, the page (`http://192.168.4.1/`), with the network name, the password and the address also in text. While it is on the screen does not dim or sleep. Bluetooth, on for a paired remote, goes off before the access point starts and comes back when Wi-Fi turns off ([firmware](firmware.md#remote)).
- **Network**: `Lifepad-XXXX`, where `XXXX` is the end of the board's MAC address in hex, so two pads on one table have different names. WPA2-PSK only, channel 6, up to four phones. The board is `192.168.4.1` and gives phones addresses over DHCP. Phones warn that the network has no internet, which is expected.
- **Password**: ten characters from `abcdefghjkmnpqrstuvwxyz23456789` (no 0/O, 1/l/i), new for each session so a password seen once is useless the next time (unless Same password every time is on, below). Its random bytes are drawn while the radio is on, at the end of the previous session (real entropy from the radio), or at boot for the first session, with the bootloader's entropy source. Drawing them at start would need that source, which also stops the temperature sensor's clock.
- **Same password every time** (Settings → Wi-Fi, off by default): the board keeps the first password drawn after the option is turned on and uses it at every start, so a phone or computer that joined once joins again by itself whenever the screen turns Wi-Fi on. The network name never changes anyway. It is one password per board, drawn like the others, never one shared by every pad. The option and the kept bytes live in the `lp_wifi` namespace of ESP-IDF's `nvs` partition, not in the settings, so they are not part of the backup or the companion page. Turning the option off forgets the password, and turning it on again draws a new one, which is how to change it. The screen shows and changes the option only while Wi-Fi is off; the network still runs only while the screen is open.
- **Off without the screen.** The `lp_wifi` task also turns Wi-Fi off by itself 5 s after the screen's 10-minute timeout, so no path that leaves the screen out of step keeps the network up.
- **Failure**: when the network does not start (for instance, not enough internal RAM), the screen says so and offers Try again; the board keeps playing.

## HTTP API

Served by ESP-IDF's `esp_http_server` on port 80, at most four open connections (the oldest is closed for a new one). Every response has `Cache-Control: no-store`. Bodies are UTF-8.

| Request | Answer |
|---|---|
| `GET /` | The page, gzipped (`Content-Encoding: gzip`). |
| `GET /api/info` | JSON: `version`, `lang` (`en` / `es`), `network`, `card` (whether a card is in use), `clock` (the pad's local time, `"YYYY-MM-DD HH:MM:SS"`, or `null` while it is not set). Takes the LVGL lock for the language (`503` without it). |
| `PUT /api/time` | Body: a local time, `YYYY-MM-DD HH:MM:SS` (or with a `T` between date and time), from 2000 to 2099. Sets the clock (`204`); `400` for any other body, `500` when the chip did not take it (the old time stays). |
| `GET /api/settings` | The settings and saved names as the backup text ([backup](../domain/backup.md)), `text/plain`; `500` if it cannot be written. |
| `PUT /api/settings` | Body: a backup text of 1 to `LP_BACKUP_TEXT_MAX` - 1 bytes. Applied like Restore when `lp_backup_read` accepts it (`204`); otherwise `400` and nothing changes. A body that stops arriving is dropped after two 5 s receive timeouts, so a phone that locks mid-upload never holds the server. |
| `GET /api/records` | JSON from `lp_export_records` ([export](../domain/export.md)); `500` if it does not fit. |
| `GET /api/status` | JSON: the status below. Never `503`: without the LVGL lock it leaves out the LVGL pool and sends `"game":null`. |
| `GET /api/log` | The log ring as text. |
| `POST /api/update` | Body: an app image (`application/octet-stream`) of 1 byte to the slot's size, with its `Content-Length`. Written to the slot that is not running and checked (see Updating the firmware). `200` with `{"version":"X.Y.Z"}` once the board will boot it (it restarts about a second later); otherwise the boot slot is unchanged and the answer is `400` with `not-lifepad` (not a Lifepad app for this chip), `too-old` (a version before 0.3.0), `bad-image` (the image fails its check) or `too-big`, `409` with `busy` (an update is already running, or the running app is not confirmed yet) or `500` with `flash` (a flash error). A refusal after the body started is sent once the rest has arrived (the server reads and drops it, a few seconds for 2 MB). A body that stops arriving, or Wi-Fi turned off from the pad during the upload, ends it with the boot slot unchanged. |
| `GET /api/shots` | JSON: `{"shots":[{"name":"SHOT0007.BMP","size":460866},...]}`, the screenshots in `lifepad/SHOTS` named `SHOTnnnn.BMP`, newest (highest number) first, at most 100; an empty list without a card or folder. Every screenshot has the same size, so `size` is a constant and the folder is read once (on FAT each `stat` would search it again). |
| `GET /files/shots/SHOTnnnn.BMP` | One screenshot (`image/bmp`, no `Content-Disposition`, so it shows in the page; the page's link downloads it), read like the files below. A query after the name is ignored; any other name under `/files/shots/` is `404`. Sending stops when Wi-Fi is turning off, so a slow phone does not hold the shutdown up. |
| `GET /files/games.csv`, `GET /files/settings.txt` | The card's files (`lp_sdcard_path`), sent as downloads (`Content-Disposition: attachment; filename="GAMES.CSV"` or `"SETTINGS.TXT"`) in 4 KB chunks; `404` without a card or file. They are read with the POSIX calls, which FatFs serializes with the card task's writes one operation at a time: a download that meets a write may get the file as it was mid-write (the reader never writes, so the card is safe). The server's one open file and the card task's one fill the card's two (`SD_MAX_FILES`): a second reader would make an archive write fail. |

- **The UI's state is touched only under the LVGL lock.** The handlers for the info, settings and records take it (1 s at most, else `503`), copy or apply what they need through the `lp_ui_*` functions of `ui.h` and release it; nothing slow happens while it is held. The time handler does not take it: the clock is the firmware's, not the UI's ([firmware](firmware.md), Clock).
- **Settings reuse the backup text.** The page edits the `key=value` lines and sends the whole text back, so the board validates it with the same reader the card uses: an unknown key or a bad value is skipped as on Restore, and the setters check every value. Changes apply at once: the language, brightness and sound follow, and a game in progress keeps going with the new names and colors (the table shows them when it is next shown, since the Wi-Fi screen is the one open). The last write wins; the page reloads the settings after saving.
- **Names** follow the pad's keyboard rules: up to 8 characters, A–Z, Ñ, space and `-`, upper case; the page converts and checks before sending, and the setters check again.

## The page

- One file, `companion/index.html`, with its CSS, script and both languages inline: no external fonts or scripts, since the phone has no internet on this network. The firmware build gzips it and embeds it in the app (about 16 KB).
- **Screenshots** on the Games tab: a grid of two columns, each image at the column's width (the BMP as the browser draws it, `loading="lazy"`, so only those scrolled to are fetched: about 450 KB each), with its name and a download link. The first 6 show, then "Show all N". Without screenshots the section says how to take one (the BOOT key on the board).
- Phone-first, dark, with the pad's tokens ([design rules](../../design/design-rules.md)): a top bar with the logo and the network, and the five tabs (Names, Settings, Records, Games, System) in a bar fixed at the bottom. Save to Lifepad shows over it only while Names or Settings has unsaved changes.
- **Development**: `python scripts/companion_mock.py` serves the page on `localhost` with a fake API (sample settings, records, status with no battery, and log, eight sample screenshots, a pad clock that follows the computer's local time until the page sets it with `PUT /api/time`, and an upload it checks like the board and writes nowhere; `--update-error` answers a good upload with an error, `--rolled-back VERSION` reports a rollback, `--clock-unset` starts the clock unset, as a board without a backup cell after a power cut), so it can be designed and tested in a desktop browser without the board.
- Plain `http` (no certificate is possible on a private address), so the browser's Share and clipboard APIs are unavailable: files are shared by downloading them.

## Status

`GET /api/status` gathers, in the firmware, everything below; the page shows it in sections and can download it with the log as one text report.

- **Firmware**: version (`UI_VERSION`, see Updating the firmware), build date, ESP-IDF and LVGL versions, the running slot (`ota_0` or `ota_1`) and its size, the app's ELF SHA-256 as 16 hex characters, whether this app is still waiting for its first 10 s (`pending`), and the version of an update that did not start and was rolled back (`rolled_back`, `null` when none).
- **Chip**: model and revision, cores, CPU frequency, flash and PSRAM sizes, MAC address, internal temperature (the chip's temperature sensor, installed at the first request; -1000 when it cannot be read, shown as a dash).
- **Running**: uptime, the last reset's reason and the pad's clock (`clock`, as in `/api/info`).
- **Memory**: internal RAM and PSRAM (free, lowest since boot, largest block), the LVGL pool (used, free, largest block, fragmentation) and every task's priority, stack left and share of one core's time since the previous refresh.
- **Display and touch**: frames drawn per second (LVGL draws only when something changes, so 0 at rest), the backlight level last asked for, asleep when that is 0, and the touch points the controller tracks (5).
- **Storage**: the `lp_state` NVS partition's entries (used, free, total) and the saves done and failed since boot.
- **microSD**: in use or not, card name (escaped: it comes from the card) and size, free space, the size of each Lifepad file and the last write's result (`null` before the first).
- **Battery**: `level` (%), `mv` (smoothed), `raw` (the last burst's mean ADC reading) and `usb` (a computer connected), or `null` without a fresh reading (none yet, or the last one 3 minutes old) ([firmware](firmware.md), Battery). The reading is there whether a battery is fitted or not (with none, it is the charger's output). The System tab shows Level, Voltage and Computer on USB (Yes or No), or "No reading" for `null`; Battery fitted is a switch in the Settings tab's Display card.
- **Wi-Fi**: network, channel, requests served and the phones connected, each with its signal strength and the first and last byte of its MAC address.
- **Game**: the current game as `lp_export_game` writes it, or `null` without one. The records have their own tab.
- **Log**: the board's log since boot, kept in a 16 KB ring in PSRAM (the oldest lines drop first; a line over 255 bytes is cut there, keeping its line end) as well as on the serial port (except while a USB screenshot is sent, [firmware](firmware.md), USB link).

## Updating the firmware

Why and what it costs: [ADR 0007](../adr/0007-firmware-update-over-wifi.md). The flash has two app slots ([firmware](firmware.md), Flash layout), and an update writes the one that is not running.

- **The file.** The release publishes one image, `lifepad-esp32s3.bin`, for esptool at address 0: bootloader, partition table, `otadata` and the app at 0x10000. The page takes that file or a bare app image (`lifepad.bin` from a build) and finds the app in it: a file whose app description (at byte 32 of an image) is not there but is at 0x10000 + 32 is a merged image, and the app is the rest of the file from 0x10000. The phone has no internet on the pad's network, so the file is downloaded before joining it.
- **Checks on the phone.** The image's first byte is 0xE9, its chip id is the ESP32-S3's (9), the app description's magic word is there and its project name is `lifepad`; otherwise the page says the file is not a Lifepad firmware for this board and sends nothing. A version before `LP_UPDATE_MIN_VERSION` (0.3.0), or one that does not start with "X.Y.Z" (builds before it took `git describe`), is refused too: those apps have one slot and never confirm themselves, so they would roll back at the next reset and could not take the next update; they go in over USB. It shows the file's version and build date beside the pad's version (from `/api/info`), and says so when the file is the same version or older, which it still allows.
- **Sending.** **Install X.Y.Z** sends the app with a progress bar for the upload. The board answers once the image is written and checked; the page then says Lifepad is restarting into X.Y.Z and that its Wi-Fi goes off, so the phone has to join again (from Settings → Wi-Fi on the pad) to keep using the page. An error answer shows its reason, and the pad keeps running its version.
- **On the board.** The upload's handler checks the first 288 bytes with `lp_update_check` (the same checks, in the core) and refuses the rest of the body on a mismatch (`400 not-lifepad` or `too-old`). `lp_update_begin` also refuses an image larger than the free slot (`400 too-big`), a second upload while one runs (`409 busy`, the first one untouched) and any upload while the running app is still pending (`409 busy`: ESP-IDF will not write a slot until then). The handler hands the body in pieces of up to 4 KB to the `lp_update` task, waiting for each, which writes them with `esp_ota_write` (`OTA_WITH_SEQUENTIAL_WRITES`: each sector is erased as the data reaches it, so nothing waits for a 4 MB erase), then calls `esp_ota_end`, which verifies the whole image (its checksum and SHA-256), and `esp_ota_set_boot_partition`. Every piece counts as a request, so the idle timeout cannot end a slow upload. A Turn off or Back tapped in the second before the screen shows the update makes the handler give up at the next piece (`lp_wifi_stopping`), instead of installing and restarting with Wi-Fi shown as off.
- **Restart.** After the answer, `lp_update` waits a second for the answer to leave, then until `lp_storage`, `lp_sdcard` and `lp_wifi` have nothing pending (`lp_storage_idle`, `lp_sdcard_idle`, and `lp_wifi_idle` for a write of Same password every time; 3 s at most), then restarts the board. The UI hands a change to the storage within 3 s and an upload takes longer, so a game in progress, its settings and its records are saved by then, and Play offers Resume after the restart.
- **Rollback.** The new app boots pending. Ten seconds after `lp_ui_create`, a one-shot LVGL timer (so LVGL is known to be running) marks it valid (`esp_ota_mark_app_valid_cancel_rollback`, one otadata write of tens of ms in the LVGL task, whose stack is in internal RAM) and logs it. A reset before that, whatever the cause, makes the bootloader boot the previous slot again, and the status page then shows the failed version in `rolled_back`, which the System tab explains. It is read from the other slot's state (aborted or invalid) and its app description, at boot, so it stays until the next update writes that slot. The 10 s cover the UI only: Wi-Fi is off at boot, so a new app that fails only once Wi-Fi starts is kept, and then needs USB or one more update.
- **The Wi-Fi screen** shows the update's progress and cannot be left while it runs ([screens](screens.md)).

## Memory

Measured on the board with a spike that streamed data to a phone at 730-930 KB/s: the panel showed no flicker or drift, and the touch kept up. Internal RAM is the limit:

| Internal RAM free | Without Wi-Fi code | Wi-Fi linked, off | Wi-Fi on |
|---|---|---|---|
| Default Wi-Fi configuration (spike) | 130 KB | 78 KB | 12 KB while streaming (lowest 2.4 KB) |
| Configuration below, WPA3 kept (first build) | 130 KB | 93 KB at boot (61 KB lowest during boot) | about 45 KB (lowest 7.8 KB, while starting) |
| Configuration below | 130 KB | 106 KB at boot (74 KB lowest during boot), 95 KB after a session | 52 KB (lowest 18 KB, while starting) |

The last row comes from a test build that turned Wi-Fi on and off 50 times in a row with the 16 KB stack of the `main` task still allocated (the real firmware frees it after boot, so it has about 16 KB more): every cycle worked, and the free RAM on and off, the largest free block (31.7 KB with Wi-Fi off) and the lowest point stayed the same from the first cycle to the last, so sessions neither leak nor fragment the heap.

- `SPIRAM_TRY_ALLOCATE_WIFI_LWIP`: Wi-Fi and lwIP buffers in PSRAM.
- `ESP_WIFI_STATIC_RX_BUFFER_NUM` 8: with buffers in PSRAM the default goes up to 16 static receive buffers, which stay in internal RAM and do not fit.
- `ESP_WIFI_STATIC_TX_BUFFER_NUM` 8 (16 by default) and `ESP_WIFI_RX_BA_WIN` 6 (16 with the PSRAM option): the static transmit buffers stay in internal RAM too, and 8 of them leave about 13 KB more free while Wi-Fi is on. Dynamic transmit buffers are not allowed with the PSRAM option.
- `ESP_WIFI_IRAM_OPT` and `ESP_WIFI_RX_IRAM_OPT` off: the Wi-Fi code runs from PSRAM like the rest, which frees about 18 KB.
- WPA2 only: WPA3 (SAE, also for the access point), OWE and Enterprise are not built in.
- The web server's 6 KB stack is in PSRAM (`task_caps`): its handlers never write flash. The update's flash writes run on `lp_update`, whose 6 KB stack is in internal RAM (verifying the image takes about 2 KB of it), made when an upload starts and gone when it fails (a good one ends in a restart): a flash write that has to stop the caches must not run on a stack in PSRAM. ESP-IDF's own short maps (verifying the image, reading `otadata`) only make other flash writes wait, but nothing in the update depends on that.
- Wi-Fi keeps no configuration in NVS (`nvs_enable` 0); the radio's calibration data goes to ESP-IDF's `nvs` partition, initialized at boot by `lp_wifi_init` (which also reads Same password every time from it), so later starts skip the full calibration.
- **What stays after the first session.** The netif, the default event loop (`sys_evt`) and lwIP's task (`tiT`) are made once and kept, about 11 KB; only the driver and the server come and go with each session.
- **The low while starting.** `esp_wifi_init` takes about 43 KB of internal RAM and briefly more. With WPA3 built in, the lowest free internal RAM reached 7.8 KB whatever else was tried; without it and with the server's stack in PSRAM it stays at 18 KB, above the 16 KB the status page marks in red. `lp_wifi` logs the free internal RAM, its largest block and the lowest since boot when Wi-Fi starts, comes on and goes off.
- The app grows from 1.5 MB to about 2.0 MB of its 4 MB slot.

## In the core

- `core/include/lifepad/wifi.h` (plain data and pure functions, tested on the host):
  - `lp_wifi_status_t`: the state (`LP_WIFI_OFF`, `LP_WIFI_STARTING`, `LP_WIFI_ON`, `LP_WIFI_FAILED`), the network name, the password, the page's address, the phones connected, `same` (Same password every time, reported also while off), `idle_s`, the seconds since the last request or since Wi-Fi came on (0 while not on), and `update`, the firmware update's status (below).
  - `lp_wifi_make_password(random, out)`: ten random bytes to ten characters of the alphabet above (each byte modulo 31; the slight bias costs about two hundredths of a bit of the password's 49.5, so it does not matter even for a kept one).
  - `lp_wifi_network_name(mac, out)`: "Lifepad-" and the last two bytes of the MAC address in upper-case hex.
  - `lp_wifi_join_qr(name, password, out, size)`: the `WIFI:` text of the join QR code, escaping `\`, `;`, `,`, `:` and `"`; 0 when it does not fit.
  - `LP_WIFI_IDLE_OFF_S` (600): the timeout.
- Platform hooks in `lp_ui_platform_t` ([screens](screens.md)): `wifi_start` (returns at once; false when Wi-Fi is not available), `wifi_stop` and `read_wifi` (copies the last status). All three NULL in a build without Wi-Fi. `wifi_same(on)` turns Same password every time on or off for the next starts (returns at once; false when it cannot); NULL hides the option.
- `core/include/lifepad/update.h` (pure, tested on the host):
  - `lp_update_status_t`: `state` (`LP_UPDATE_IDLE`, `LP_UPDATE_RUNNING` while the image arrives and is checked, `LP_UPDATE_RESTARTING` once the board will boot it, `LP_UPDATE_FAILED` after an update that did not install), `percent` (0..100 of the image written), `version` (the image's) and `error` (`LP_UPDATE_NOT_LIFEPAD`, `LP_UPDATE_BAD_IMAGE`, `LP_UPDATE_TOO_BIG`, `LP_UPDATE_BUSY`, `LP_UPDATE_TOO_OLD`, `LP_UPDATE_LOST` when the phone stopped sending, `LP_UPDATE_FLASH`, or `LP_UPDATE_OK`).
  - `lp_update_check(data, len, version)`: checks the first `LP_UPDATE_HEADER_SIZE` (288) bytes of an app image (the image header's magic byte and chip id, the app description's magic word and project name) and copies its version, NUL-terminated; returns `LP_UPDATE_OK`, `LP_UPDATE_TOO_OLD` for a version that does not start with "X.Y.Z" (an optional "v" first) at least `LP_UPDATE_MIN_VERSION` ("0.3.0"), or `LP_UPDATE_NOT_LIFEPAD`, which a short or NULL buffer and a version that is empty, not printable ASCII or holding `"` or `\` (it goes into JSON as is) also give; `version` is written only on `LP_UPDATE_OK`, and a version of 32 characters is cut to 31.
  - `lp_update_error_code(error)`: the API's word for an error (`ok`, `not-lifepad`, `bad-image`, `too-big`, `busy`, `too-old`, `lost`, `flash`).
  - `lp_update_build_date(date, months, out, size)`: a `__DATE__`-style date ("Dec  4 2026") as "4 Dec 2026", with the month from a list of twelve names (`LP_TEXT_MONTHS` in the UI's language); false and `out` untouched when it cannot read it or the text does not fit.
- `core/include/lifepad/clock.h` (pure, tested on the host), for the pad's clock:
  - `lp_clock_t`: a local date and time (year, month, day, hour, minute, second).
  - `lp_clock_valid(clock)`: a real date and time from 2000-01-01 00:00:00 to 2099-12-31 23:59:59, the range the PCF85063 keeps.
  - `lp_clock_to_seconds(clock, seconds)` and `lp_clock_from_seconds(seconds, clock)`: to and from seconds since 1970-01-01 00:00 of the same clock, as `read_time` gives them; false outside that range.
  - `lp_clock_parse(text, clock)`: exactly `YYYY-MM-DD HH:MM:SS` (or `T` between date and time) and a valid time; `clock` is written only on success.
  - `lp_clock_format(clock, out, size)`: the same text, NUL-terminated (`LP_CLOCK_TEXT_SIZE`, 20 bytes); 0 and `out` untouched for an invalid clock or a short buffer.
- `core/include/lifepad/shots.h` (pure, tested on the host), for the screenshot list:
  - `lp_shot_number(name)`: the number of `SHOTnnnn.BMP` exactly as the board writes it (upper case, four digits), 0..9999, or -1 for any other name, so only those names are listed or served.
  - `lp_shots_keep(numbers, count, max, number)`: adds a number to a list in descending order and keeps the `max` highest (`LP_SHOTS_MAX`, 100, for `/api/shots`); returns the new count, and leaves the list as it is for a number lower than a full list's, a negative number or invalid arguments.
- `core/include/lifepad/export.h`: the records and the game as JSON ([export](../domain/export.md)).
- The UI functions the server calls are listed in [screens](screens.md), Companion page access.
- `core/lv_conf_common.h` turns on `LV_USE_CANVAS` and `LV_USE_QRCODE` for the two codes; each draws on a small canvas in the LVGL pool.

## In the simulator

The simulator has no network. Its `wifi_start` turns "on" after half a second with a fixed network name and password, so the Wi-Fi screen and its QR codes can be designed and checked; `LIFEPAD_WIFI_PHONES` sets the phones it reports (0 by default). Its idle time counts from when it came on, so its screen also turns off after 10 minutes. Its `wifi_same` keeps the option in memory until the simulator closes, and `LIFEPAD_WIFI_SAME=1` starts with it on. Its `read_time` is the computer's local time. `LIFEPAD_WIFI_UPDATE` set to a percent (0..100), `restart` or `failed` shows the update's states on the Wi-Fi screen. The page itself is developed with `scripts/companion_mock.py`, which also takes an upload on `/api/update` (checked like the board's first bytes, written nowhere).
