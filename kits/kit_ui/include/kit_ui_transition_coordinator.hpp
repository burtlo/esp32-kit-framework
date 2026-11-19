#pragma once
#include "kit_ui_view_controller.hpp"

namespace kit_ui
{
// Record ring motion geometry.
struct RingMotion {
    static constexpr int32_t kOriginX = 160;
    static constexpr int32_t kOriginY = 282;
    static constexpr int32_t kRadiusStart = 42;
    static constexpr int32_t kRadiusCoverage = 365;
    static constexpr int32_t kBandWidth = 18;
    static constexpr uint32_t kDurationMs = 600;
    // Rows above the ring's inner edge, clamped to the LCD (0..240).
    static int32_t revealLine(int32_t outerRadius);
};

class TransitionCoordinator
{
  public:
    TransitionCoordinator(RootViewController &owner, SnapshotAllocator allocator);
    ~TransitionCoordinator();
    bool replace(std::unique_ptr<ViewController> next, bool animated, CoverDirection direction);
    void finishNow();
    void clear();
    bool busy() const
    {
        return busy_;
    }
    lv_obj_t *image() const
    {
        return image_;
    }
    lv_obj_t *ring() const
    {
        return ring_;
    }
    lv_obj_t *ringClip() const
    {
        return clip_;
    }

  private:
    bool capture(lv_obj_t *root, bool attach);
    bool attachImage();
    bool attachRing();
    void applyRing(int32_t radius);
    void releaseSnapshot();
    void complete();
    static void animateY(void *obj, int32_t y);
    static void animateRing(lv_anim_t *animation, int32_t radius);
    static void animationDone(lv_anim_t *animation);
    RootViewController &owner_;
    SnapshotAllocator allocator_;
    void *allocation_ = nullptr;
    lv_draw_buf_t draw_buf_{};
    lv_image_dsc_t descriptor_{};
    lv_obj_t *image_ = nullptr;
    lv_obj_t *clip_ = nullptr;
    lv_obj_t *ring_ = nullptr;
    lv_obj_t *animated_object_ = nullptr;
    bool collapse_ = false;
    bool busy_ = false;
    bool animating_ = false;
    bool clickable_ = false;
    uint32_t started_at_ = 0;
};
} // namespace kit_ui
