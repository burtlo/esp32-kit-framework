#include "lab01_transitions.hpp"

#include "esp_heap_caps.h"
#include "esp_log.h"

namespace lab01
{
namespace
{

const char *kTag = "lab01";

/* One RGB565 snapshot of a widget, in PSRAM. */
struct Snapshot {
    void *allocation = nullptr;
    lv_draw_buf_t buf{};
    lv_image_dsc_t dsc{};

    bool take(lv_obj_t *obj)
    {
        release();
        lv_obj_update_layout(obj);
        const int32_t w = lv_obj_get_width(obj);
        const int32_t h = lv_obj_get_height(obj);
        const uint32_t stride = lv_draw_buf_width_to_stride(w, LV_COLOR_FORMAT_RGB565);
        const size_t bytes = static_cast<size_t>(stride) * h;
        allocation = heap_caps_malloc(bytes + LV_DRAW_BUF_ALIGN - 1, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (!allocation)
            return false;
        const uintptr_t raw = reinterpret_cast<uintptr_t>(allocation);
        void *pixels = reinterpret_cast<void *>((raw + LV_DRAW_BUF_ALIGN - 1) & ~(uintptr_t)(LV_DRAW_BUF_ALIGN - 1));
        if (lv_draw_buf_init(&buf, w, h, LV_COLOR_FORMAT_RGB565, stride, pixels, bytes) != LV_RESULT_OK ||
            lv_snapshot_take_to_draw_buf(obj, LV_COLOR_FORMAT_RGB565, &buf) != LV_RESULT_OK) {
            release();
            return false;
        }
        dsc = {};
        dsc.header = buf.header;
        dsc.data_size = bytes;
        dsc.data = static_cast<const uint8_t *>(pixels);
        return true;
    }

    void release()
    {
        heap_caps_free(allocation);
        allocation = nullptr;
    }
};

Snapshot s_snapshot;
lv_obj_t *s_overlay = nullptr; /* the snapshot image on the top layer */
lv_obj_t *s_zoomed = nullptr;  /* the card being zoomed */
lv_area_t s_from{};

/* An image of the snapshot on the top layer, above every screen. */
lv_obj_t *show_snapshot(int32_t x, int32_t y)
{
    lv_obj_t *image = lv_image_create(lv_layer_top());
    if (!image)
        return nullptr;
    lv_image_set_src(image, &s_snapshot.dsc);
    lv_obj_set_pos(image, x, y);
    lv_obj_set_clickable(image, false);
    return image;
}

void start_anim(void *var, lv_anim_exec_xcb_t exec, int32_t from, int32_t to, uint32_t ms)
{
    lv_anim_t anim;
    lv_anim_init(&anim);
    lv_anim_set_var(&anim, var);
    lv_anim_set_exec_cb(&anim, exec);
    lv_anim_set_values(&anim, from, to);
    lv_anim_set_duration(&anim, ms);
    lv_anim_set_path_cb(&anim, lv_anim_path_ease_in_out);
    lv_anim_start(&anim);
}

void set_opa(void *obj, int32_t opa)
{
    lv_obj_set_style_opa(static_cast<lv_obj_t *>(obj), static_cast<lv_opa_t>(opa), 0);
}

/* Zoom: 0 to 1024 drives scale 1x to 2x and opacity full to clear. */
void zoom_step(void *obj, int32_t t)
{
    auto *card = static_cast<lv_obj_t *>(obj);
    lv_obj_set_style_transform_scale(card, 256 + (256 * t) / 1024, 0);
    lv_obj_set_style_opa(card, static_cast<lv_opa_t>(LV_OPA_COVER - (LV_OPA_COVER * t) / 1024), 0);
}

/* Fly: 0 to 1024 moves the card image from where it was to the top-left corner at half size. */
void fly_step(void *obj, int32_t t)
{
    auto *image = static_cast<lv_obj_t *>(obj);
    constexpr int32_t kToX = 12;
    constexpr int32_t kToY = 44;
    lv_obj_set_pos(image, s_from.x1 + ((kToX - s_from.x1) * t) / 1024, s_from.y1 + ((kToY - s_from.y1) * t) / 1024);
    lv_image_set_scale(image, 256 - (128 * t) / 1024);
}

} // namespace

bool cross_fade_start(kit_ui::RootViewController &root, std::unique_ptr<kit_ui::ViewController> next)
{
    transition_finish();
    kit_ui::ViewController *current = root.current();
    if (!current || !current->view() || !s_snapshot.take(current->view()))
        return false;
    root.replace(std::move(next), false);
    s_overlay = show_snapshot(0, 0);
    if (!s_overlay) {
        s_snapshot.release();
        return false;
    }
    start_anim(s_overlay, set_opa, LV_OPA_COVER, LV_OPA_TRANSP, kFadeMs);
    return true;
}

bool card_zoom_start(lv_obj_t *card)
{
    transition_finish();
    if (!card)
        return false;
    s_zoomed = card;
    /* Scale about the card's centre, over everything around it. */
    lv_obj_set_style_transform_pivot_x(card, LV_PCT(50), 0);
    lv_obj_set_style_transform_pivot_y(card, LV_PCT(50), 0);
    lv_obj_move_foreground(card);
    start_anim(card, zoom_step, 0, 1024, kZoomMs);
    return true;
}

bool card_fly_start(kit_ui::RootViewController &root, lv_obj_t *card, std::unique_ptr<kit_ui::ViewController> next)
{
    transition_finish();
    if (!card || !s_snapshot.take(card))
        return false;
    lv_obj_get_coords(card, &s_from);
    root.replace(std::move(next), false);
    s_overlay = show_snapshot(s_from.x1, s_from.y1);
    if (!s_overlay) {
        s_snapshot.release();
        return false;
    }
    lv_image_set_pivot(s_overlay, 0, 0);
    start_anim(s_overlay, fly_step, 0, 1024, kFlyMs);
    return true;
}

void transition_finish()
{
    if (s_overlay) {
        lv_obj_delete(s_overlay);
        s_overlay = nullptr;
    }
    s_snapshot.release();
    if (s_zoomed) {
        lv_anim_delete(s_zoomed, nullptr);
        s_zoomed = nullptr; /* the screen it was on is replaced next, which deletes it */
    }
    ESP_LOGD(kTag, "transition finished");
}

} /* namespace lab01 */
