/*
 * LAB-02 in the PC renderer: the scenes to draw, and stand-ins for the board and lab kits.
 *
 * The screen code is the lab's own (main/link_screen.cpp) on the real UI kit, fed the states a link
 * goes through. Only what reaches hardware is replaced: the board's capabilities.
 */
#include "kit_board.hpp"
#include "kit_lab.hpp"
#include "kit_ui_layout.hpp"
#include "kit_ui_view_controller.hpp"
#include "lab_sim.h"
#include "link_copy.hpp"
#include "link_screen.hpp"

#include <memory>

namespace
{
kit_board::Capabilities s_caps = {"BOX-3", 320, 240, true, true, true, false};
kit_ui::RootViewController *s_root = nullptr;
} // namespace

namespace kit_board
{
const Capabilities &caps()
{
    return s_caps;
}
} // namespace kit_board

namespace kit_lab
{
int32_t min_touch()
{
    /* As on the boards: 44 px on the BOX-3, 132 px on the Tab5 (same physical size). */
    return s_caps.displayWidth >= 960 ? 132 : 44;
}
} // namespace kit_lab

extern "C" lab_sim_shot_t lab_sim_scene(int index, lv_obj_t *screen)
{
    if (index == 0) {
        lv_display_t *display = lv_obj_get_display(screen);
        s_caps.displayWidth = lv_display_get_horizontal_resolution(display);
        s_caps.displayHeight = lv_display_get_vertical_resolution(display);
        if (s_caps.displayWidth >= 960) {
            s_caps.name = "Tab5";
            s_caps.muteLatch = false;
            s_caps.accelerometer = true;
        }
        kit_ui_layout::configure(s_caps.displayWidth, s_caps.displayHeight, s_caps.hardwareButtons);
        s_root = new kit_ui::RootViewController(screen);
        (void)s_root->replace(std::unique_ptr<kit_ui::ViewController>(new LinkViewController()), false);
        return {"joining", 100};
    }
    auto *view = s_root ? static_cast<LinkViewController *>(s_root->current()) : nullptr;
    if (!view)
        return {nullptr, 0};
    static const char kHello[] = R"({"type":"hello"})";
    static const char kLong[] = R"({"type":"note","text":"a message longer than the line, cut with dots at the end"})";
    switch (index) {
    case 1:
        view->showStatus(link_copy::kUp);
        view->showRoom("box-a", 1);
        return {"linked", 50};
    case 2:
        view->showRoom("box-a", 2);
        view->showCounts(12, 11, 0);
        view->showLast(kHello, sizeof(kHello) - 1);
        return {"message", 50};
    case 3:
        view->showCounts(13, 12, 1);
        view->showLast(kLong, sizeof(kLong) - 1);
        return {"long-message", 50};
    case 4:
        view->showStatus(link_copy::kDown);
        return {"down", 50};
    default:
        return {nullptr, 0};
    }
}
