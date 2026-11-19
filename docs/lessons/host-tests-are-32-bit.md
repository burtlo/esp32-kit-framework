# Host tests are 32-bit

**Rule:** build LVGL host tests 32-bit, like the ESP32. Judge pool headroom from 32-bit host numbers or the board's `KIT_MEM` lines, never from a 64-bit build.

## What happened

LVGL objects are full of pointers, so on a 64-bit host they are about 1.5 times larger. One screen showed 5.9 KB of its 32 KB pool free on 64-bit, 15.7 KB on 32-bit, and 12.6 KB measured on a BOX-3. The 64-bit numbers had forced design compromises the boards never needed.

## How to apply

- `kitfw/host_build.py` builds 32-bit by default: MSYS2's mingw32 compiler on Windows (`pacman -S mingw-w64-i686-gcc mingw-w64-i686-cmake mingw-w64-i686-ninja`), `gcc-multilib` and `g++-multilib` on Linux. macOS has no 32-bit compiler and falls back to 64.
- `KIT_HOST_TEST_BITS=64` builds 64-bit on purpose.
- The PC renderer (`kit lab sim <lab>`) is also 32-bit, but it still cannot show board memory, the panel or touch.
