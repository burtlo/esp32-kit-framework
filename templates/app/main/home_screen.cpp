#include "home_screen.hpp"

#include "app_copy.hpp"
#include "kit_board.hpp"
#include "kit_ui_layout.hpp"
#include "kit_ui_widgets.hpp"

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

bool HomeViewController::createView(lv_obj_t *parent)
{
    if (!SplitPaneViewController::createView(parent))
        return false;
    const auto header = upperContentBounds();
    lv_obj_t *title = kit_ui::makeLabel(upperSlot(), title_font(), lv_color_white());
    lv_obj_t *board = kit_ui::makeLabel(upperSlot(), body_font(), lv_color_hex(0xB0BEC5));
    lv_obj_t *body = kit_ui::makeLabel(lowerSlot(), body_font(), lv_color_white());
    if (!title || !board || !body)
        return false;
    lv_label_set_text_static(title, app_copy::kTitle);
    lv_obj_set_pos(title, px(header.x), px(header.y) - px(4));
    lv_label_set_text_static(board, kit_board::caps().name);
    lv_obj_align_to(board, title, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 0);
    const auto content = lowerContentBounds();
    lv_label_set_text_static(body, app_copy::kWelcome);
    lv_obj_set_pos(body, px(content.x), px(content.y));
    return true;
}
