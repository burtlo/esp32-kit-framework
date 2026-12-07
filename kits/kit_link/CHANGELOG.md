# kit_link changelog

## 1.0.0

- From family-link `a674abc6` (fl_lab_link: `480e779d`, `012f4516`, `c084a77d`, `a674abc6`), made app-neutral: the caller passes the relay and room (or a ws URL) and the token; no lab settings. The board's end of a room is `/link/<room>/board`. Status lines are `KIT_LINK` / `KIT_LINK_FAILED`.
- Cost: 20 KB of PSRAM for the queue (8 x 2.5 KB), 2.5 KB for the frame assembler and 2.5 KB for the drain copy, never internal RAM; one LVGL timer; the client task's stack (4 KB for ws://, 6 KB for wss://), plus a 3 KB restart task in PSRAM made the first time the server closes the link.
