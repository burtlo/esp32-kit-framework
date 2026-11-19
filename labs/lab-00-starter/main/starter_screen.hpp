#pragma once

#include "kit_ui_split_pane.hpp"

/*
 * The starter's one screen, on the UI kit's view controllers (kits/ui): a split
 * pane with the title and the board's name in the header, and a button that counts presses below.
 * Replace it with the lab's own screens; each is a ViewController or SplitPaneViewController.
 * Call every member with the display lock held (kit_lab::lock).
 */
class StarterViewController final : public kit_ui::SplitPaneViewController
{
  public:
    const char *name() const override
    {
        return "Starter";
    }
    // Does what a tap on the button does, for the scripted walk.
    void press();

  protected:
    bool createView(lv_obj_t *parent) override;
    void viewWasRemoved() override;

  private:
    static void onClick(lv_event_t *event);
    void showCount();
    lv_obj_t *count_ = nullptr;
    int presses_ = 0;
};