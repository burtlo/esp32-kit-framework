#pragma once

#include <cstddef>
#include <cstdint>

/*
 * Where LVGL's memory lives in this build (Kconfig LAB01_ALLOC, set by the variant).
 *
 *   builtin-int  LVGL's own pool, a static array in internal RAM (the app today)
 *   pool-psram   a bounded pool in PSRAM, on the IDF's multi_heap (TLSF, as LVGL's pool)
 *   psram-first  heap_caps PSRAM first, internal RAM when PSRAM is full (ClawPal)
 *   clib         C library malloc (as the Tab5)
 *
 * The two custom variants define LVGL's allocator hooks in lab01_alloc.cpp
 * (LV_STDLIB_CUSTOM) and keep counters, so lv_mem_monitor reports for them too.
 */
namespace lab01_alloc
{

const char *variant();

struct Counts {
    size_t used = 0;          /* bytes LVGL holds now */
    size_t peak = 0;          /* most bytes LVGL held at once */
    uint32_t internal = 0;    /* psram-first: blocks that fell back to internal RAM */
    size_t internalBytes = 0; /* psram-first: bytes now in internal RAM */
    uint32_t failed = 0;      /* allocations that returned nothing */
};

/* Zero for builtin-int and clib, which keep no counters of their own. */
Counts counts();

/* Logs LAB01_ALLOC and LAB_METRIC lines for the variant: what it is, and its counters now. */
void log(const char *when);

} /* namespace lab01_alloc */
