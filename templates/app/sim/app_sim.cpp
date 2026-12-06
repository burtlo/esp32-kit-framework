/*
 * This app in the PC renderer (kit sim): the scenes to draw, and a stand-in for the board.
 *
 * The screen code is the app's own (main/) on the real UI kit. Only what reaches hardware is
 * replaced: the board's capabilities. Add a scene per screen state worth checking; kit sim
 * --board box3 --save keeps their frame hashes, and CI checks them (kit sim --check).
 */
#include "home_screen.hpp"
#include "kit_board.hpp"
#include "kit_ui_layout.hpp"
#include "kit_ui_view_controller.hpp"
#include "lab_sim.h"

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
        (void)s_root->replace(std::unique_ptr<kit_ui::ViewController>(new HomeViewController()), false);
        return {"home", 100};
    }
    return {nullptr, 0};
}
