#include "kit_ui_depth.hpp"

#include "kit_ui_layout.hpp"
#include "kit_ui_view_kit.hpp"
#include "src/core/lv_obj_class_private.h"

namespace kit_ui
{

namespace
{

using kit_ui_layout::px;

constexpr int32_t kHeaderRimHeight = 1;
constexpr int32_t kBodyShadeHeight = 2;
constexpr int32_t kRaisedHighlightHeight = 1;
constexpr int32_t kRaisedShadeHeight = 2;
constexpr int32_t kRaisedMinFlatRun = 8;
constexpr lv_opa_t kRaisedHighlightOpacity = LV_OPA_40;
constexpr lv_opa_t kRaisedShadeOpacity = LV_OPA_30;

// The theme the widget was built under, like every color set on it then. Read
// from the live theme instead, a screen redrawn or snapshotted after a theme
// change (sign-in, the theme button) would mix two themes.
const kit_ui::Theme &themeOf(lv_obj_t *obj)
{
    const auto *theme = static_cast<const kit_ui::Theme *>(lv_obj_get_user_data(obj));
    return theme ? *theme : kit_ui::viewTheme();
}

// Takes the layer's opacity and recolor, as LVGL does for the widget's own fill
// (lv_obj_init_draw_rect_dsc), so the rows fade with an ancestor and darken
// with the face while pressed. The software renderer applies neither by itself.
void fillRow(lv_layer_t *layer, int32_t x1, int32_t y1, int32_t x2, int32_t y2, lv_color_t color)
{
    if (layer->opa <= LV_OPA_MIN)
        return;
    lv_draw_rect_dsc_t row;
    lv_draw_rect_dsc_init(&row);
    row.base.layer = layer;
    row.bg_opa = layer->opa;
    const lv_color32_t recolor = layer->recolor;
    row.bg_color = lv_color_mix(lv_color_make(recolor.red, recolor.green, recolor.blue), color, recolor.alpha);
    const lv_area_t area{x1, y1, x2, y2};
    lv_draw_rect(layer, &row, &area);
}

void drawHeaderRim(lv_obj_t *slot, lv_layer_t *layer)
{
    lv_area_t c;
    lv_obj_get_coords(slot, &c);
    fillRow(layer, c.x1, c.y2 - px(kHeaderRimHeight) + 1, c.x2, c.y2, lv_color_hex(themeOf(slot).surfaceRim));
}

void drawBodyShade(lv_obj_t *slot, lv_layer_t *layer)
{
    lv_area_t c;
    lv_obj_get_coords(slot, &c);
    fillRow(layer, c.x1, c.y1, c.x2, c.y1 + px(kBodyShadeHeight) - 1, lv_color_hex(themeOf(slot).surfaceShade));
}

// Inset by the corner radius so no curve is computed.
void drawRaisedEdge(lv_obj_t *control, lv_layer_t *layer)
{
    if (lv_obj_has_state(control, LV_STATE_DISABLED))
        return;
    lv_area_t c;
    lv_obj_get_coords(control, &c);
    const int32_t width = lv_area_get_width(&c), height = lv_area_get_height(&c);
    const int32_t radius = LV_MIN(lv_obj_get_style_radius(control, LV_PART_MAIN), LV_MIN(width, height) / 2);
    const int32_t top = px(kRaisedHighlightHeight), bottom = px(kRaisedShadeHeight);
    if (width - 2 * radius < px(kRaisedMinFlatRun) || height < 2 * (top + bottom))
        return;
    const auto &theme = themeOf(control);
    const lv_color_t face = lv_obj_get_style_bg_color(control, LV_PART_MAIN);
    const lv_color_t light = lv_color_mix(lv_color_hex(theme.raisedHighlight), face, kRaisedHighlightOpacity);
    const lv_color_t dark = lv_color_mix(lv_color_hex(theme.raisedShade), face, kRaisedShadeOpacity);
    const bool pressed = lv_obj_has_state(control, LV_STATE_PRESSED);
    const int32_t x1 = c.x1 + radius, x2 = c.x2 - radius;
    fillRow(layer, x1, c.y1, x2, c.y1 + top - 1, pressed ? dark : light);
    fillRow(layer, x1, c.y2 - bottom + 1, x2, c.y2, pressed ? light : dark);
}

using Draw = void (*)(lv_obj_t *, lv_layer_t *);

// Runs the base class first, then draws over its background and under its children.
template <const lv_obj_class_t *Class, Draw draw>
void depthEvent(const lv_obj_class_t *, lv_event_t *event)
{
    if (lv_obj_event_base(Class, event) != LV_RESULT_OK)
        return;
    if (lv_event_get_code(event) != LV_EVENT_DRAW_MAIN)
        return;
    auto *obj = static_cast<lv_obj_t *>(lv_event_get_current_target(event));
    auto *layer = lv_event_get_layer(event);
    if (obj && layer)
        draw(obj, layer);
}

lv_obj_class_t derive(const lv_obj_class_t &base, const char *name)
{
    lv_obj_class_t derived = base;
    derived.base_class = &base;
    derived.constructor_cb = nullptr; // The base constructors still run.
    derived.destructor_cb = nullptr;
    derived.name = name;
    derived.theme_inheritable = LV_OBJ_CLASS_THEME_INHERITABLE_TRUE;
    return derived;
}

lv_obj_class_t header_slot_class = derive(lv_obj_class, "kit_header_slot");
lv_obj_class_t body_slot_class = derive(lv_obj_class, "kit_body_slot");
lv_obj_class_t raised_button_class = derive(lv_button_class, "kit_raised_button");

lv_obj_t *create(lv_obj_class_t &cls, void (*event)(const lv_obj_class_t *, lv_event_t *), lv_obj_t *parent)
{
    cls.event_cb = event;
    lv_obj_t *obj = lv_obj_class_create_obj(&cls, parent);
    if (!obj)
        return nullptr;
    lv_obj_class_init_obj(obj);
    lv_obj_set_user_data(obj, const_cast<kit_ui::Theme *>(&kit_ui::viewTheme()));
    return obj;
}

} // namespace

lv_obj_t *createHeaderSlot(lv_obj_t *parent)
{
    return create(header_slot_class, depthEvent<&header_slot_class, drawHeaderRim>, parent);
}

lv_obj_t *createBodySlot(lv_obj_t *parent)
{
    return create(body_slot_class, depthEvent<&body_slot_class, drawBodyShade>, parent);
}

lv_obj_t *createRaisedButton(lv_obj_t *parent)
{
    return create(raised_button_class, depthEvent<&raised_button_class, drawRaisedEdge>, parent);
}

} // namespace kit_ui
