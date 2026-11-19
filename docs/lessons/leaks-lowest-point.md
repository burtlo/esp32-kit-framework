# Leaks: judge the lowest point

**Rule:** repeat the same journey for several cycles and judge each cycle's **lowest** free memory. A field leaks when every judged cycle's low is under the one before and the lows fall faster than a limit (512 bytes a cycle). Skip the first two cycles: they warm caches and pools.

## What happened

The first leak rule took the slope of free memory at the end of each cycle. On a five-cycle run, end-of-cycle PSRAM stepped by about 4 KB and the per-cycle lows swung by about 50 KB, with no trend at all: buffers taken and released a few seconds apart make end values step up and down. The rule changed to the lowest point, with a Theil-Sen slope so one sample that lands mid-allocation cannot fake a trend.

A 30-cycle run later found no leak, with internal RAM dipping in cycle 1 and then holding steady.

## How to apply

- Pass the cycle number as `detail` in `kit_mem::sample(tag, phase, cycle, withLvgl)`; `kit report mem <serial.log>` judges it.
- With only three judged cycles the rule is weak. Prefer 10 or more.
- Small PSRAM swings are normal; the boards have megabytes of it. Internal RAM is what runs out.
