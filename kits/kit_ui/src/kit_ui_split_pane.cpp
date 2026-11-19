#include "kit_ui_split_pane.hpp"
#include "kit_ui_depth.hpp"
#include "kit_ui_layout.hpp"

#include "kit_ui_screen_keys.hpp"
#include "kit_ui_view_kit.hpp"

namespace kit_ui
{
using kit_ui_layout::px;

namespace
{

void styleSlot(lv_obj_t *slot, int32_t y, int32_t height, uint32_t color)
{
    lv_obj_remove_style_all(slot);
    lv_obj_set_size(slot, kit_ui_layout::contentWidth(), height);
    lv_obj_set_pos(slot, 0, y);
    lv_obj_set_style_bg_color(slot, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(slot, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(slot, 0, 0);
    lv_obj_set_style_pad_all(slot, 0, 0);
    lv_obj_set_scrollable(slot, false);
    lv_obj_set_clickable(slot, false);
    lv_obj_set_overflow_visible(slot, false);
}

} // namespace

lv_obj_t *SplitPaneViewController::createSlot(lv_obj_t *parent, bool header)
{
    return header ? createHeaderSlot(parent) : createBodySlot(parent);
}

bool SplitPaneViewController::createView(lv_obj_t *parent)
{
    if (!ViewController::createView(parent)) {
        return false;
    }
    lv_obj_set_clickable(root_, false);
    lv_obj_set_overflow_visible(root_, false);
    upper_ = createSlot(root_, true);
    if (!upper_) {
        return false;
    }
    styleSlot(upper_, 0, px(80), kit_ui::viewTheme().surfaceUpper);
    lower_ = createSlot(root_, false);
    if (!lower_) {
        return false;
    }
    styleSlot(lower_, px(80), px(160), kit_ui::viewTheme().surfaceLower);
    if (kit_ui_layout::active().onScreenKeys) {
        // The header spans the full width; RED and Back sit at its right end,
        // in the width the scaled grid leaves spare. Shown per controller.
        // Header content stays inside the first 308 grid pixels, clear of them.
        const int32_t right = kit_ui_layout::contentWidth() - px(ScreenKeys::kGap);
        const int32_t top = (px(80) - px(ScreenKeys::kRedSize)) / 2;
        red_key_ = createRedKey(upper_, px(ScreenKeys::kRedSize));
        back_key_ = createBackKey(upper_, px(ScreenKeys::kBackWidth), px(ScreenKeys::kRedSize), bootKeyLabel());
        if (!red_key_ || !back_key_)
            return false;
        lv_obj_set_pos(red_key_, right - px(ScreenKeys::kRedSize), top);
        lv_obj_set_pos(back_key_, right - px(ScreenKeys::kRedSize + ScreenKeys::kGap + ScreenKeys::kBackWidth), top);
        syncScreenKeys();
    }
    return true;
}

void SplitPaneViewController::syncScreenKeys()
{
    const auto show = [](lv_obj_t *key, bool shown) {
        if (!key || lv_obj_is_hidden(key) != shown)
            return;
        if (shown)
            lv_obj_set_hidden(key, false);
        else
            lv_obj_set_hidden(key, true);
    };
    show(red_key_, handlesRed());
    show(back_key_, handlesBoot());
    if (back_key_) {
        // Back takes the right edge when RED is hidden, so no gap is left there.
        const int32_t right = kit_ui_layout::contentWidth() - px(ScreenKeys::kGap);
        const int32_t width = px(ScreenKeys::kBackWidth);
        const int32_t x = handlesRed() ? right - px(ScreenKeys::kRedSize + ScreenKeys::kGap) - width : right - width;
        if (lv_obj_get_x(back_key_) != x)
            lv_obj_set_x(back_key_, x);
    }
}

void SplitPaneViewController::viewWasRemoved()
{
    upper_ = nullptr;
    lower_ = nullptr;
    red_key_ = nullptr;
    back_key_ = nullptr;
}

} // namespace kit_ui
