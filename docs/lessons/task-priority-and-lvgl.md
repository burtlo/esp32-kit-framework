# Task priority and LVGL

**Rule:** no worker that does long CPU work (TLS handshakes, encoding, decoding) runs above the LVGL task's priority. Put network workers at or below it.

## What happened

Uploads froze the screen for about 1.35 s in roughly one send in six. The upload worker did each TLS handshake at priority 5, above LVGL at 4, so LVGL could not draw until the handshake finished. Moving the worker to priority 4 took the freezes from 17 of 150 sends to 0 of 120 on the same board.

## How to apply

- Write down each task's priority and core next to the LVGL task's, and check new tasks against it.
- A frame-timing run (`KIT_FRAME`, `kit report frames`) shows a freeze as one very slow frame in a window where nothing else was drawn.
