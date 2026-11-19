#include "lab01_alloc.hpp"

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_memory_utils.h"
#include "lvgl.h"
#include "sdkconfig.h"

#if CONFIG_LAB01_ALLOC_POOL_PSRAM
#include "multi_heap.h"
#endif

namespace
{
const char *kTag = "lab01_alloc";
lab01_alloc::Counts s_counts;

#if CONFIG_LAB01_ALLOC_POOL_PSRAM || CONFIG_LAB01_ALLOC_PSRAM_FIRST
void note_used(size_t before, size_t after)
{
    s_counts.used = s_counts.used - before + after;
    if (s_counts.used > s_counts.peak)
        s_counts.peak = s_counts.used;
}
#endif

#if CONFIG_LAB01_ALLOC_POOL_PSRAM
constexpr size_t kPoolBytes = static_cast<size_t>(CONFIG_LAB01_POOL_KB) * 1024;
multi_heap_handle_t s_pool = nullptr;
void *s_pool_memory = nullptr;

size_t block_size(void *block)
{
    return block ? multi_heap_get_allocated_size(s_pool, block) : 0;
}
#endif

#if CONFIG_LAB01_ALLOC_PSRAM_FIRST
constexpr uint32_t kPsram = MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT;
constexpr uint32_t kAny = MALLOC_CAP_8BIT;

size_t block_size(void *block)
{
    return block ? heap_caps_get_allocated_size(block) : 0;
}

bool in_internal(const void *block)
{
    return block && !esp_ptr_external_ram(block);
}

void note_place(void *block, size_t bytes, int sign)
{
    if (!in_internal(block))
        return;
    if (sign > 0) {
        ++s_counts.internal;
        s_counts.internalBytes += bytes;
    } else {
        s_counts.internalBytes -= bytes;
    }
}
#endif

} // namespace

namespace lab01_alloc
{

const char *variant()
{
#if CONFIG_LAB01_ALLOC_POOL_PSRAM
    return "pool-psram";
#elif CONFIG_LAB01_ALLOC_PSRAM_FIRST
    return "psram-first";
#elif CONFIG_LAB01_ALLOC_CLIB
    return "clib";
#else
    return "builtin-int";
#endif
}

Counts counts()
{
    return s_counts;
}

void log(const char *when)
{
    ESP_LOGI(kTag, "LAB01_ALLOC when=%s variant=%s used=%u peak=%u internal_blocks=%lu internal_bytes=%u failed=%lu",
             when, variant(), static_cast<unsigned>(s_counts.used), static_cast<unsigned>(s_counts.peak),
             static_cast<unsigned long>(s_counts.internal), static_cast<unsigned>(s_counts.internalBytes),
             static_cast<unsigned long>(s_counts.failed));
#if CONFIG_LAB01_ALLOC_POOL_PSRAM || CONFIG_LAB01_ALLOC_PSRAM_FIRST
    ESP_LOGI(kTag, "LAB_METRIC name=lvgl_peak_%s value=%u unit=bytes", when, static_cast<unsigned>(s_counts.peak));
    ESP_LOGI(kTag, "LAB_METRIC name=lvgl_failed_%s value=%lu unit=allocations", when,
             static_cast<unsigned long>(s_counts.failed));
#endif
#if CONFIG_LAB01_ALLOC_PSRAM_FIRST
    ESP_LOGI(kTag, "LAB_METRIC name=lvgl_internal_fallback_%s value=%lu unit=blocks", when,
             static_cast<unsigned long>(s_counts.internal));
#endif
}

} // namespace lab01_alloc

/* LVGL's allocator hooks for LV_STDLIB_CUSTOM (see lvgl src/stdlib/lv_mem.c). LVGL calls
 * them with its own lock or the display lock held, as it does its built-in pool. */
#if CONFIG_LV_USE_CUSTOM_MALLOC

extern "C" {

void lv_mem_init(void)
{
#if CONFIG_LAB01_ALLOC_POOL_PSRAM
    if (s_pool)
        return;
    s_pool_memory = heap_caps_malloc(kPoolBytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    s_pool = s_pool_memory ? multi_heap_register(s_pool_memory, kPoolBytes) : nullptr;
    if (!s_pool)
        ESP_LOGE(kTag, "LAB_FAILED lab=lab01 stage=pool bytes=%u", static_cast<unsigned>(kPoolBytes));
#endif
}

void lv_mem_deinit(void) {}

lv_mem_pool_t lv_mem_add_pool(void *mem, size_t bytes)
{
    LV_UNUSED(mem);
    LV_UNUSED(bytes);
    return nullptr;
}

void lv_mem_remove_pool(lv_mem_pool_t pool)
{
    LV_UNUSED(pool);
}

void *lv_malloc_core(size_t size)
{
#if CONFIG_LAB01_ALLOC_POOL_PSRAM
    void *block = s_pool ? multi_heap_malloc(s_pool, size) : nullptr;
#else
    void *block = heap_caps_malloc(size, kPsram);
    if (!block) {
        block = heap_caps_malloc(size, kAny);
        note_place(block, block_size(block), 1);
    }
#endif
    if (!block) {
        ++s_counts.failed;
        return nullptr;
    }
    note_used(0, block_size(block));
    return block;
}

void *lv_realloc_core(void *p, size_t new_size)
{
    if (!p)
        return lv_malloc_core(new_size);
    const size_t before = block_size(p);
#if CONFIG_LAB01_ALLOC_POOL_PSRAM
    void *moved = multi_heap_realloc(s_pool, p, new_size);
#else
    const bool wasInternal = in_internal(p);
    void *moved = heap_caps_realloc(p, new_size, kPsram);
    if (!moved)
        moved = heap_caps_realloc(p, new_size, kAny);
    if (moved) {
        if (wasInternal)
            note_place(p, before, -1);
        note_place(moved, block_size(moved), 1);
    }
#endif
    if (!moved) {
        ++s_counts.failed;
        return nullptr;
    }
    note_used(before, block_size(moved));
    return moved;
}

void lv_free_core(void *p)
{
    if (!p)
        return;
    const size_t before = block_size(p);
#if CONFIG_LAB01_ALLOC_POOL_PSRAM
    multi_heap_free(s_pool, p);
#else
    note_place(p, before, -1);
    heap_caps_free(p);
#endif
    note_used(before, 0);
}

void lv_mem_monitor_core(lv_mem_monitor_t *mon_p)
{
    if (!mon_p)
        return;
#if CONFIG_LAB01_ALLOC_POOL_PSRAM
    if (!s_pool)
        return;
    multi_heap_info_t info{};
    multi_heap_get_info(s_pool, &info);
    mon_p->total_size = kPoolBytes;
    mon_p->free_size = info.total_free_bytes;
    mon_p->free_biggest_size = info.largest_free_block;
    mon_p->free_cnt = info.free_blocks;
    mon_p->used_cnt = info.allocated_blocks;
    mon_p->max_used = kPoolBytes - info.minimum_free_bytes;
#else
    /* No limit: total is what LVGL holds plus the PSRAM it could still take. */
    const size_t psramFree = heap_caps_get_free_size(kPsram);
    mon_p->total_size = s_counts.used + psramFree;
    mon_p->free_size = psramFree;
    mon_p->free_biggest_size = heap_caps_get_largest_free_block(kPsram);
    mon_p->max_used = s_counts.peak;
#endif
    if (mon_p->total_size) {
        mon_p->used_pct = static_cast<uint8_t>(100 - (100U * mon_p->free_size) / mon_p->total_size);
        mon_p->frag_pct = mon_p->free_size
                              ? static_cast<uint8_t>(100 - (100U * mon_p->free_biggest_size) / mon_p->free_size)
                              : 0;
    }
}

lv_result_t lv_mem_test_core(void)
{
#if CONFIG_LAB01_ALLOC_POOL_PSRAM
    return s_pool && multi_heap_check(s_pool, false) ? LV_RESULT_OK : LV_RESULT_INVALID;
#else
    return heap_caps_check_integrity(MALLOC_CAP_8BIT, false) ? LV_RESULT_OK : LV_RESULT_INVALID;
#endif
}

} /* extern "C" */

#endif /* CONFIG_LV_USE_CUSTOM_MALLOC */
