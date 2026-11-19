# Check the glass

**Rule:** a change to the display link, flush path or draw buffers counts only after a person has looked at the board's screen, next to a board on the old build.

## What happened

An 80 MHz BOX-3 panel clock passed every journey run, every frame metric and every screenshot. On the glass, two boards showed glitches. 40 MHz was clean, and the change was reverted.

Screenshots (`kit_shot`) read LVGL's memory, not the panel, so no automated check can see SPI or panel errors. The PC renderer cannot either.

## How to apply

- Flash two boards, one on each build, and look at both doing the same thing.
- Write in the change's notes who looked and what they saw.
