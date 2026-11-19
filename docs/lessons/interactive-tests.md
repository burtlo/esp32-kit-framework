# Tests people run by hand

**Rule:** when a lab needs a person to act (stay quiet, talk, listen, tap), show the current step on the board's screen in large text, with a countdown if timing matters. Run two-board audio tests in separate rooms.

## What happened

- An audio test signalled its stages with tones only. The operator, away from the serial log, talked during a stage that needed silence and spoiled the run.
- Two boards on speakers in one room fed back on each other during a call test.

## How to apply

- A full-screen cue per stage (QUIET, TALK, LISTEN), driven by the lab's stage sequence. Keep it cheap, since audio labs measure CPU and memory, and log each cue change on serial.
- For two-room tests, flash first, then run over Wi-Fi; have each board send its results (marks, memory) to a lab server rather than relying on USB serial.
