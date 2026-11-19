# Hardware reference

Facts about the boards the kits run on: what each platform can do, not what an app should do. First written for Family Link (the project these kits came from); rows marked Observed or Measured were seen on that project's boards.

Labels used in the platform folders: **Specification** (vendor documents), **Observed** (seen on project hardware), **Inferred** (reasoned, not tested), **Measured** (a number from a run).

Both boards are supported by `kits/board`. Tab5 rows are vendor Specification unless they say Observed or Measured.

| Platform | Folder | SoC | Status |
|---|---|---|---|
| ESP32-S3-BOX-3 | [box3/](box3/README.md) | ESP32-S3 N16R16 | Supported (`kit_board`) |
| M5Stack Tab5 | [tab5/](tab5/README.md) | ESP32-P4 + ESP32-C6 | Supported (`kit_board`) |

Capability matrix: [comparison.md](comparison.md).

Each platform folder uses the same topic names (`platform`, `operating`, `display`, `audio`, `networking`, `storage`, `camera`, `power`, `expansion`, `resources`). Topic indexes: [box3/](box3/README.md), [tab5/](tab5/README.md). Vendor links, BSP, and datasheets: [box3/resources.md](box3/resources.md), [tab5/resources.md](tab5/resources.md).
