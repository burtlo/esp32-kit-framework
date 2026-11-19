#include "kit_ui_layout.hpp"

namespace kit_ui_layout
{

namespace
{

Profile s_profile;

} /* namespace */

void configure(int32_t displayWidth, int32_t displayHeight, bool hardwareButtons)
{
    Profile p;
    p.screenWidth = displayWidth;
    p.screenHeight = displayHeight;
    /* Largest whole scale that fits the grid on the display. */
    int32_t scale = displayHeight / kGridHeight;
    while (scale > 1 && kGridWidth * scale > displayWidth)
        --scale;
    if (scale < 1)
        scale = 1;
    p.scale = scale;
    p.contentX = 0;
    p.contentY = (displayHeight - kGridHeight * scale) / 2;
    /* The BOX-3 draws exactly the grid; a wider kit draws to the full width. */
    p.contentWidth = hardwareButtons ? kGridWidth * scale : displayWidth;
    p.onScreenKeys = !hardwareButtons;
    s_profile = p;
}

const Profile &active()
{
    return s_profile;
}

} /* namespace kit_ui_layout */
