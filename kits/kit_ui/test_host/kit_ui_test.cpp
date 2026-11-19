// UI kit v1 host checks on real LVGL, built 32-bit like the app's host tests.
#include "kit_ui_anim.hpp"
#include "kit_ui_controls.hpp"
#include "kit_ui_view_kit.hpp"
#include "kit_ui_widgets.hpp"

#include <cassert>
#include <cstdio>
#include <cstring>

namespace
{
uint32_t tick = 0;
uint32_t clockTick()
{
    return tick;
}
void flush(lv_display_t *display, const lv_area_t *, uint8_t *)
{
    lv_display_flush_ready(display);
}
size_t heapUsed()
{
    lv_mem_monitor_t monitor;
    lv_mem_monitor(&monitor);
    return monitor.total_size - monitor.free_size;
}

void nullSafe()
{
    kit_ui::setText(nullptr, "x");
    kit_ui::setStaticText(nullptr, "x");
    kit_ui::setHidden(nullptr, true);
    kit_ui::setPos(nullptr, 1, 2);
    kit_ui::setFont(nullptr, LV_FONT_DEFAULT);
    kit_ui::setTextColor(nullptr, lv_color_white());
    kit_ui::setDisabled(nullptr, true);
    kit_ui::setChecked(nullptr, true);
    kit_ui::setSliderValue(nullptr, 3);
}

void setTextSkipsSameValue(lv_obj_t *parent)
{
    auto *label = kit_ui::makeLabel(parent, LV_FONT_DEFAULT, lv_color_white());
    assert(label);
    assert(kit_ui::setText(label, "Hello"));
    const char *before = lv_label_get_text(label);
    assert(!kit_ui::setText(label, "Hello"));    // Same text: reports no change.
    assert(lv_label_get_text(label) == before); // No reallocation for the same text.
    assert(kit_ui::setText(label, "Bye"));
    assert(std::strcmp(lv_label_get_text(label), "Bye") == 0);
    static const char kConstant[] = "Constant";
    kit_ui::setStaticText(label, kConstant);
    assert(lv_label_get_text(label) == kConstant); // Kept by pointer, not copied.
    kit_ui::setText(label, "Bye");
    kit_ui::setText(label, nullptr); // Ignored.
    assert(std::strcmp(lv_label_get_text(label), "Bye") == 0);
    lv_obj_delete(label);
}

void settersApplyAndRepeatFree(lv_obj_t *parent)
{
    auto *object = kit_ui::makePlain(parent);
    auto *label = kit_ui::makeLabel(parent, LV_FONT_DEFAULT, lv_color_white());
    auto *slider = lv_slider_create(parent);
    assert(object && label && slider);

    assert(kit_ui::setHidden(object, true));
    assert(lv_obj_is_hidden(object));
    assert(!kit_ui::setHidden(object, true));
    assert(kit_ui::setHidden(object, false));
    assert(!lv_obj_is_hidden(object));
    assert(kit_ui::setPos(object, 7, 9));
    lv_obj_update_layout(object); // get_x/get_y read laid-out coordinates.
    assert(lv_obj_get_x(object) == 7 && lv_obj_get_y(object) == 9);
    assert(!kit_ui::setPos(object, 7, 9));
    assert(kit_ui::setTextColor(label, lv_color_black()));
    assert(lv_color_eq(lv_obj_get_style_text_color(label, LV_PART_MAIN), lv_color_black()));
    assert(!kit_ui::setTextColor(label, lv_color_black()));
    assert(!kit_ui::setFont(label, LV_FONT_DEFAULT)); // makeLabel already set it.
    assert(kit_ui::setFont(label, &lv_font_montserrat_24));
    assert(!kit_ui::setFont(label, &lv_font_montserrat_24));
    assert(kit_ui::setFont(label, LV_FONT_DEFAULT));
    assert(kit_ui::setDisabled(slider, true));
    assert(lv_obj_has_state(slider, LV_STATE_DISABLED));
    assert(!kit_ui::setDisabled(slider, true));
    assert(kit_ui::setChecked(object, true));
    assert(lv_obj_has_state(object, LV_STATE_CHECKED));
    assert(kit_ui::setChecked(object, false));
    assert(!lv_obj_has_state(object, LV_STATE_CHECKED));
    lv_slider_set_range(slider, 0, 10);
    assert(kit_ui::setSliderValue(slider, 4));
    assert(lv_slider_get_value(slider) == 4);
    assert(!kit_ui::setSliderValue(slider, 4));

    // A render loop calling the same setters again allocates nothing. Warm up once, then measure.
    for (int i = 0; i < 50; ++i) {
        kit_ui::setText(label, "same");
        kit_ui::setHidden(object, false);
        kit_ui::setPos(object, 7, 9);
        kit_ui::setTextColor(label, lv_color_black());
        kit_ui::setFont(label, LV_FONT_DEFAULT);
        kit_ui::setDisabled(slider, true);
        kit_ui::setSliderValue(slider, 4);
    }
    const size_t settled = heapUsed();
    for (int i = 0; i < 50; ++i) {
        kit_ui::setText(label, "same");
        kit_ui::setTextColor(label, lv_color_black());
        kit_ui::setDisabled(slider, true);
    }
    assert(heapUsed() == settled);
    lv_obj_delete(slider);
    lv_obj_delete(label);
    lv_obj_delete(object);
}

void makersAddNoCallbacks(lv_obj_t *parent)
{
    auto *plain = kit_ui::makePlain(parent);
    auto *decoration = kit_ui::makePlain(parent, false);
    auto *label = kit_ui::makeLabel(parent, nullptr, lv_color_white());
    assert(plain && decoration && label);
    assert(lv_obj_get_event_count(plain) == 0);
    assert(lv_obj_get_event_count(label) == 0);
    assert(!lv_obj_is_scrollable(plain));
    assert(lv_obj_is_clickable(plain));
    assert(!lv_obj_is_clickable(decoration));
    assert(!lv_obj_is_clickable(label));
    assert(lv_obj_get_child_count(plain) == 0);
    lv_obj_delete(label);
    lv_obj_delete(decoration);
    lv_obj_delete(plain);
}

void animOpaSetsOpacity(lv_obj_t *parent)
{
    auto *object = kit_ui::makePlain(parent);
    kit_ui::animOpa(object, LV_OPA_50);
    assert(lv_obj_get_style_opa(object, LV_PART_MAIN) == LV_OPA_50);
    lv_obj_delete(object);
}
} // namespace

// Reads the colour for the object's current state, so a checked switch reports its checked fill.
bool sameColor(lv_obj_t *object, lv_part_t part, uint32_t hex)
{
    return lv_color_eq(lv_obj_get_style_bg_color(object, part), lv_color_hex(hex));
}

void controlsTakeTheirColoursFromTheTheme(lv_obj_t *parent)
{
    kit_ui::Theme theme;
    theme.textPrimary = 0x101010;
    theme.accent = 0x00AA00;
    theme.control = 0x333333;
    theme.secondary = 0xEEEEEE;

    auto *label = kit_ui::makeLabel(parent, LV_FONT_DEFAULT, theme);
    assert(lv_color_eq(lv_obj_get_style_text_color(label, LV_PART_MAIN), lv_color_hex(theme.textPrimary)));

    auto *slider = kit_ui::makeSlider(parent, theme, 0, 15, 8);
    assert(slider && lv_slider_get_min_value(slider) == 0 && lv_slider_get_max_value(slider) == 15);
    assert(sameColor(slider, LV_PART_MAIN, theme.control));
    assert(sameColor(slider, LV_PART_INDICATOR, theme.accent));
    assert(sameColor(slider, LV_PART_KNOB, theme.secondary));
    assert(lv_obj_get_style_pad_left(slider, LV_PART_KNOB) == 8);
    assert(lv_obj_get_event_count(slider) == 0);
    kit_ui::setDisabled(slider, true); // Disabled reads as inactive.
    assert(sameColor(slider, LV_PART_INDICATOR, theme.textSecondary));
    assert(sameColor(slider, LV_PART_KNOB, theme.textSecondary));

    auto *control = kit_ui::makeSwitch(parent, theme);
    assert(control && sameColor(control, LV_PART_MAIN, theme.control));
    assert(sameColor(control, LV_PART_KNOB, theme.secondary));
    assert(lv_obj_get_style_bg_opa(control, LV_PART_INDICATOR) == LV_OPA_TRANSP);
    kit_ui::setChecked(control, true);
    assert(sameColor(control, LV_PART_MAIN, theme.secondary)); // On fills the track with the secondary colour.
    assert(lv_obj_get_style_bg_opa(control, LV_PART_MAIN) == LV_OPA_COVER);
    assert(sameColor(control, LV_PART_KNOB, theme.onSecondary)); // A knob that differs from the track.
    assert(lv_obj_get_style_bg_opa(control, LV_PART_INDICATOR) == LV_OPA_TRANSP);
    assert(lv_obj_get_event_count(control) == 0);

    auto *arc = kit_ui::makeArc(parent, theme, 0, 20, 12);
    assert(arc && lv_arc_get_min_value(arc) == 0 && lv_arc_get_max_value(arc) == 20);
    assert(lv_color_eq(lv_obj_get_style_arc_color(arc, LV_PART_MAIN), lv_color_hex(theme.control)));
    assert(lv_color_eq(lv_obj_get_style_arc_color(arc, LV_PART_INDICATOR), lv_color_hex(theme.accent)));
    assert(lv_obj_get_style_arc_width(arc, LV_PART_INDICATOR) == 12);
    assert(lv_obj_get_style_bg_opa(arc, LV_PART_KNOB) == LV_OPA_TRANSP);
    assert(lv_obj_get_event_count(arc) == 0);

    lv_obj_delete(arc);
    lv_obj_delete(control);
    lv_obj_delete(slider);
    lv_obj_delete(label);
}

void pulseRestartsInsteadOfStacking(lv_obj_t *parent)
{
    auto *object = kit_ui::makePlain(parent);
    const uint32_t before = lv_anim_count_running();
    kit_ui::pulseOpa(object, LV_OPA_30, 700);
    assert(lv_anim_get(object, kit_ui::animOpa) != nullptr);
    kit_ui::pulseOpa(object, LV_OPA_40, 700);
    assert(lv_anim_count_running() == before + 1); // Restarted, not doubled.
    kit_ui::stopPulse(object);
    assert(lv_anim_get(object, kit_ui::animOpa) == nullptr);
    kit_ui::pulseOpa(nullptr, LV_OPA_30, 700); // Ignored.
    kit_ui::stopPulse(nullptr);
    lv_obj_delete(object);
}

const kit_ui::Theme &labTheme()
{
    static kit_ui::Theme theme;
    theme.surface = 0x123456;
    return theme;
}
int s_red = 0;
void pressRed()
{
    ++s_red;
}

void viewKitDefaultsAndHooks()
{
    // Unconfigured: the kit's own theme and font, no key actions; a lab can skip configure().
    assert(kit_ui::viewTheme().surface == kit_ui::Theme().surface);
    assert(kit_ui::viewFont(16) == LV_FONT_DEFAULT);
    assert(!std::strcmp(kit_ui::viewKit().backLabel, "Back"));
    kit_ui::ViewKit kit;
    kit.theme = labTheme;
    kit.pressRed = pressRed;
    kit.backLabel = "Return";
    kit_ui::configure(kit);
    assert(kit_ui::viewTheme().surface == 0x123456);
    assert(&kit_ui::viewTheme() == &labTheme()); // The same object: depth widgets may keep it.
    kit_ui::viewKit().pressRed();
    assert(s_red == 1 && !std::strcmp(kit_ui::viewKit().backLabel, "Return"));
    kit_ui::configure(kit_ui::ViewKit());
}

int main()
{
    lv_init();
    lv_tick_set_cb(clockTick);
    auto *display = lv_display_create(320, 240);
    static uint8_t stripe[320 * 16 * 2];
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(display, stripe, nullptr, sizeof(stripe), LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(display, flush);
    auto *parent = lv_screen_active();

    nullSafe();
    setTextSkipsSameValue(parent);
    settersApplyAndRepeatFree(parent);
    makersAddNoCallbacks(parent);
    animOpaSetsOpacity(parent);
    controlsTakeTheirColoursFromTheTheme(parent);
    pulseRestartsInsteadOfStacking(parent);
    viewKitDefaultsAndHooks();
    std::puts("kit_ui_test ok");
    return 0;
}
