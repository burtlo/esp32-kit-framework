# USB camera on the BOX-3 dock (not built)

Labels as in the [platform reference](platform.md). No camera code has been written. This records what the hardware allows if child-to-parent photos are ever wanted.

## The port

| Fact | Label | Value |
|---|---|---|
| Port | Specification | DOCK USB-A host. Dock USB-C is 5 V in only |
| Speed | Specification | USB 1.1 full-speed, 12 Mbps theoretical. The S3's USB-OTG is not high-speed |
| Camera class | Specification | UVC that can emit **MJPEG**. YUY2-only or H.264-only cameras do not work with Espressif's `usb_stream` host |
| Isochronous limit | Specification | Stream under about 4 Mbps, which is about 480 × 320 at 15 fps |
| Bulk limit | Specification | Stream under about 8.8 Mbps, which is about 800 × 480 at 15 fps |
| "720p" cameras | Inferred | The sensor may be 720p, but a sustained 720p30 pipe cannot fit full-speed USB. Many consumer webcams are USB 2.0 high-speed only and never enumerate; test the exact model |
| Pins | Specification | USB D+ / D− are GPIO20 / GPIO19, shared with Pmod1 IO2 / IO6 |
| Flashing | Observed | Unplug the camera while flashing through the main unit's USB-C |
| Reference code | | Espressif `esp-box` example `usb_camera_lcd_display` (`espressif/usb_stream`) |

## Ways to add it, in build order

| Order | Approach | Shape | Notes |
|---|---|---|---|
| 1 | One still | Hold or tap to grab one MJPEG frame and POST it | No decoder or viewfinder on the box. A 640 × 480 indoor JPEG is 30 to 80 KB. The box needs no JPEG decoder because the server and phone display the JPEG |
| 2 | Viewfinder, then still | Decode MJPEG to 320 × 240 RGB565 for the glass, send the JPEG | Needs a JPEG decoder in the binary. Turn the viewfinder off during a call |
| 3 | Short clip | Hold to append MJPEG frames in PSRAM, POST a blob | 10 s at 320 × 240 and 10 fps is about 1.2 MB. The server transcodes for browsers |
| 4 | Live hold-to-show | JPEG frames over a WebSocket while a control is held | 320 × 240 at 5 to 8 fps is 0.5 to 1 Mbps; 640 × 480 at 10 fps is about 2.3 Mbps, which many home uplinks cannot hold |

## Privacy (suggested)

A camera on a desk device is easy to distrust. The source project's rules:

- Capture only while a control is held. No always-on viewfinder to the network, and no "baby monitor" mode.
- A locked idle screen may show a count, never a live picture.

## Do not attempt on this board

H.264 encoding (no hardware encoder), WebRTC or QUIC media, USB 2.0 high-speed 720p30 (that class needs a different SoC), a DVP/SPI camera on the Pmod (it steals the push-to-talk and audio pins), a USB webcam as a headset, a USB stick and a camera at the same time (a hub splits 12 Mbps), and a second ESP32-CAM sidecar.
