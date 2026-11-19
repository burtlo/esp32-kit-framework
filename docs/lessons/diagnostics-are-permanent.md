# Diagnostics are permanent

**Rule:** build logging and metrics as features: behind a setting, off by default, documented and tested. Never add temporary log lines meant to be removed after an investigation.

## Why

Family Link's memory lines, frame timing, network timing and screenshots each began as part of one investigation. Kept as switchable features, they answered many later questions in minutes: the LVGL memory lab, the leak runs and the send-freeze fix all reused them.

## How to apply

- The probe kit (`kits/probe`) holds the durable ones: `kit_shot` (screenshots), `kit_mem` (memory lines), `kit_frame` (frame timing). Each prints a fixed line format a host tool reads.
- An app turns each on with its own Kconfig option, off by default (the template's App > Diagnostics menu).
- A new probe gets a line format, a host parser with a test, and a row in the probe kit's README.
