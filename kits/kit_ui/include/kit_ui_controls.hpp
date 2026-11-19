#pragma once

#include "kit_ui_theme.hpp"
#include "kit_ui_widgets.hpp"

/*
 * Themed controls (ui_kit v1.1): one look for sliders, switches and labels across the app and
 * the labs. Each maker creates one LVGL object, sets local styles from the Theme passed in, and
 * adds no event callback: the caller adds the one it needs.
 */
namespace kit_ui
{

// A label in the theme's primary text colour that never takes presses.
inline lv_obj_t *makeLabel(lv_obj_t *parent, const lv_font_t *font, const Theme &theme)
{
    return makeLabel(parent, font, lv_color_hex(theme.textPrimary));
}

// Track in the control colour, filled part in the accent, knob in the secondary colour.
// knobPad grows the knob past the track (display pixels). Disabled greys the filled part and
// the knob with the quieter text colour, so a slider that cannot move looks inactive.
inline lv_obj_t *makeSlider(lv_obj_t *parent, const Theme &theme, int32_t min, int32_t max, int32_t knobPad = 0)
{
    lv_obj_t *slider = lv_slider_create(parent);
    if (!slider)
        return nullptr;
    lv_slider_set_range(slider, min, max);
    lv_obj_set_style_bg_color(slider, lv_color_hex(theme.control), LV_PART_MAIN);
    lv_obj_set_style_bg_color(slider, lv_color_hex(theme.accent), LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(slider, lv_color_hex(theme.secondary), LV_PART_KNOB);
    if (knobPad)
        lv_obj_set_style_pad_all(slider, knobPad, LV_PART_KNOB);
    const auto disabled = [](lv_part_t part) { return static_cast<lv_style_selector_t>(part) | LV_STATE_DISABLED; };
    lv_obj_set_style_bg_color(slider, lv_color_hex(theme.textSecondary), disabled(LV_PART_INDICATOR));
    lv_obj_set_style_bg_opa(slider, LV_OPA_40, disabled(LV_PART_INDICATOR));
    lv_obj_set_style_bg_color(slider, lv_color_hex(theme.textSecondary), disabled(LV_PART_KNOB));
    return slider;
}

// Off: the control track, dimmed like an empty slider track, with a secondary-colour knob.
// On: the track fills with the secondary colour and the knob turns onSecondary, so the state
// reads from the colours as well as the knob side (right is on). The indicator stays clear in
// every state, so LVGL's own theme colour never covers the track.
inline lv_obj_t *makeSwitch(lv_obj_t *parent, const Theme &theme)
{
    lv_obj_t *control = lv_switch_create(parent);
    if (!control)
        return nullptr;
    const auto checked = [](lv_part_t part) { return static_cast<lv_style_selector_t>(part) | LV_STATE_CHECKED; };
    lv_obj_set_style_bg_color(control, lv_color_hex(theme.control), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(control, LV_OPA_30, LV_PART_MAIN);
    lv_obj_set_style_bg_color(control, lv_color_hex(theme.secondary), checked(LV_PART_MAIN));
    lv_obj_set_style_bg_opa(control, LV_OPA_COVER, checked(LV_PART_MAIN));
    lv_obj_set_style_bg_opa(control, LV_OPA_TRANSP, LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(control, LV_OPA_TRANSP, checked(LV_PART_INDICATOR));
    lv_obj_set_style_bg_opa(control, LV_OPA_COVER, LV_PART_KNOB);
    lv_obj_set_style_bg_color(control, lv_color_hex(theme.secondary), LV_PART_KNOB);
    lv_obj_set_style_bg_color(control, lv_color_hex(theme.onSecondary), checked(LV_PART_KNOB));
    return control;
}

// A dial: the track in the control colour, the value in the accent, both width display pixels
// wide, and no knob. Angles stay LVGL's defaults; set them for the sweep you want.
inline lv_obj_t *makeArc(lv_obj_t *parent, const Theme &theme, int32_t min, int32_t max, int32_t width)
{
    lv_obj_t *arc = lv_arc_create(parent);
    if (!arc)
        return nullptr;
    lv_arc_set_range(arc, min, max);
    lv_obj_set_style_arc_width(arc, width, LV_PART_MAIN);
    lv_obj_set_style_arc_width(arc, width, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(arc, lv_color_hex(theme.control), LV_PART_MAIN);
    lv_obj_set_style_arc_color(arc, lv_color_hex(theme.accent), LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(arc, LV_OPA_TRANSP, LV_PART_KNOB);
    lv_obj_set_style_pad_all(arc, 0, LV_PART_KNOB);
    return arc;
}

} // namespace kit_ui
