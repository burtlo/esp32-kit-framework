/*
 * LAB-00 starter: the lab every new kit lab is copied from (kit new lab).
 *
 * It boots to one screen on the BOX-3 or the Tab5. When the host asks
 * (LAB_WALK), it walks a short script: a checkpoint at each step records
 * memory and a screenshot, and LAB_DONE ends the run. kit lab run lab00 builds, flashes and runs it; the run lands in
 * artifacts/labs/lab00/. Replace the screen and the walk with the lab's own.
 */
#include "kit_board.hpp"
#include "kit_lab.hpp"
#include "kit_ui_layout.hpp"
#include "kit_ui_view_controller.hpp"
#include "starter_screen.hpp"

#include <memory>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#ifndef LAB_SOURCE_COMMIT
#define LAB_SOURCE_COMMIT "-"
#endif

namespace
{

/* The root view controller owns the screen shown; the starter has one. */
kit_ui::RootViewController *s_root = nullptr;

StarterViewController *starter()
{
    return s_root ? static_cast<StarterViewController *>(s_root->current()) : nullptr;
}

/* The scripted walk. Each step changes the screen, then marks a checkpoint. */
void walk()
{
    /* Checkpoint names become screenshot file names, so each is unique. */
    static const char *const kPressed[] = {"pressed-1", "pressed-2", "pressed-3"};
    kit_lab::checkpoint("ready");
    for (const char *name : kPressed) {
        if (kit_lab::lock()) {
            if (auto *screen = starter())
                screen->press();
            kit_lab::unlock();
        }
        kit_lab::checkpoint(name);
    }
    kit_lab::done();
}

} /* namespace */

extern "C" void app_main(void)
{
    kit_lab::Options options;
    options.lab = "lab00";
    options.buildId = LAB_SOURCE_COMMIT;
    if (kit_lab::start(options) == nullptr)
        return;
    if (!kit_lab::lock(5000))
        return;
    /* Screens are designed on the 320 x 240 grid; the layout scales them to this display. */
    const auto &caps = kit_board::caps();
    kit_ui_layout::configure(caps.displayWidth, caps.displayHeight, caps.hardwareButtons);
    s_root = new kit_ui::RootViewController(lv_screen_active());
    (void)s_root->replace(std::unique_ptr<kit_ui::ViewController>(new StarterViewController()), false);
    kit_lab::unlock();
    /* kit lab run lab00 asks for the walk; flashed by hand, the lab just waits for taps. */
    if (kit_lab::wait_for_walk())
        walk();
}
