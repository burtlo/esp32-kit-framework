#pragma once

#include "kit_ui_view_controller.hpp"

#include <cstdint>

/*
 * The screens the walk moves through. Each copies the kind of drawing that costs
 * the app frame time, not the app's screens themselves:
 *
 *   CarouselScreen  the roster: rounded cards with a scaled portrait, a name and a band,
 *                   scrolled sideways with snap (the slowest R1 screen)
 *   ListScreen      notices and settings: many labels in a scrolled list
 *   MotionScreen    cards moved with translate_x / translate_y and faded with opacity;
 *                   no transform layers
 *   LayerScreen     one card faded as a whole, which LVGL draws into a layer first
 *
 * Moves between them use the UI kit's RootViewController, the app's own transitions.
 * Call every member with the display lock held.
 */
namespace lab01
{

/* Portraits in PSRAM, as the app preloads avatars. Call once, with the lock held. */
bool make_portraits();

class CarouselScreen final : public kit_ui::ViewController
{
  public:
    const char *name() const override
    {
        return "Carousel";
    }
    /* Scrolls (animated) so card index is centred. */
    void showCard(int index);
    int cards() const;
    /* The card at index, or nullptr. */
    lv_obj_t *card(int index) const;

  protected:
    bool createView(lv_obj_t *parent) override;
    void viewWasRemoved() override;

  private:
    lv_obj_t *row_ = nullptr;
};

class ListScreen final : public kit_ui::ViewController
{
  public:
    const char *name() const override
    {
        return "List";
    }
    /* Scrolls (animated) to a fraction of the list, 0 to 100. */
    void scrollTo(int percent);

  protected:
    bool createView(lv_obj_t *parent) override;
    void viewWasRemoved() override;

  private:
    lv_obj_t *list_ = nullptr;
};

class MotionScreen final : public kit_ui::ViewController
{
  public:
    const char *name() const override
    {
        return "Motion";
    }
    /* Starts the cards moving for durationMs. */
    void play(uint32_t durationMs);

  protected:
    bool createView(lv_obj_t *parent) override;
    void viewWasRemoved() override;

  private:
    static constexpr int kCards = 6;
    lv_obj_t *cards_[kCards] = {};
};

class LayerScreen final : public kit_ui::ViewController
{
  public:
    const char *name() const override
    {
        return "Layer";
    }
    /* Slides the faded card across and back for durationMs. */
    void play(uint32_t durationMs);

  protected:
    bool createView(lv_obj_t *parent) override;
    void viewWasRemoved() override;

  private:
    lv_obj_t *card_ = nullptr;
};

/* Builds a ListScreen-sized tree on a detached screen object and deletes it, `times` times.
 * Prints LAB_METRIC lines for the average build and delete time. No drawing. */
void churn(int times);

/* lv_malloc and lv_free of mixed small sizes, as widgets and styles ask for.
 * Prints LAB_METRIC alloc_ns_per_op. No drawing. */
void alloc_bench(int operations);

} /* namespace lab01 */
