/*
 * LAB-00 in the PC renderer: the scenes to draw, and stand-ins for the board and lab kits.
 *
 * The screen code is the lab's own (main/starter_screen.cpp) on the real UI kit. Only what
 * reaches hardware is replaced: the board's capabilities and the touch minimum. A new lab
 * copies this folder with the starter and lists its own scenes.
 */
#include "kit_board.hpp"
#include "kit_lab.hpp"
#include "kit_ui_layout.hpp"
#include "kit_ui_view_controller.hpp"
#include "lab_sim.h"
#include "starter_screen.hpp"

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
        (void)s_root->replace(std::unique_ptr<kit_ui::ViewController>(new StarterViewController()), false);
        return {"ready", 100};
    }
    auto *starter = s_root ? static_cast<StarterViewController *>(s_root->current()) : nullptr;
    if (index <= 3 && starter) {
        starter->press();
        static const char *const kNames[] = {"", "pressed-1", "pressed-2", "pressed-3"};
        return {kNames[index], 50};
    }
    return {nullptr, 0};
}
