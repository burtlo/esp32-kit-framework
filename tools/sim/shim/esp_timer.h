#pragma once
/* Lab simulator stand-in: simulated time (see lab_sim.h). */
#include "lab_sim.h"

static inline int64_t esp_timer_get_time(void)
{
    return lab_sim_now_us();
}
