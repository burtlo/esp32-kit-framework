# Networking hardware limits (BOX-3)

Labels as in the [platform reference](platform.md).

## Radio

| Topic | Label | Detail |
|---|---|---|
| Bands | Specification | 2.4 GHz 802.11 b/g/n only. A dual-band router needs the 2.4 GHz SSID written down |
| Cellular | Specification | None. A Wi-Fi outage means no send |
| Topology | Product | Endpoint to home server over HTTPS/WSS. Boxes never talk to each other directly and never learn each other's address |
| Media transport | Product | PCM or Opus over WebSocket and HTTP. WebRTC and QUIC were rejected for audio on this SoC |
| Remote houses | Inferred | Need TLS and a private-network path to the home server (Tailscale or equivalent) before a board ships |

## TLS and time

| Topic | Label | Detail |
|---|---|---|
| Plain HTTP on the LAN | Observed | Fine for desk work |
| Certificate verification | Specification | Fails until the clock is set; a boot with no time reads 1970. Production needs SNTP after the Wi-Fi join, then a CA bundle or pinned certificate |
| Skip-verify HTTPS | Observed | Worked as a LAN demo only; never for production |
| Browser microphone | Specification | A phone browser needs a secure (HTTPS) context for `getUserMedia`, so a parent page using the mic cannot be served over `http://192.168.x.x` |

## Upload throughput

Measured against a 20 s request timeout on the v1 shell.

| Message | Minimum sustained uplink | Risk |
|---|---|---|
| About 320 KB (10 s of PCM) | about 0.13 Mbps | Usually fine on a LAN |
| About 5.76 MB (180 s of PCM) | about 2.31 Mbps | Fails on a weak 2.4 GHz uplink even when heartbeats succeed |

Opus at about 16 kbps with chunked upload cuts airtime roughly tenfold.

## Debugging

| Path | Label | Detail |
|---|---|---|
| USB serial | Observed | The main unit's USB-C (`/dev/cu.usbmodem*` on a Mac, a COM port on Windows) |
| Wi-Fi not joined at boot | Observed | Can happen and is separate from upload retry |
