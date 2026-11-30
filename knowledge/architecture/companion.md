---
title: Wi-Fi and the companion page
status: active
---

# Wi-Fi and the companion page

The board can open its own Wi-Fi network and serve a small web page to a phone: the **companion page**. The phone does the typing and the reading the 480x480 screen is bad at, and the board only answers short requests. Why an access point of its own and not the home network: [ADR 0006](../adr/0006-wifi-access-point-companion-page.md).

## What it does

- **Names**: the eight saved names, typed on the phone's keyboard, and each seat's name and color.
- **Settings**: every setting of the Settings screens (table, rules, display, sound, language, layouts).
- **Records**: the playgroup records ([records](../domain/records.md)), read only.
- **Games**: downloads `lifepad/GAMES.CSV` (the game archive, [archive](../domain/archive.md)) and `lifepad/SETTINGS.TXT` from the microSD card, when there is one, and lists the last 10 games of the archive.
- **System**: a status page with everything the board knows about itself, refreshed every 2 s, and its log (see Status).

The page shows the pad's language: it reads it when it loads and after each save, so a change made on the pad shows after a reload.

## Turning it on

- **Settings → Wi-Fi** is the only place: the network is up only while that screen is shown ([screens](screens.md)). Leaving the screen any way (Back, Go to, the boot sheet) turns it off, and so do 10 minutes without a request from a phone. Wi-Fi is off at every boot and is not a setting.
- **On**: the board starts the access point and shows two QR codes: **1 · Join**, the network (`WIFI:T:WPA;S:<name>;P:<password>;;`, which phone cameras offer to join) and **2 · Open**, the page (`http://192.168.4.1/`), with the network name, the password and the address also in text. While it is on the screen does not dim or sleep.
- **Network**: `Lifepad-XXXX`, where `XXXX` is the end of the board's MAC address in hex, so two pads on one table have different names. WPA2-PSK only, channel 6, up to four phones. The board is `192.168.4.1` and gives phones addresses over DHCP. Phones warn that the network has no internet, which is expected.
- **Password**: ten characters from `abcdefghjkmnpqrstuvwxyz23456789` (no 0/O, 1/l/i), new for each session so a password seen once is useless the next time. Its random bytes are drawn while the radio is on, at the end of the previous session (real entropy from the radio), or at boot for the first session, with the bootloader's entropy source. Drawing them at start would need that source, which also stops the temperature sensor's clock.
- **Off without the screen.** The `lp_wifi` task also turns Wi-Fi off by itself 5 s after the screen's 10-minute timeout, so no path that leaves the screen out of step keeps the network up.
- **Failure**: when the network does not start (for instance, not enough internal RAM), the screen says so and offers Try again; the board keeps playing.

## HTTP API

Served by ESP-IDF's `esp_http_server` on port 80, at most four open connections (the oldest is closed for a new one). Every response has `Cache-Control: no-store`. Bodies are UTF-8.

| Request | Answer |
|---|---|
| `GET /` | The page, gzipped (`Content-Encoding: gzip`). |
| `GET /api/info` | JSON: `version`, `lang` (`en` / `es`), `network`, `card` (whether a card is in use). Takes the LVGL lock for the language (`503` without it). |
| `GET /api/settings` | The settings and saved names as the backup text ([backup](../domain/backup.md)), `text/plain`; `500` if it cannot be written. |
| `PUT /api/settings` | Body: a backup text of 1 to `LP_BACKUP_TEXT_MAX` - 1 bytes. Applied like Restore when `lp_backup_read` accepts it (`204`); otherwise `400` and nothing changes. A body that stops arriving is dropped after two 5 s receive timeouts, so a phone that locks mid-upload never holds the server. |
| `GET /api/records` | JSON from `lp_export_records` ([export](../domain/export.md)); `500` if it does not fit. |
| `GET /api/status` | JSON: the status below. Never `503`: without the LVGL lock it leaves out the LVGL pool and sends `"game":null`. |
| `GET /api/log` | The log ring as text. |
| `GET /files/games.csv`, `GET /files/settings.txt` | The card's files (`lp_sdcard_path`), sent as downloads (`Content-Disposition: attachment; filename="GAMES.CSV"` or `"SETTINGS.TXT"`) in 4 KB chunks; `404` without a card or file. They are read with the POSIX calls, which FatFs serializes with the card task's writes one operation at a time: a download that meets a write may get the file as it was mid-write (the reader never writes, so the card is safe). The server's one open file and the card task's one fill the card's two (`SD_MAX_FILES`): a second reader would make an archive write fail. |

- **The UI's state is touched only under the LVGL lock.** The handlers for the info, settings and records take it (1 s at most, else `503`), copy or apply what they need through the `lp_ui_*` functions of `ui.h` and release it; nothing slow happens while it is held.
- **Settings reuse the backup text.** The page edits the `key=value` lines and sends the whole text back, so the board validates it with the same reader the card uses: an unknown key or a bad value is skipped as on Restore, and the setters check every value. Changes apply at once: the language, brightness and sound follow, and a game in progress keeps going with the new names and colors (the table shows them when it is next shown, since the Wi-Fi screen is the one open). The last write wins; the page reloads the settings after saving.
- **Names** follow the pad's keyboard rules: up to 8 characters, A–Z, Ñ, space and `-`, upper case; the page converts and checks before sending, and the setters check again.

## The page

- One file, `companion/index.html`, with its CSS, script and both languages inline: no external fonts or scripts, since the phone has no internet on this network. The firmware build gzips it and embeds it in the app (about 13 KB).
- Phone-first, dark, with the pad's tokens ([design rules](../../design/design-rules.md)): a top bar with the logo and the network, and the five tabs (Names, Settings, Records, Games, System) in a bar fixed at the bottom. Save to Lifepad shows over it only while Names or Settings has unsaved changes.
- **Development**: `python scripts/companion_mock.py` serves the page on `localhost` with a fake API (sample settings, records, status and log), so it can be designed and tested in a desktop browser without the board.
- Plain `http` (no certificate is possible on a private address), so the browser's Share and clipboard APIs are unavailable: files are shared by downloading them.

## Status

`GET /api/status` gathers, in the firmware, everything below; the page shows it in sections and can download it with the log as one text report.

- **Firmware**: version (`git describe` at build time), build date, ESP-IDF and LVGL versions, the app partition's size, the app's ELF SHA-256 as 16 hex characters.
- **Chip**: model and revision, cores, CPU frequency, flash and PSRAM sizes, MAC address, internal temperature (the chip's temperature sensor, installed at the first request; -1000 when it cannot be read, shown as a dash).
- **Running**: uptime and the last reset's reason.
- **Memory**: internal RAM and PSRAM (free, lowest since boot, largest block), the LVGL pool (used, free, largest block, fragmentation) and every task's priority, stack left and share of one core's time since the previous refresh.
- **Display and touch**: frames drawn per second (LVGL draws only when something changes, so 0 at rest), the backlight level last asked for, asleep when that is 0, and the touch points the controller tracks (5).
- **Storage**: the `lp_state` NVS partition's entries (used, free, total) and the saves done and failed since boot.
- **microSD**: in use or not, card name (escaped: it comes from the card) and size, free space, the size of each Lifepad file and the last write's result (`null` before the first).
- **Battery**: none yet (`null`): the board does not read its battery.
- **Wi-Fi**: network, channel, requests served and the phones connected, each with its signal strength and the first and last byte of its MAC address.
- **Game**: the current game as `lp_export_game` writes it, or `null` without one. The records have their own tab.
- **Log**: the board's log since boot, kept in a 16 KB ring in PSRAM (the oldest lines drop first; a line over 255 bytes is cut there, keeping its line end) as well as on the serial port.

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
- The web server's 6 KB stack is in PSRAM (`task_caps`): its handlers never write flash.
- Wi-Fi keeps no configuration in NVS (`nvs_enable` 0); the radio's calibration data goes to ESP-IDF's `nvs` partition, initialized when Wi-Fi first starts, so later starts skip the full calibration.
- **What stays after the first session.** The netif, the default event loop (`sys_evt`) and lwIP's task (`tiT`) are made once and kept, about 11 KB; only the driver and the server come and go with each session.
- **The low while starting.** `esp_wifi_init` takes about 43 KB of internal RAM and briefly more. With WPA3 built in, the lowest free internal RAM reached 7.8 KB whatever else was tried; without it and with the server's stack in PSRAM it stays at 18 KB, above the 16 KB the status page marks in red. `lp_wifi` logs the free internal RAM, its largest block and the lowest since boot when Wi-Fi starts, comes on and goes off.
- The app grows from 1.5 MB to about 2.0 MB of its 4 MB partition.

## In the core

- `core/include/lifepad/wifi.h` (plain data and pure functions, tested on the host):
  - `lp_wifi_status_t`: the state (`LP_WIFI_OFF`, `LP_WIFI_STARTING`, `LP_WIFI_ON`, `LP_WIFI_FAILED`), the network name, the password, the page's address, the phones connected and `idle_s`, the seconds since the last request or since Wi-Fi came on (0 while not on).
  - `lp_wifi_make_password(random, out)`: ten random bytes to ten characters of the alphabet above (each byte modulo 31; the slight bias does not matter for a password that lives minutes).
  - `lp_wifi_network_name(mac, out)`: "Lifepad-" and the last two bytes of the MAC address in upper-case hex.
  - `lp_wifi_join_qr(name, password, out, size)`: the `WIFI:` text of the join QR code, escaping `\`, `;`, `,`, `:` and `"`; 0 when it does not fit.
  - `LP_WIFI_IDLE_OFF_S` (600): the timeout.
- Platform hooks in `lp_ui_platform_t` ([screens](screens.md)): `wifi_start` (returns at once; false when Wi-Fi is not available), `wifi_stop` and `read_wifi` (copies the last status). All three NULL in a build without Wi-Fi.
- `core/include/lifepad/export.h`: the records and the game as JSON ([export](../domain/export.md)).
- The UI functions the server calls are listed in [screens](screens.md), Companion page access.
- `core/lv_conf_common.h` turns on `LV_USE_CANVAS` and `LV_USE_QRCODE` for the two codes; each draws on a small canvas in the LVGL pool.

## In the simulator

The simulator has no network. Its `wifi_start` turns "on" after half a second with a fixed network name and password, so the Wi-Fi screen and its QR codes can be designed and checked; `LIFEPAD_WIFI_PHONES` sets the phones it reports (0 by default). Its idle time counts from when it came on, so its screen also turns off after 10 minutes. The page itself is developed with `scripts/companion_mock.py`.
