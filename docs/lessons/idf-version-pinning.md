# ESP-IDF version pinning

**Rule:** build only on the exact ESP-IDF tag (v5.4.2 here), and pin registry components by version.

## What happened

- Builds on another IDF fail in ways that look like code problems: component version ranges resolve differently, and Kconfig defaults move. `kitfw/host.py` refuses to build unless the IDF checkout sits exactly on the configured tag.
- The Tab5 board package pulls in `espressif/usb`. Registry `usb` 1.4.x expects USB DWC HAL helpers that IDF 5.4.2 does not have, so it does not compile. `components/idf_usb54` wraps IDF's own in-tree USB host instead, and every Tab5 project overrides `espressif/usb` to it.
- On Windows, ESP-IDF's `export.bat` refuses to run inside Git Bash (`MSYSTEM` set), and Git's own Python makes it pick a missing Python environment. `kitfw.host.idf_environment` clears those and points it at IDF's environment.
- ESP-IDF 5.4.2's xtensa GCC 14.2.0 can crash (an internal compiler error) compiling `esp_lcd`'s RGB panel source at the default `-Og`. `cmake/esp_lcd_rgb_workaround.cmake` compiles only that component at `-O1`; every lab and app includes it after `project()`.
- Each chip keeps its own dependency lock (`dependencies.lock.<target>`), so a Tab5 build never rewrites the BOX-3's.

## How to apply

- Set `idf.path` and `idf.version` in `config/local.yaml`; `kit idf-check` confirms them.
- Moving to a new IDF is its own change: update the tag, rebuild every lab and the template for every board type, and rerun the board tests.
