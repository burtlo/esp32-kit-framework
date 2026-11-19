#include "kit_ui_view_kit.hpp"

namespace kit_ui
{
namespace
{
ViewKit &storage()
{
    static ViewKit kit;
    return kit;
}
} // namespace

void configure(const ViewKit &kit)
{
    storage() = kit;
}

const ViewKit &viewKit()
{
    return storage();
}

const Theme &viewTheme()
{
    static const Theme fallback;
    return storage().theme ? storage().theme() : fallback;
}

const lv_font_t *viewFont(int gridSize)
{
    return storage().font ? storage().font(gridSize) : LV_FONT_DEFAULT;
}
} // namespace kit_ui
