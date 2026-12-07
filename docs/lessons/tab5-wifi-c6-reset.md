# Tab5 Wi-Fi: the C6 reset is active-high

**Rule:** Tab5 Wi-Fi needs `CONFIG_ESP_HOSTED_SDIO_RESET_ACTIVE_HIGH=y`. `boards/tab5/sdkconfig.network.defaults` sets it with the rest of the esp_hosted block; every Tab5 project that uses the network reads that file (cmake/kit_project.cmake), so do not override it.

## What happened

The Tab5's Wi-Fi radio is a separate ESP32-C6 reached over SDIO (esp_hosted 2.13.1 plus esp_wifi_remote). esp_hosted defaults the C6's reset line to active-low. On a Tab5 that leaves the C6 held in reset after the reset pulse, and SDIO bring-up times out (`sdmmc send_op_cond` error 0x107). Active-high pulses the line low and leaves it high, and the C6 then enumerates (Family Link, tab-a, November 2026).

Two more settings sit with it:

- `CONFIG_ESP_HOSTED_MEMPOOL_PREFER_SPIRAM=y`, because the SDIO buffers are DMA memory, and on the P4 the internal DMA pool is too small once internal RAM is reserved.
- `CONFIG_ESP_HOSTED_CLI_ENABLED=n`, because esp_hosted's console reads the same serial line as the host's commands. It once took a command meant for the app, and the board reset.

## How to apply

- A Tab5 project that uses the network lists a network kit (today `kit_lab_net`) in `main/idf_component.yml`, or sets `KIT_NETWORK`, and so reads the network defaults.
- If Tab5 Wi-Fi times out at boot, check the reset polarity first.
