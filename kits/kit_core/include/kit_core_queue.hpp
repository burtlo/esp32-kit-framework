#pragma once

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "esp_log.h"

/*
 * FreeRTOS queue helpers (core_kit v1). Kit firmware only; the rest of kit_core is plain C++.
 */
namespace kit_core
{

/*
 * Takes every waiting job off queue, drops the ones keep() refuses, and puts the rest back in
 * their order. Depth is the queue's length, so nothing kept is lost. Returns how many were
 * dropped. Call it from the producer's side only, while no other task sends to the queue.
 */
template <typename Job, int Depth, typename Keep>
int filterQueue(QueueHandle_t queue, Keep keep)
{
    if (!queue)
        return 0;
    Job pending;
    Job kept[Depth];
    int count = 0;
    int dropped = 0;
    while (xQueueReceive(queue, &pending, 0) == pdTRUE) {
        if (!keep(pending)) {
            ++dropped;
            continue;
        }
        if (count < Depth)
            kept[count++] = pending;
    }
    for (int i = 0; i < count; ++i) {
        // Only a second producer can fill the queue here; count the job as dropped and say so.
        if (xQueueSend(queue, &kept[i], 0) != pdTRUE) {
            ESP_LOGW("kit_core", "filterQueue lost_kept_job index=%d depth=%d", i, Depth);
            ++dropped;
        }
    }
    return dropped;
}

} // namespace kit_core
