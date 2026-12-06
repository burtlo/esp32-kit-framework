#pragma once

#include "kit_ui_split_pane.hpp"

#include <cstdint>

/*
 * The lab's one screen: the title and board in the header; below, the link's state, the room and how
 * many pages are in it, message counts, and the last message from a page. The link (app_main.cpp)
 * calls the setters; the screen only shows. Call every member with the display lock held.
 */
class LinkViewController final : public kit_ui::SplitPaneViewController
{
  public:
    const char *name() const override
    {
        return "Link";
    }
    void showStatus(const char *text);
    void showRoom(const char *room, int pages);
    void showCounts(uint32_t in, uint32_t out, uint32_t dropped);
    // The last message from a page, cut to fit (text, not NUL-terminated).
    void showLast(const char *text, size_t length);

  protected:
    bool createView(lv_obj_t *parent) override;
    void viewWasRemoved() override;

  private:
    lv_obj_t *status_ = nullptr;
    lv_obj_t *room_ = nullptr;
    lv_obj_t *counts_ = nullptr;
    lv_obj_t *last_ = nullptr;
};
