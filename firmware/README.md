# Firmware

ESP-IDF project for the Waveshare ESP32-S3-Touch-LCD-4. Empty until the board arrives.

Plan: start from the vendor demo for the board (RGB panel, touch, backlight), then replace its UI with a call to `lp_ui_create()` from `core/`, so the simulator and the firmware share the same screens.
