#include "starter_screen.hpp"

#include "kit_board.hpp"
#include "kit_lab.hpp"
#include "kit_ui_layout.hpp"
#include "kit_ui_widgets.hpp"
#include "starter_copy.hpp"

using kit_ui_layout::px;

namespace
{
const lv_font_t *title_font()
{
#if LV_FONT_MONTSERRAT_48
    if (kit_board::caps().displayWidth >= 960)
        return &lv_font_montserrat_48;
#endif
    return &lv_font_montserrat_20;
}

const lv_font_t *body_font()
{
#if LV_FONT_MONTSERRAT_32
    if (kit_board::caps().displayWidth >= 960)
        return &lv_font_montserrat_32;
#endif
    return &lv_font_montserrat_16;
}
} // namespace

bool StarterViewController::createView(lv_obj_t *parent)
{
    if (!SplitPaneViewController::createView(parent))
        return false;
    // Header: the title and the board it runs on, in the header's content bounds.
    const auto header = upperContentBounds();
    lv_obj_t *title = kit_ui::makeLabel(upperSlot(), title_font(), lv_color_white());
    lv_obj_t *kit = kit_ui::makeLabel(upperSlot(), body_font(), lv_color_hex(0xB0BEC5));
    // Body: the button and the count.
    lv_obj_t *button = lv_button_create(lowerSlot());
    lv_obj_t *label = button ? lv_label_create(button) : nullptr;
    count_ = kit_ui::makeLabel(lowerSlot(), body_font(), lv_color_white());
    if (!title || !kit || !label || !count_)
        return false;
    lv_label_set_text_static(title, starter_copy::kTitle);
    lv_obj_set_pos(title, px(header.x), px(header.y) - px(4));
    lv_label_set_text_static(kit, kit_board::caps().name);
    lv_obj_align_to(kit, title, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 0);
    /* Tappable objects are at least kit_lab::min_touch() on each side. */
    const int32_t touch = kit_lab::min_touch();
    const auto body = lowerContentBounds();
    lv_obj_set_size(button, touch * 3, touch);
    lv_obj_set_pos(button, px(body.x), px(body.y));
    lv_obj_add_event_cb(button, onClick, LV_EVENT_CLICKED, this);
    lv_label_set_text_static(label, starter_copy::kButton);
    lv_obj_set_style_text_font(label, body_font(), 0);
    lv_obj_center(label);
    lv_obj_align_to(count_, button, LV_ALIGN_OUT_BOTTOM_LEFT, 0, touch / 4);
    showCount();
    return true;
}

void StarterViewController::viewWasRemoved()
{
    count_ = nullptr;
    SplitPaneViewController::viewWasRemoved();
}

void StarterViewController::showCount()
{
    if (!count_)
        return;
    if (presses_ == 1)
        lv_label_set_text_static(count_, starter_copy::kCountOnce);
    else
        lv_label_set_text_fmt(count_, starter_copy::kCountFormat, presses_);
}

void StarterViewController::press()
{
    ++presses_;
    showCount();
}

void StarterViewController::onClick(lv_event_t *event)
{
    if (auto *self = static_cast<StarterViewController *>(lv_event_get_user_data(event)))
        self->press();
}