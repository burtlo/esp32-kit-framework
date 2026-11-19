#pragma once

#include "kit_ui_widgets.hpp"

/*
 * Animation presets (ui_kit v1.1). Each runs on LVGL's animation timer and allocates one
 * lv_anim_t while it runs; none uses a transform layer.
 */
namespace kit_ui
{

// Stops a pulse started by pulseOpa and leaves the widget at its current opacity.
inline void stopPulse(lv_obj_t *object)
{
    if (object)
        lv_anim_delete(object, animOpa);
}

// Breathes a widget's opacity between low and full and back, halfMs each way, until stopped
// or the widget is deleted. Calling it again restarts the pulse instead of stacking a second.
inline void pulseOpa(lv_obj_t *object, lv_opa_t low, uint32_t halfMs)
{
    if (!object)
        return;
    stopPulse(object);
    lv_anim_t anim;
    lv_anim_init(&anim);
    lv_anim_set_var(&anim, object);
    lv_anim_set_exec_cb(&anim, animOpa);
    lv_anim_set_values(&anim, low, LV_OPA_COVER);
    lv_anim_set_duration(&anim, halfMs);
    lv_anim_set_playback_duration(&anim, halfMs);
    lv_anim_set_repeat_count(&anim, LV_ANIM_REPEAT_INFINITE);
    lv_anim_start(&anim);
}

} // namespace kit_ui
