---
title: "ADR 0006: Wi-Fi as the board's own access point, on only while its screen is open"
status: accepted
---

# ADR 0006: Wi-Fi as the board's own access point, on only while its screen is open

## Context

Typing names on an 8-letter on-screen keyboard, reading the playgroup records on a 480x480 screen and getting the game archive off the microSD card are all awkward. A phone does them easily, and the ESP32-S3 has Wi-Fi. But the board renders from PSRAM with little internal RAM to spare (130 KB free), the RGB panel competes with anything else that uses PSRAM bandwidth, and a pad on a game-store table should not open a network anyone can use.

## Decision

- **Its own network.** The board starts an access point and serves the page itself. It needs no router, works anywhere and never stores a home network's password. Joining the home network (to set the clock over SNTP, for instance) is left for later.
- **On only while Settings → Wi-Fi is open**, and off after 10 minutes without a request. It is not a setting, and it is off at every boot.
- **A new password every time**, ten random characters shown on the screen and in a QR code, so only people at the table can join. The owner can turn on **Same password every time** (off by default), which keeps one password drawn for that board so their own phone or computer rejoins by itself; whoever joined once can then join again while the screen is open. There is never a password shared by every pad.
- **The phone does the work.** The board serves one gzipped page and short JSON or text answers; the page renders, edits and builds the files to share.
- **Settings travel as the backup text.** The page edits and sends back the same text the microSD backup uses, so the board validates it with the reader and setters it already has.
- **Buffers in PSRAM.** Wi-Fi and lwIP allocate their buffers in PSRAM, with 8 static receive and 8 static transmit buffers, a receive window of 6, the Wi-Fi code out of IRAM and WPA2 only, which spikes on the board showed is what fits.

## Consequences

- **Memory.** About 43 KB of internal RAM while Wi-Fi runs, and about 35 KB less free even while it is off after a first session (the Wi-Fi code linked in, the netif, the event loop and lwIP's task); starting it dips to 18 KB free at the lowest. 50 sessions in a row neither leaked nor fragmented the heap. The lowest free internal RAM is logged and shown on the status page so that growth is noticed.
- **Speed.** About 730 KB/s with the Wi-Fi code in PSRAM, plenty for the page and the files.
- **No live table.** Since the network goes down when the screen is left, the phone cannot follow or control a game. That needs another decision (battery, memory, changes arriving from two places at once).
- **No HTTPS.** A private address cannot get a certificate, so the page cannot use the browser's Share or clipboard APIs.
- **Room for more.** Firmware updates over Wi-Fi added an upload endpoint and a second app slot without changing the rest ([ADR 0007](0007-firmware-update-over-wifi.md)).
