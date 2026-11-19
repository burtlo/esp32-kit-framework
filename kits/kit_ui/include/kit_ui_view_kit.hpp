#pragma once

#include "kit_ui_theme.hpp"
#include "lvgl.h"

#include <cstdint>

/*
 * What the view controllers, split pane, screen keys and depth widgets need from the program
 * that hosts them (ui_kit v1.2). Call configure() once at startup, before any screen is built;
 * every field is optional and a lab can skip the call entirely.
 */
namespace kit_ui
{
struct ViewKit {
    // The live theme. The reference must stay valid while widgets built under it exist: depth
    // widgets keep it, so a screen keeps one theme even if another becomes active.
    const Theme &(*theme)() = nullptr;
    // One memory sample, tagged <snake_name>_<phase> (KIT_MEM). Runs on the LVGL task.
    void (*probe)(const char *tag, int32_t detail) = nullptr;
    // Text face for a grid size (16, 24, 32). Unset: LV_FONT_DEFAULT.
    const lv_font_t *(*font)(int gridSize) = nullptr;
    // What the on-screen RED and BOOT keys do (kits without keys).
    void (*pressRed)() = nullptr;
    void (*pressBoot)() = nullptr;
    // Words on the on-screen keys.
    const char *backLabel = "Back";
    const char *sendLabel = "Send";
};

void configure(const ViewKit &kit);
const ViewKit &viewKit();
// The theme screens are built with now.
const Theme &viewTheme();
const lv_font_t *viewFont(int gridSize);
} // namespace kit_ui
