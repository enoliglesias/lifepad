---
title: "ADR 0007: Firmware updates from the companion page, with rollback"
status: accepted
---

# ADR 0007: Firmware updates from the companion page, with rollback

## Context

A new version reaches the board only over USB: esptool or the project page's install button, from a computer. The board already serves a page to phones over its own network ([ADR 0006](0006-wifi-access-point-companion-page.md)), and its flash (16 MB) has room for a second copy of the app. An update that goes wrong must not leave a pad that does not start, since its owner may have no computer at hand.

## Decision

- **Two app slots.** The partition table has `ota_0` and `ota_1` (4 MB each) and `otadata`, which says which one boots. An update writes the slot that is not running and switches to it; `lp_state` stays where it is, so the saves survive the new layout.
- **Rollback.** The bootloader is built with `BOOTLOADER_APP_ROLLBACK_ENABLE`: a new app boots "pending", and the firmware marks it good only after its UI has run for 10 s. A crash, a watchdog or a power cut before that boots the previous app again. Wi-Fi is off at boot, so the 10 s do not cover the update path itself: an app that fails only once Wi-Fi starts is kept.
- **From the System tab.** The phone picks the `.bin` file the release publishes (the same one esptool takes; the page cuts the app out of it) or a bare app image, checks that it is a Lifepad app for this chip and shows its version before sending it. The board checks the same on the first bytes it receives and verifies the whole image before it switches, so a wrong or damaged file never boots.
- **The board shows it.** The Wi-Fi screen shows the progress and cannot be left while an update runs; the board restarts by itself when it is done, after the saves in flight are written.
- **No signature.** Anyone on the pad's network can install an app. Joining needs the password shown on the pad's screen, so that means someone at the table (or, with Same password every time, a device that joined before, and only while the screen is open); signed images (Secure Boot) would need keys and a bootloader that cannot be changed again, which a hobby device does not justify.
- **The version is `UI_VERSION`.** The firmware build sets the app's version (`PROJECT_VER`) from `UI_VERSION`, so the page compares the same number About shows. 0.3.0 is the first version with two slots; the page and the board refuse an older one over Wi-Fi, since it would never confirm itself and could not take the next update.

## Consequences

- **One last USB flash.** A board with the old single-slot layout needs one USB flash (esptool or the install button) to get the new partition table; from then on updates can come from a phone. A later change to the partition table or the bootloader needs USB again: an update over Wi-Fi replaces only the app.
- **USB flashing writes `otadata`.** `idf.py flash`, the merged image and the install button write `otadata` back to its initial state, so the app flashed over USB boots even when the board was running the other slot.
- **Flash.** The two slots take 8 MB; 7 MB stay unpartitioned before `lp_state`.
- **Time.** About 20 to 30 s for a 2 MB app: the flash is erased and written as the data arrives.
- **Memory.** A task with a 6 KB stack in internal RAM, only while an update runs (flash writes may stop the caches, and a task whose stack is in PSRAM must not run then).
- **A rollback is visible.** The System tab and the log say when the board went back to the previous app and which version failed.
