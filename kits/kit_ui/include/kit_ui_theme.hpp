#pragma once

#include <cstdint>

/*
 * Colour tokens the kit draws with (ui_kit v1.1; screen tokens added in 1.2). Makers take a
 * Theme argument; the view framework reads the live one from kit_ui::viewTheme(). The app builds
 * these from its themes; a lab fills its own. Values are 0xRRGGBB, as lv_color_hex takes them.
 */
namespace kit_ui
{
struct Theme {
    uint32_t surface = 0x111418;       // Screen background.
    uint32_t textPrimary = 0xF2F2F2;   // Labels.
    uint32_t textSecondary = 0xA9B1BC; // Quieter labels.
    uint32_t accent = 0x2196F3;        // Filled part of a control; a switch that is on.
    uint32_t onAccent = 0xFFFFFF;      // Text on the accent.
    uint32_t control = 0x3A4250;       // Empty track of a slider or switch.
    uint32_t secondary = 0xC7CDD6;     // Knobs and header buttons.
    // 1.2: split pane, screen keys and depth.
    uint32_t surfaceUpper = 0x101317;    // Split pane header.
    uint32_t surfaceLower = 0x1E252C;    // Split pane body.
    uint32_t surfaceRim = 0x000000;      // Line along the bottom of the header.
    uint32_t surfaceShade = 0x0B0E11;    // Shade the header casts on the body.
    uint32_t onSecondary = 0x111418;     // Text on a header button.
    uint32_t controlShadow = 0x000000;   // Drop shadow under buttons.
    uint32_t raisedHighlight = 0xFFFFFF; // Top edge of a raised button.
    uint32_t raisedShade = 0x000000;     // Bottom edge of a raised button.
    uint32_t recordRing = 0xE53935;      // RED: the record key, Send, the record wipe.
};
} // namespace kit_ui
