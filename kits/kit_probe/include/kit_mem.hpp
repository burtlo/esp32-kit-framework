#pragma once

#include <cstdint>

namespace kit_mem
{

/*
 * Logs one KIT_MEM line under the given log tag:
 *   KIT_MEM phase=<phase> detail=<n> t=<ms> [lv_* pool fields] dma_* int_* psram_* task=<name> stack_hw=<bytes>
 * With withLvgl the LVGL pool is included, and the call must run on the LVGL
 * task. Without it the call is safe from any task. Host scripts parse these
 * lines (kitfw/mem_report.py).
 */
void sample(const char *tag, const char *phase, int32_t detail, bool withLvgl);

} /* namespace kit_mem */
