# USB serial drops bytes through stdout

**Rule:** anything that must arrive whole (screenshot frames, data the host decodes) goes to `usb_serial_jtag_write_bytes` with a timeout, one line at a time, never through `printf` or `fwrite(stdout)`.

## What happened

Family Link's screen tours sent screenshot frames through `stdout`. ESP-IDF's USB serial VFS layer drops bytes once the driver's TX buffer has stayed full for 50 ms (`usbjtag_tx_char_via_driver`). Whenever the host read slowly, bytes went missing from the middle of lines and whole chunks vanished: 10 of 147 tours had damaged frames (November 2026, BOX-3 and Tab5, mostly on busy screens).

Writing each line with `usb_serial_jtag_write_bytes(text, length, timeout)` fixed it. The driver puts a line in its ring all or nothing, so a line is never cut. If nothing goes out for 3 s, the frame ends with `KIT_SHOT FAIL stalled`, so the host never waits forever.

## How to apply

- Keep each line shorter than the driver's TX buffer (`kit_shot` uses 4096 bytes).
- While the blocking write waits it holds the driver's lock, so another task's raw `printf` can be lost during a frame. `kit_shot` holds `ESP_LOG` output and prints it after the frame.
