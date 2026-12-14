/*
 * LVGL heap for this board.
 *
 * The ESP32-S3 here has 512 KB of internal SRAM, and by the time Brookesia,
 * LVGL, the AMOLED driver and Wi-Fi are up there are only a few tens of KB left
 * for LVGL's objects, style arrays and per-glyph draw buffers. When one of those
 * allocations fails LVGL silently skips drawing (missing glyphs look like
 * garbage) or the app dies while building a screen.
 *
 * So LVGL's allocator is redirected here: objects live in PSRAM (8 MB, ~3.7 MB
 * free), and only a failed PSRAM allocation falls back to internal RAM.
 *
 * Enabled by CONFIG_LV_USE_CUSTOM_MALLOC=y.
 */
#include "lvgl.h"

#include "esp_heap_caps.h"
#include "esp_log.h"

#define TITLE "LvMem"

#define PSRAM_CAPS (MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)
#define INNER_CAPS (MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)

/* The clib backend provides these too; with LV_USE_CUSTOM_MALLOC they are ours. */
void lv_mem_init(void)
{
}

void lv_mem_deinit(void)
{
}

lv_mem_pool_t lv_mem_add_pool(void *mem, size_t bytes)
{
    (void)mem;
    (void)bytes;
    return NULL; /* pools are meaningless for a system allocator */
}

void lv_mem_remove_pool(lv_mem_pool_t pool)
{
    (void)pool;
}


void *lv_malloc_core(size_t size)
{
    if (size == 0) {
        return NULL;
    }
    void *p = heap_caps_malloc(size, PSRAM_CAPS);
    if (p == NULL) {
        p = heap_caps_malloc(size, INNER_CAPS);
        if (p != NULL) {
            ESP_LOGW(TITLE, "psram exhausted, %u bytes from internal RAM", (unsigned)size);
        } else {
            ESP_LOGE(TITLE, "out of memory: %u bytes (psram free %u, inner free %u)", (unsigned)size,
                     (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
                     (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
        }
    }
    return p;
}

void *lv_realloc_core(void *p, size_t new_size)
{
    if (p == NULL) {
        return lv_malloc_core(new_size);
    }
    if (new_size == 0) {
        heap_caps_free(p);
        return NULL;
    }
    void *np = heap_caps_realloc(p, new_size, PSRAM_CAPS);
    if (np == NULL) {
        np = heap_caps_realloc(p, new_size, INNER_CAPS);
    }
    return np;
}

void lv_free_core(void *p)
{
    heap_caps_free(p);
}

void lv_mem_monitor_core(lv_mem_monitor_t *mon_p)
{
    if (mon_p == NULL) {
        return;
    }
    const size_t total = heap_caps_get_total_size(MALLOC_CAP_SPIRAM);
    const size_t free_size = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
    const size_t biggest = heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM);

    mon_p->total_size = (uint32_t)total;
    mon_p->free_cnt = 0;
    mon_p->free_size = (uint32_t)free_size;
    mon_p->free_biggest_size = (uint32_t)biggest;
    mon_p->used_cnt = 0;
    mon_p->max_used = 0;
    mon_p->used_pct = total ? (uint8_t)(((total - free_size) * 100) / total) : 0;
    mon_p->frag_pct = free_size ? (uint8_t)(((free_size - biggest) * 100) / free_size) : 0;
}

lv_result_t lv_mem_test_core(void)
{
    return LV_RESULT_OK;
}
