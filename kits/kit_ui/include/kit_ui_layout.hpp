#pragma once

#include <cstdint>

/*
 * Screen layout for the kit the firmware runs on.
 *
 * Every screen is designed on the 320x240 BOX-3 grid. px() turns a grid
 * length into display pixels: x1 on the BOX-3, x3 on the Tab5, where the
 * screens are drawn natively (no LVGL transform).
 *
 * Screens fill the whole display. On the Tab5 that is 1280x720, wider than
 * the 960 px the grid scales to; the spare width (extraWidth()) goes to the
 * right of the header, where the on-screen RED and BOOT sit, and to the
 * body, which centres its content across the full width.
 *
 * Wrap lengths, positions and offsets in px(). Leave counts, times,
 * opacities and colours alone. Media formats (sketch canvas, avatar files)
 * stay on the grid so kits keep exchanging the same messages.
 */

namespace kit_ui_layout
{

constexpr int32_t kGridWidth = 320;
constexpr int32_t kGridHeight = 240;

struct Profile {
    int32_t scale = 1;
    int32_t screenWidth = kGridWidth;
    int32_t screenHeight = kGridHeight;
    /* Where the screens are drawn. */
    int32_t contentX = 0;
    int32_t contentY = 0;
    /* Width the screens are drawn at: the full display. */
    int32_t contentWidth = kGridWidth;
    /* No physical RED and BOOT: screens draw their own (kit_ui_screen_keys). */
    bool onScreenKeys = false;
};

/* Picks the profile for a display. Call once before any screen is built.
 * Without a call the BOX-3 profile applies (host tests rely on that). */
void configure(int32_t displayWidth, int32_t displayHeight, bool hardwareButtons);

const Profile &active();

inline int32_t px(int32_t gridLength)
{
    return gridLength * active().scale;
}

/* A touch point on the display, back on the grid the screens are designed on. */
inline int32_t gridX(int32_t displayX)
{
    return (displayX - active().contentX) / active().scale;
}

inline int32_t gridY(int32_t displayY)
{
    return (displayY - active().contentY) / active().scale;
}

inline int32_t contentWidth()
{
    return active().contentWidth;
}

/* Display pixels beyond the scaled grid width: 0 on the BOX-3, 320 on the Tab5. */
inline int32_t extraWidth()
{
    return contentWidth() - px(kGridWidth);
}

/* Left edge that centres an item gridWidth wide across the full width. */
inline int32_t centeredX(int32_t gridWidth)
{
    return (contentWidth() - px(gridWidth)) / 2;
}

inline int32_t contentHeight()
{
    return px(kGridHeight);
}

} /* namespace kit_ui_layout */
