#include "link_screen.hpp"

#include "kit_board.hpp"
#include "kit_ui_layout.hpp"
#include "kit_ui_widgets.hpp"
#include "link_copy.hpp"

#include <cstdio>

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

const lv_color_t kQuiet = lv_color_hex(0xB0BEC5);
} // namespace

bool LinkViewController::createView(lv_obj_t *parent)
{
    if (!SplitPaneViewController::createView(parent))
        return false;
    const auto header = upperContentBounds();
    lv_obj_t *title = kit_ui::makeLabel(upperSlot(), title_font(), lv_color_white());
    lv_obj_t *board = kit_ui::makeLabel(upperSlot(), body_font(), kQuiet);
    status_ = kit_ui::makeLabel(lowerSlot(), body_font(), lv_color_white());
    room_ = kit_ui::makeLabel(lowerSlot(), body_font(), kQuiet);
    counts_ = kit_ui::makeLabel(lowerSlot(), body_font(), kQuiet);
    last_ = kit_ui::makeLabel(lowerSlot(), body_font(), lv_color_white());
    if (!title || !board || !status_ || !room_ || !counts_ || !last_)
        return false;
    lv_label_set_text_static(title, link_copy::kTitle);
    lv_obj_set_pos(title, px(header.x), px(header.y) - px(4));
    lv_label_set_text_static(board, kit_board::caps().name);
    lv_obj_align_to(board, title, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 0);

    const auto body = lowerContentBounds();
    const int32_t line = lv_font_get_line_height(body_font()) + px(4);
    lv_obj_set_pos(status_, px(body.x), px(body.y));
    lv_obj_set_pos(room_, px(body.x), px(body.y) + line);
    lv_obj_set_pos(counts_, px(body.x), px(body.y) + line * 2);
    lv_obj_set_pos(last_, px(body.x), px(body.y) + line * 3);
    lv_obj_set_size(last_, px(body.width), lv_font_get_line_height(body_font()));
    lv_label_set_long_mode(last_, LV_LABEL_LONG_MODE_DOTS);
    lv_label_set_text_static(status_, link_copy::kJoiningWifi);
    lv_label_set_text_static(room_, link_copy::kNoRoom);
    lv_label_set_text_static(last_, link_copy::kNoMessage);
    showCounts(0, 0, 0);
    return true;
}

void LinkViewController::viewWasRemoved()
{
    status_ = room_ = counts_ = last_ = nullptr;
    SplitPaneViewController::viewWasRemoved();
}

void LinkViewController::showStatus(const char *text)
{
    if (status_)
        lv_label_set_text_static(status_, text);
}

void LinkViewController::showRoom(const char *room, int pages)
{
    if (!room_)
        return;
    if (pages == 1)
        lv_label_set_text_fmt(room_, link_copy::kRoomOneFormat, room);
    else
        lv_label_set_text_fmt(room_, link_copy::kRoomFormat, room, pages);
}

void LinkViewController::showCounts(uint32_t in, uint32_t out, uint32_t dropped)
{
    if (counts_)
        lv_label_set_text_fmt(counts_, link_copy::kCountsFormat, static_cast<unsigned>(in),
                              static_cast<unsigned>(out), static_cast<unsigned>(dropped));
}

void LinkViewController::showLast(const char *text, size_t length)
{
    if (!last_)
        return;
    char shown[96];
    const size_t n = length < sizeof(shown) - 1 ? length : sizeof(shown) - 1;
    for (size_t i = 0; i < n; ++i)
        shown[i] = (text[i] >= ' ' && text[i] < 0x7f) ? text[i] : '?';
    shown[n] = '\0';
    lv_label_set_text(last_, shown);
}
