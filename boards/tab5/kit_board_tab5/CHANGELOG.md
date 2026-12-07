# kit_board_tab5 changelog

## 1.0.1

- `backlight_on()` restores the last `brightness_set()` value (100 until one is set) instead of the BSP's 100 %. From family-link `86c49e67`.
- `sd_mount()` frees the SD card's LDO channel after a failed mount, so a card inserted later still mounts. From family-link `193adf19`.

## 1.0.0

- Imported from family-link `67b3a9ba` (fl_lab_kit 1.1.0, board/) as its own board component. No behaviour change.
