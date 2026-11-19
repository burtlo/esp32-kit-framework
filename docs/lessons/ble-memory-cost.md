# BLE costs internal RAM

**Rule:** if an app uses Bluetooth only for setup (for example, Wi-Fi provisioning from a phone), run the controller from flash and release its memory once setup is done.

## What happened

Adding NimBLE phone setup on the BOX-3 cut settled internal free RAM from 87,087 to 65,479 bytes: about 21 KB, the Bluetooth controller's reservation at boot. Most of it was controller code in IRAM (about 17 KB), which `esp_bt_mem_release` cannot free; the release alone gained 1.6 KB.

`CONFIG_BT_CTRL_RUN_IN_FLASH_ONLY=y`, plus releasing the controller after Wi-Fi joins, brought settled free back to 82,771 bytes. Setup then needs a restart to run again.

## How to apply

- Measure internal free before and after adding any radio feature, on a settled screen.
- Check that the setup flow still works on the flash-only build.
