#include "kit_ui_screen_keys.hpp"

#include "kit_ui_depth.hpp"
#include "kit_ui_layout.hpp"
#include "kit_ui_view_kit.hpp"

namespace kit_ui
{

namespace
{

using kit_ui_layout::px;

void onRed(lv_event_t *)
{
    if (kit_ui::viewKit().pressRed)
        kit_ui::viewKit().pressRed();
}

void onBack(lv_event_t *)
{
    if (kit_ui::viewKit().pressBoot)
        kit_ui::viewKit().pressBoot();
}

} // namespace

lv_obj_t *createRedKey(lv_obj_t *parent, int32_t diameter)
{
    const auto &theme = kit_ui::viewTheme();
    lv_obj_t *red = lv_button_create(parent);
    if (!red)
        return nullptr;
    lv_obj_set_size(red, diameter, diameter);
    lv_obj_set_style_radius(red, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(red, lv_color_hex(theme.recordRing), 0);
    lv_obj_set_style_shadow_color(red, lv_color_hex(theme.controlShadow), 0);
    lv_obj_set_style_shadow_width(red, px(4), 0);
    // Touch down, as the physical key acts on press.
    lv_obj_add_event_cb(red, onRed, LV_EVENT_PRESSED, nullptr);
    return red;
}

lv_obj_t *createSendKey(lv_obj_t *parent, int32_t width, int32_t height)
{
    const auto &theme = kit_ui::viewTheme();
    lv_obj_t *send = createRaisedButton(parent);
    lv_obj_t *label = send ? lv_label_create(send) : nullptr;
    if (!label)
        return nullptr;
    lv_obj_set_size(send, width, height);
    lv_obj_set_style_radius(send, px(8), 0);
    lv_obj_set_style_bg_color(send, lv_color_hex(theme.recordRing), 0);
    lv_obj_set_style_shadow_color(send, lv_color_hex(theme.controlShadow), 0);
    lv_obj_set_style_text_font(label, kit_ui::viewFont(16), 0);
    lv_obj_set_style_text_color(label, lv_color_hex(0xFFFFFF), 0);
    lv_label_set_text_static(label, kit_ui::viewKit().sendLabel);
    lv_obj_center(label);
    lv_obj_add_event_cb(send, onRed, LV_EVENT_PRESSED, nullptr);
    return send;
}

lv_obj_t *createBackKey(lv_obj_t *parent, int32_t width, int32_t height, const char *text)
{
    const auto &theme = kit_ui::viewTheme();
    lv_obj_t *back = createRaisedButton(parent);
    lv_obj_t *label = back ? lv_label_create(back) : nullptr;
    if (!label)
        return nullptr;
    lv_obj_set_size(back, width, height);
    lv_obj_set_style_radius(back, px(8), 0);
    lv_obj_set_style_bg_color(back, lv_color_hex(theme.secondary), 0);
    lv_obj_set_style_shadow_color(back, lv_color_hex(theme.controlShadow), 0);
    lv_obj_set_style_text_font(label, kit_ui::viewFont(16), 0);
    // Symbols such as the gear come from the built-in face the TTF falls back to.
    lv_obj_set_style_text_color(label, lv_color_hex(theme.onSecondary), 0);
    lv_label_set_text_static(label, text ? text : kit_ui::viewKit().backLabel);
    lv_obj_center(label);
    lv_obj_add_event_cb(back, onBack, LV_EVENT_CLICKED, nullptr);
    return back;
}

} // namespace kit_ui
