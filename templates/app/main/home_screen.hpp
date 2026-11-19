#pragma once

#include "kit_ui_split_pane.hpp"

/*
 * The first screen: a split pane with the app's title and the board's name in the header,
 * and a line of text below. Each screen is a ViewController or SplitPaneViewController;
 * the root view controller in app_main.cpp shows one at a time.
 * Call every member with the display lock held (kit_board::display_lock).
 */
class HomeViewController final : public kit_ui::SplitPaneViewController
{
  public:
    const char *name() const override
    {
        return "Home";
    }

  protected:
    bool createView(lv_obj_t *parent) override;
};
