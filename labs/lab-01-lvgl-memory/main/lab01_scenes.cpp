#include "lab01_scenes.hpp"

#include "kit_ui_layout.hpp"
#include "kit_ui_view_kit.hpp"
#include "kit_ui_widgets.hpp"
#include "lab01_copy.hpp"

#include <cstdio>

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"

using kit_ui_layout::px;

namespace lab01
{
namespace
{

const char *kTag = "lab01";

/* Portraits are drawn smaller than their source, as the app scales avatars on cards. */
constexpr int32_t kPortraitSource = 120;
constexpr uint32_t kPortraitScale = 205; /* 256 is 1x: about 96 px on screen */
constexpr int kPortraits = 4;
constexpr int kCardCount = 8;
constexpr int kNoticeRows = 24;

lv_image_dsc_t s_portraits[kPortraits] = {};

lv_color_t token(uint32_t value)
{
    return lv_color_hex(value);
}

const kit_ui::Theme &theme()
{
    return kit_ui::viewTheme();
}

/* A soft round face on a two-colour background, so the portrait has edges and gradients
 * like real art rather than one flat colour. */
void paint_portrait(uint16_t *pixels, int index)
{
    const int n = kPortraitSource;
    const int cx = n / 2;
    const int cy = n / 2 - 6;
    const int r2 = (n / 3) * (n / 3);
    for (int y = 0; y < n; ++y) {
        for (int x = 0; x < n; ++x) {
            const int dx = x - cx;
            const int dy = y - cy;
            uint8_t red = static_cast<uint8_t>(40 + (index * 50 + y) % 120);
            uint8_t green = static_cast<uint8_t>(60 + (x * 2) % 100);
            uint8_t blue = static_cast<uint8_t>(90 + index * 30);
            if (dx * dx + dy * dy < r2) {
                red = static_cast<uint8_t>(220 - (dy + cy) / 3);
                green = static_cast<uint8_t>(180 - (dy + cy) / 4);
                blue = 150;
            }
            pixels[y * n + x] = static_cast<uint16_t>(((red & 0xF8) << 8) | ((green & 0xFC) << 3) | (blue >> 3));
        }
    }
}

lv_obj_t *make_title(lv_obj_t *parent, const char *text)
{
    lv_obj_t *title = kit_ui::makeLabel(parent, &lv_font_montserrat_20, token(theme().textPrimary));
    if (title) {
        lv_label_set_text_static(title, text);
        lv_obj_set_pos(title, px(12), px(8));
    }
    return title;
}

/* One roster card: rounded, with a portrait, a name and a coloured band along the bottom. */
lv_obj_t *make_card(lv_obj_t *parent, int index)
{
    lv_obj_t *card = lv_obj_create(parent);
    if (!card)
        return nullptr;
    lv_obj_remove_style_all(card);
    lv_obj_set_size(card, px(128), px(172));
    lv_obj_set_style_radius(card, px(16), 0);
    lv_obj_set_style_clip_corner(card, true, 0);
    lv_obj_set_style_bg_color(card, token(theme().surfaceLower), 0);
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(card, token(theme().control), 0);
    lv_obj_set_style_border_width(card, px(2), 0);
    lv_obj_set_scrollable(card, false);

    lv_obj_t *portrait = lv_image_create(card);
    if (portrait) {
        lv_image_set_src(portrait, &s_portraits[index % kPortraits]);
        lv_image_set_pivot(portrait, 0, 0);
        lv_image_set_scale(portrait, kPortraitScale);
        lv_obj_set_pos(portrait, px(16), px(12));
    }
    lv_obj_t *name = kit_ui::makeLabel(card, &lv_font_montserrat_16, token(theme().textPrimary));
    if (name) {
        lv_label_set_text_static(name, lab01_copy::kNames[index % kCardCount]);
        lv_obj_align(name, LV_ALIGN_BOTTOM_MID, 0, -px(30));
    }
    lv_obj_t *band = kit_ui::makePlain(card, false);
    if (band) {
        lv_obj_set_size(band, LV_PCT(100), px(20));
        lv_obj_align(band, LV_ALIGN_BOTTOM_MID, 0, 0);
        lv_obj_set_style_bg_color(band, token(index % 2 ? theme().accent : theme().recordRing), 0);
        lv_obj_set_style_bg_opa(band, LV_OPA_COVER, 0);
    }
    return card;
}

/* The notice list: a title and detail line per row, a symbol, and a divider. */
lv_obj_t *make_list(lv_obj_t *parent)
{
    lv_obj_t *list = lv_obj_create(parent);
    if (!list)
        return nullptr;
    lv_obj_remove_style_all(list);
    lv_obj_set_size(list, LV_PCT(100), px(200));
    lv_obj_set_pos(list, 0, px(40));
    lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);
    for (int i = 0; i < kNoticeRows; ++i) {
        lv_obj_t *row = lv_obj_create(list);
        if (!row)
            return list;
        lv_obj_remove_style_all(row);
        lv_obj_set_size(row, LV_PCT(100), px(52));
        lv_obj_set_style_border_side(row, LV_BORDER_SIDE_BOTTOM, 0);
        lv_obj_set_style_border_width(row, 1, 0);
        lv_obj_set_style_border_color(row, token(theme().control), 0);
        lv_obj_set_scrollable(row, false);
        lv_obj_t *icon = kit_ui::makeLabel(row, &lv_font_montserrat_20, token(theme().accent));
        lv_obj_t *title = kit_ui::makeLabel(row, &lv_font_montserrat_16, token(theme().textPrimary));
        lv_obj_t *detail = kit_ui::makeLabel(row, &lv_font_montserrat_14, token(theme().textSecondary));
        if (!icon || !title || !detail)
            return list;
        lv_label_set_text_static(icon, i % 3 ? LV_SYMBOL_BELL : LV_SYMBOL_IMAGE);
        lv_obj_set_pos(icon, px(12), px(14));
        lv_label_set_text_fmt(title, lab01_copy::kNoticeFormat, i + 1);
        lv_obj_set_pos(title, px(48), px(6));
        lv_label_set_text_static(detail, lab01_copy::kNoticeDetail);
        lv_obj_set_pos(detail, px(48), px(28));
    }
    return list;
}

/* Triangle wave over the animation: 0 to 1024 and back, `bounces` times. */
int32_t wave(int32_t t, int32_t bounces)
{
    const int32_t phase = (t * bounces * 2) % 2048;
    return phase < 1024 ? phase : 2047 - phase;
}

void move_card(void *obj, int32_t t)
{
    auto *card = static_cast<lv_obj_t *>(obj);
    const auto index = reinterpret_cast<intptr_t>(lv_obj_get_user_data(card));
    const int32_t w = wave(t, 2);
    lv_obj_set_style_translate_x(card, (w * px(60 + 10 * index)) / 1024 * (index % 2 ? 1 : -1), 0);
    lv_obj_set_style_translate_y(card, (w * px(30)) / 1024, 0);
    lv_obj_set_style_opa(card, static_cast<lv_opa_t>(LV_OPA_COVER - (w * 120) / 1024), 0);
}

void slide_layer(void *obj, int32_t t)
{
    lv_obj_set_style_translate_x(static_cast<lv_obj_t *>(obj), (wave(t, 2) * px(90)) / 1024 - px(45), 0);
}

void start_wave(lv_obj_t *obj, lv_anim_exec_xcb_t exec, uint32_t durationMs)
{
    lv_anim_t anim;
    lv_anim_init(&anim);
    lv_anim_set_var(&anim, obj);
    lv_anim_set_exec_cb(&anim, exec);
    lv_anim_set_values(&anim, 0, 1023);
    lv_anim_set_duration(&anim, durationMs);
    lv_anim_start(&anim);
}

} // namespace

bool make_portraits()
{
    const size_t bytes = kPortraitSource * kPortraitSource * sizeof(uint16_t);
    for (int i = 0; i < kPortraits; ++i) {
        if (s_portraits[i].data)
            continue;
        auto *pixels = static_cast<uint16_t *>(heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
        if (!pixels)
            return false;
        paint_portrait(pixels, i);
        lv_image_dsc_t &dsc = s_portraits[i];
        dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
        dsc.header.cf = LV_COLOR_FORMAT_RGB565;
        dsc.header.w = kPortraitSource;
        dsc.header.h = kPortraitSource;
        dsc.header.stride = kPortraitSource * sizeof(uint16_t);
        dsc.data_size = bytes;
        dsc.data = reinterpret_cast<const uint8_t *>(pixels);
    }
    return true;
}

/* --- Carousel ---------------------------------------------------------------------------- */

bool CarouselScreen::createView(lv_obj_t *parent)
{
    if (!ViewController::createView(parent) || !make_title(root_, lab01_copy::kCarouselTitle))
        return false;
    row_ = lv_obj_create(root_);
    if (!row_)
        return false;
    lv_obj_remove_style_all(row_);
    lv_obj_set_size(row_, LV_PCT(100), px(190));
    lv_obj_set_pos(row_, 0, px(44));
    lv_obj_set_flex_flow(row_, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row_, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(row_, px(12), 0);
    lv_obj_set_style_pad_hor(row_, px(96), 0);
    lv_obj_set_scroll_dir(row_, LV_DIR_HOR);
    lv_obj_set_scroll_snap_x(row_, LV_SCROLL_SNAP_CENTER);
    lv_obj_set_scrollbar_mode(row_, LV_SCROLLBAR_MODE_OFF);
    for (int i = 0; i < kCardCount; ++i) {
        if (!make_card(row_, i))
            return false;
    }
    return true;
}

void CarouselScreen::viewWasRemoved()
{
    row_ = nullptr;
}

int CarouselScreen::cards() const
{
    return kCardCount;
}

lv_obj_t *CarouselScreen::card(int index) const
{
    if (!row_ || index < 0 || index >= static_cast<int>(lv_obj_get_child_count(row_)))
        return nullptr;
    return lv_obj_get_child(row_, index);
}

void CarouselScreen::showCard(int index)
{
    if (!row_ || index < 0 || index >= static_cast<int>(lv_obj_get_child_count(row_)))
        return;
    lv_obj_scroll_to_view(lv_obj_get_child(row_, index), LV_ANIM_ON);
}

/* --- List -------------------------------------------------------------------------------- */

bool ListScreen::createView(lv_obj_t *parent)
{
    if (!ViewController::createView(parent) || !make_title(root_, lab01_copy::kListTitle))
        return false;
    list_ = make_list(root_);
    return list_ != nullptr;
}

void ListScreen::viewWasRemoved()
{
    list_ = nullptr;
}

void ListScreen::scrollTo(int percent)
{
    if (!list_)
        return;
    lv_obj_update_layout(list_);
    const int32_t range = lv_obj_get_scroll_top(list_) + lv_obj_get_scroll_bottom(list_);
    lv_obj_scroll_to_y(list_, range * percent / 100, LV_ANIM_ON);
}

/* --- Motion ------------------------------------------------------------------------------ */

bool MotionScreen::createView(lv_obj_t *parent)
{
    if (!ViewController::createView(parent) || !make_title(root_, lab01_copy::kMotionTitle))
        return false;
    for (int i = 0; i < kCards; ++i) {
        lv_obj_t *card = kit_ui::makePlain(root_, false);
        if (!card)
            return false;
        lv_obj_set_size(card, px(88), px(56));
        lv_obj_set_pos(card, px(16 + (i % 3) * 100), px(56 + (i / 3) * 84));
        lv_obj_set_style_radius(card, px(12), 0);
        lv_obj_set_style_bg_color(card, token(i % 2 ? theme().accent : theme().surfaceLower), 0);
        lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
        lv_obj_set_style_shadow_width(card, px(8), 0);
        lv_obj_set_style_shadow_color(card, token(theme().controlShadow), 0);
        lv_obj_set_user_data(card, reinterpret_cast<void *>(static_cast<intptr_t>(i)));
        lv_obj_t *name = kit_ui::makeLabel(card, &lv_font_montserrat_16, token(theme().textPrimary));
        if (!name)
            return false;
        lv_label_set_text_static(name, lab01_copy::kNames[i]);
        lv_obj_center(name);
        cards_[i] = card;
    }
    return true;
}

void MotionScreen::viewWasRemoved()
{
    /* Deleting a widget also deletes its animations. */
    for (auto &card : cards_)
        card = nullptr;
}

void MotionScreen::play(uint32_t durationMs)
{
    for (lv_obj_t *card : cards_) {
        if (card)
            start_wave(card, move_card, durationMs);
    }
}

/* --- Layer ------------------------------------------------------------------------------- */

bool LayerScreen::createView(lv_obj_t *parent)
{
    if (!ViewController::createView(parent))
        return false;
    card_ = kit_ui::makePlain(root_, false);
    if (!card_)
        return false;
    lv_obj_set_size(card_, px(200), px(150));
    lv_obj_align(card_, LV_ALIGN_CENTER, 0, px(10));
    lv_obj_set_style_radius(card_, px(16), 0);
    lv_obj_set_style_bg_color(card_, token(theme().surfaceLower), 0);
    lv_obj_set_style_bg_opa(card_, LV_OPA_COVER, 0);
    /* Opacity on a parent with children: LVGL draws the card into a layer, then blends it. */
    lv_obj_set_style_opa(card_, LV_OPA_70, 0);
    lv_obj_t *title = kit_ui::makeLabel(card_, &lv_font_montserrat_20, token(theme().textPrimary));
    lv_obj_t *body = kit_ui::makeLabel(card_, &lv_font_montserrat_14, token(theme().textSecondary));
    lv_obj_t *portrait = lv_image_create(card_);
    if (!title || !body || !portrait)
        return false;
    lv_label_set_text_static(title, lab01_copy::kLayerTitle);
    lv_obj_set_pos(title, px(12), px(10));
    lv_label_set_text_static(body, lab01_copy::kLayerBody);
    lv_label_set_long_mode(body, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(body, px(110));
    lv_obj_set_pos(body, px(12), px(40));
    lv_image_set_src(portrait, &s_portraits[0]);
    lv_image_set_pivot(portrait, 0, 0);
    lv_image_set_scale(portrait, 154); /* about 72 px */
    lv_obj_set_pos(portrait, px(124), px(44));
    return true;
}

void LayerScreen::viewWasRemoved()
{
    card_ = nullptr;
}

void LayerScreen::play(uint32_t durationMs)
{
    if (card_)
        start_wave(card_, slide_layer, durationMs);
}

/* --- Allocation timings ------------------------------------------------------------------ */

void churn(int times)
{
    int64_t build_us = 0;
    int64_t delete_us = 0;
    int done = 0;
    for (int i = 0; i < times; ++i) {
        const int64_t start = esp_timer_get_time();
        lv_obj_t *screen = lv_obj_create(nullptr);
        lv_obj_t *list = screen ? make_list(screen) : nullptr;
        const int64_t built = esp_timer_get_time();
        if (screen)
            lv_obj_delete(screen);
        const int64_t deleted = esp_timer_get_time();
        if (!list)
            break;
        build_us += built - start;
        delete_us += deleted - built;
        ++done;
    }
    ESP_LOGI(kTag, "LAB_METRIC name=churn_rounds value=%d unit=screens", done);
    if (done) {
        ESP_LOGI(kTag, "LAB_METRIC name=churn_build_us value=%lld unit=us", build_us / done);
        ESP_LOGI(kTag, "LAB_METRIC name=churn_delete_us value=%lld unit=us", delete_us / done);
    }
}

void alloc_bench(int operations)
{
    constexpr int kSlots = 64;
    void *slots[kSlots] = {};
    uint32_t seed = 12345;
    int failed = 0;
    const int64_t start = esp_timer_get_time();
    for (int i = 0; i < operations; ++i) {
        seed = seed * 1103515245u + 12345u;
        const int slot = static_cast<int>((seed >> 8) % kSlots);
        const size_t size = 16 + (seed >> 16) % 240; /* 16 to 255 bytes: objects, styles, labels */
        lv_free(slots[slot]);
        slots[slot] = lv_malloc(size);
        if (!slots[slot])
            ++failed;
    }
    for (void *&slot : slots) {
        lv_free(slot);
        slot = nullptr;
    }
    const int64_t took = esp_timer_get_time() - start;
    ESP_LOGI(kTag, "LAB_METRIC name=alloc_ns_per_op value=%lld unit=ns", operations ? took * 1000 / operations : 0);
    ESP_LOGI(kTag, "LAB_METRIC name=alloc_failed value=%d unit=allocations", failed);
}

} /* namespace lab01 */
