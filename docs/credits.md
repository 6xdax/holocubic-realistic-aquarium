# Credits and third-party components

This project derives its aquarium simulation, fallback renderer, and screen mirror from [6xdax/holocubic-cyber-aquarium](https://github.com/6xdax/holocubic-cyber-aquarium) and [6xdax/HoloCubic_AIO](https://github.com/6xdax/HoloCubic_AIO). The latter extends the [HoloCubic AIO firmware by ClimbSnail](https://github.com/ClimbSnail/HoloCubic_AIO) for the [HoloCubic hardware designed by peng-zhihui](https://github.com/peng-zhihui/HoloCubic). The repository keeps the original [GPL-3.0 license](../LICENSE).

The reef backdrop and realistic sprites are original assets made for this project. [Source PNGs and ImageGen prompts](../assets/source/README.md).

- [LVGL](https://github.com/lvgl/lvgl) provides the display renderer. MIT.
- [TFT_eSPI](https://github.com/Bodmer/TFT_eSPI) provides the ST7789 driver. BSD-2-Clause for original code, with additional MIT and BSD notices in the library's license file.
- [FastLED](https://github.com/FastLED/FastLED) drives the status LEDs. MIT.
- [Arduino-ESP32](https://github.com/espressif/arduino-esp32) supplies the Arduino, Wi‑Fi and ESP32 framework libraries. LGPL-2.1 for the Arduino core.
- The [picker font subset](../src/aquarium/aquarium_picker_font.c) uses Noto Sans SC glyphs, copyright Adobe, with the full SIL Open Font License 1.1 notice embedded in the file.
- [pySerial](https://github.com/pyserial/pyserial) provides the desktop USB viewer's serial connection. BSD-3-Clause.
