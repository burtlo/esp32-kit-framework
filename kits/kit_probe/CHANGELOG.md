# kit_probe changelog

## 1.0.1

- Screenshot frame lines go to the USB serial driver with a blocking write instead of stdout. The VFS layer drops bytes once its TX buffer has been full for 50 ms, which damaged frames whenever the host read slowly. A line that cannot go out for 3 s ends the frame with `KIT_SHOT FAIL stalled`. From family-link `06d6949f`, `4dc902a3`, `8fab22aa`.

## 1.0.0

- Imported from family-link `67b3a9ba` (fl_lab_kit 1.1.0 (shot, mem, frame)) and renamed to the `kit_` prefix. No behaviour change.
