#pragma once

#include "lvgl.h"
#include <cstdint>
#include <memory>

namespace kit_ui
{
/* KIT_MEM sample tagged <snake_name>_<phase>; must run on the LVGL task. */
void probeController(const char *name, const char *phase, int32_t detail);

class RootViewController;
class TransitionCoordinator;
// RingWipe and RingCollapse are the record enter/finish motion: the outgoing
// snapshot is clipped by a red ring growing from, or collapsing to, below the LCD.
enum class CoverDirection { Forward,
                            Reverse,
                            RingWipe,
                            RingCollapse };

class ViewController
{
  public:
    virtual ~ViewController();
    bool loadView(lv_obj_t *parent);
    void unloadView();
    lv_obj_t *view() const
    {
        return root_;
    }
    bool loaded() const
    {
        return loaded_;
    }
    bool appeared() const
    {
        return appeared_;
    }
    bool transitioning() const
    {
        return appearance_ != Appearance::None;
    }
    virtual const char *name() const = 0;
    virtual void render() {}
    // A screen that animates faster than the host's presentation tick asks for a shorter
    // period while it is shown; 0 keeps the host's default. The host keeps its one timer.
    virtual uint32_t framePeriodMs() const
    {
        return 0;
    }
    virtual bool handlesBoot() const
    {
        return false;
    }
    virtual bool handlesRed() const
    {
        return false;
    }
    virtual void onBoot() {}
    // Text on the on-screen BOOT key (kits without keys); nullptr means Back.
    virtual const char *bootKeyLabel() const
    {
        return nullptr;
    }
    // MUTE latched (device lock). Runs once before the session ends and this
    // controller is removed: finish or hand off work, do not navigate.
    virtual void willLock() {}
    virtual void onRed() {}

  protected:
    // The controller an LVGL event callback was registered with (its user data), or nullptr
    // while that controller is not loaded and on screen, so a late event does nothing.
    template <typename Controller>
    static Controller *liveFrom(lv_event_t *event)
    {
        auto *controller = static_cast<Controller *>(lv_event_get_user_data(event));
        return controller && controller->loaded() && controller->appeared() ? controller : nullptr;
    }
    virtual bool createView(lv_obj_t *parent);
    virtual void viewDidLoad() {}
    virtual void viewWillAppear() {}
    virtual void viewDidAppear() {}
    virtual void viewWillDisappear() {}
    virtual void viewDidDisappear() {}
    virtual void viewWillUnload() {}
    // Clear all derived LVGL handles immediately after the owned tree is deleted.
    virtual void viewWasRemoved() {}
    // On-screen RED and BOOT (kits without keys): show only what handlesRed()
    // and handlesBoot() accept right now. Runs after every render().
    virtual void syncScreenKeys() {}
    lv_obj_t *root_ = nullptr;

  private:
    friend class RootViewController;
    friend class TransitionCoordinator;
    void beginAppearanceTransition(bool appearing, bool animated);
    void endAppearanceTransition();
    void removeView();
    bool loaded_ = false;
    bool appeared_ = false;
    enum class Appearance { None,
                            Appearing,
                            Disappearing } appearance_ = Appearance::None;
};

class NoDestinationViewController final : public ViewController
{
  public:
    const char *name() const override
    {
        return "NoDestination";
    }
};

struct SnapshotAllocator {
    void *(*allocate)(size_t);
    void (*release)(void *);
    // Optional fault-injection seam; production uses lv_image_create.
    lv_obj_t *(*createImage)(lv_obj_t *);
};

class RootViewController
{
  public:
    explicit RootViewController(lv_obj_t *contentRoot, SnapshotAllocator allocator = {});
    ~RootViewController();
    bool replace(std::unique_ptr<ViewController> next, bool animated = true,
                 CoverDirection direction = CoverDirection::Forward);
    void clear();
    void finishTransition();
    bool busy() const;
    ViewController *current() const
    {
        return current_.get();
    }
    void render();
    void dispatchBoot();
    void dispatchRed();
    lv_obj_t *contentRoot() const
    {
        return content_root_;
    }
    lv_obj_t *snapshotImage() const;

  private:
    friend class TransitionCoordinator;
    void beginAppearance(ViewController &controller, bool appearing, bool animated);
    void endAppearance(ViewController &controller);
    lv_obj_t *content_root_;
    std::unique_ptr<ViewController> current_;
    std::unique_ptr<TransitionCoordinator> coordinator_;
    bool destroying_ = false;
};
} // namespace kit_ui
