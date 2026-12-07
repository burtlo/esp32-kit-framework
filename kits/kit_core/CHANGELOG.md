# kit_core changelog

## 1.1.0

- `LinkRetry` and `classify_open`: when a long-lived link opens again (doubling 2 s to 60 s with up to a quarter more at random, start over after 30 s up, 15 minutes for a missing route or a refused credential, at once when another request shows the network is back). From family-link `d9e6d0cb` (the live call link's retry). Header only; no RAM until used, 24 bytes per `LinkRetry`.

## 1.0.0

- Imported from family-link `67b3a9ba` (fl_core 1.0.1) and renamed to the `kit_` prefix. No behaviour change.
