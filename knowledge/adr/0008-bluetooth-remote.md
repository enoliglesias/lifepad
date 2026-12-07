---
title: "ADR 0008: A Bluetooth LE remote, with the pad as HID host"
status: accepted
---

# ADR 0008: A Bluetooth LE remote, with the pad as HID host

## Context

Ending a turn means tapping the gold name pill, which for half the table is on the far side of the pad. A button on the table is quicker and lets the pad sit wherever it is best seen. The ESP32-S3 has Bluetooth LE 5 (no Classic Bluetooth), and cheap BLE remotes exist: camera shutters, page turners, macro keypads. Internal RAM is the board's tight resource (about 99 KB free while idle, see [firmware](../architecture/firmware.md#memory)), and the Wi-Fi companion page already needs most of it while it runs.

## Decision

- **The pad is a BLE HID host.** Any remote that pairs as a BLE keyboard or consumer-control device works, with nothing to install on it; a key press is a press, whatever key it sends. Our own big button, later, is an ESP32-C3 that presents itself as such a keyboard, so it needs nothing new on the pad.
- **NimBLE, with our own small HID client on its GATT client.** NimBLE is the smaller of ESP-IDF's two hosts and runs its memory from PSRAM. ESP-IDF's `esp_hid` host was tried in the spike and left out: it reads the whole HID description at every connection (2.7 s of a 3 s reconnection, so the press that woke the remote would end the turn 3 s late), blocks its caller for up to 30 s per attempt, and needs the peripheral role and an event task. The pad only needs to know that a key went down, so it keeps the input reports' handles from the pairing and, on a reconnection, only encrypts the link and turns their notifications on. The report map is not read: any key counts.
- **One remote, shared by the table**, paired from Settings → Remote by picking it from a list of what is nearby. One button per seat is left for later.
- **Bluetooth on only while a remote is paired** (or the Remote screen searches), and **never with Wi-Fi**: the companion page stops it and it starts again afterwards.
- **The controller's code in flash** (`BT_CTRL_RUN_IN_FLASH_ONLY`): code and read-only data run from PSRAM here, so flash writes do not stop it, and it frees about 20 KB of internal RAM that otherwise stays taken even with Bluetooth off.
- **A reconnection after the remote's own sleep counts as a press**, since the press that wakes a sleeping remote is not sent ([remote](../domain/remote.md)).

## Consequences

- **Memory.** About 11 KB of internal RAM always (the code and data linked in, and the `lp_remote` task's stack), measured on the board; Wi-Fi now runs with about 52 KB free and a lowest point of 19 KB while starting, still above the 16 KB the status page marks in red. While Bluetooth runs it takes about 34 KB more, with a lowest point of 40 KB free (the spike, with `esp_hid` and the controller's code in IRAM, reached 7.7 KB). With a remote paired, 20 Wi-Fi sessions in a row, each one turning Bluetooth off and on again, leaked nothing and took the lowest point to about 17.5 KB, still above that red mark.
- **Flash.** The app grows by about 360 KB (2.16 to 2.52 MB), within the 4 MB slots; with code run from PSRAM, the same amount of PSRAM is taken (3.4 MB stay free).
- **Battery.** The pad keeps a connection attempt open whenever the remote sleeps, so the radio listens half the time (30 ms in every 60 ms); its cost on the pad's battery is to be measured.
- **Security.** Pairing is "Just Works" (a remote has no display or keypad), so someone at the table could pair their own remote while the Remote screen searches, as they could tap the screen. The link is encrypted and bonded, and only the paired remote is accepted afterwards.
- **No live link to phones** comes with this: Bluetooth here only listens to a remote.
- **Remotes that need more.** A remote that sends nothing until the host reads its report map, or that uses a random private address it changes, would not work as is; none of these is known yet.
