#pragma once

#include "lvgl.h"
#include <cstring>

/*
 * Widget helpers shared by the app and the labs (ui_kit v1).
 *
 * Setters change a widget only when the value differs, so a controller can call them on every
 * render() without marking the widget dirty or redrawing it. Every helper accepts nullptr and
 * does nothing with it, so a half-built view is never a crash.
 *
 * Memory: nothing here adds an event callback, a style entry beyond the one it sets, or a
 * transform layer. Makers create exactly one LVGL object.
 *
 * LVGL only: no app headers. Colours and fonts come in as arguments.
 */

namespace kit_ui
{

// --- setters that skip unchanged values; each returns true when it changed the widget ---

inline bool setText(lv_obj_t *label, const char *text)
{
    if (!label || !text || std::strcmp(lv_label_get_text(label), text) == 0)
        return false;
    lv_label_set_text(label, text);
    return true;
}

// The same for text that outlives the label (string constants, the copy file): LVGL keeps the
// pointer and copies nothing.
inline bool setStaticText(lv_obj_t *label, const char *text)
{
    if (!label || !text || std::strcmp(lv_label_get_text(label), text) == 0)
        return false;
    lv_label_set_text_static(label, text);
    return true;
}

inline bool setHidden(lv_obj_t *object, bool hidden)
{
    if (!object || lv_obj_is_hidden(object) == hidden)
        return false;
    lv_obj_set_hidden(object, hidden);
    return true;
}

// Compares with the laid-out position (lv_obj_get_x/y), as LVGL reports it.
inline bool setPos(lv_obj_t *object, int32_t x, int32_t y)
{
    if (!object)
        return false;
    bool changed = false;
    if (lv_obj_get_x(object) != x) {
        lv_obj_set_x(object, x);
        changed = true;
    }
    if (lv_obj_get_y(object) != y) {
        lv_obj_set_y(object, y);
        changed = true;
    }
    return changed;
}

inline bool setFont(lv_obj_t *object, const lv_font_t *font)
{
    if (!object || !font || lv_obj_get_style_text_font(object, LV_PART_MAIN) == font)
        return false;
    lv_obj_set_style_text_font(object, font, 0);
    return true;
}

inline bool setTextColor(lv_obj_t *object, lv_color_t color)
{
    if (!object || lv_color_eq(lv_obj_get_style_text_color(object, LV_PART_MAIN), color))
        return false;
    lv_obj_set_style_text_color(object, color, 0);
    return true;
}

inline bool setState(lv_obj_t *object, lv_state_t state, bool on)
{
    if (!object || lv_obj_has_state(object, state) == on)
        return false;
    lv_obj_set_state(object, state, on);
    return true;
}

inline bool setDisabled(lv_obj_t *object, bool disabled)
{
    return setState(object, LV_STATE_DISABLED, disabled);
}

inline bool setChecked(lv_obj_t *object, bool checked)
{
    return setState(object, LV_STATE_CHECKED, checked);
}

inline bool setSliderValue(lv_obj_t *slider, int32_t value)
{
    if (!slider || lv_slider_get_value(slider) == value)
        return false;
    lv_slider_set_value(slider, value, LV_ANIM_OFF);
    return true;
}

// --- makers ---

// A bare object: no theme styles, no scrolling. Pass clickable = false for pure decoration so
// presses reach the parent.
inline lv_obj_t *makePlain(lv_obj_t *parent, bool clickable = true)
{
    lv_obj_t *object = lv_obj_create(parent);
    if (!object)
        return nullptr;
    lv_obj_remove_style_all(object);
    lv_obj_set_scrollable(object, false);
    if (!clickable)
        lv_obj_set_clickable(object, false);
    return object;
}

// A label in one font and colour that never takes presses.
inline lv_obj_t *makeLabel(lv_obj_t *parent, const lv_font_t *font, lv_color_t color)
{
    lv_obj_t *label = lv_label_create(parent);
    if (!label)
        return nullptr;
    if (font)
        lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, color, 0);
    lv_obj_set_clickable(label, false);
    return label;
}

// --- animation exec callbacks ---

// lv_anim_set_exec_cb target that animates a widget's whole opacity (pulses, fades).
inline void animOpa(void *object, int32_t value)
{
    lv_obj_set_style_opa(static_cast<lv_obj_t *>(object), static_cast<lv_opa_t>(value), 0);
}

} // namespace kit_ui
