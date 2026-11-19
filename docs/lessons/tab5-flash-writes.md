# Tab5: flash writes pause PSRAM

**Rule:** on the Tab5, hide the screen (backlight off, or a static colour the app owns) during long flash writes such as an over-the-air download.

## What happened

During an over-the-air download, the Tab5's screen flashed aqua for about a minute until the update restarted it. The likely cause: each flash write pauses PSRAM on the ESP32-P4, and the MIPI-DSI panel reads its frame buffer from PSRAM. The BOX-3's SPI panel is not affected.

## How to apply

- Plan any feature that writes flash for long (updates, large file saves to flash) with this in mind on the Tab5.
- Not yet fixed in Family Link at the time of writing; the backlight-off approach is the planned fix, untested.
