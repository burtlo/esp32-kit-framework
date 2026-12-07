/*
 * LAB-01 LVGL memory placement: what each place for LVGL's memory costs on the
 * BOX-3 in frame time, and what it gives back in internal RAM.
 * Results and lessons: README.md and docs/lessons/lvgl-memory-placement.md.
 *
 * The variant (variants/<name>.defaults) picks the allocator; everything else
 * is set as the app sets it: two 40-line draw buffers, the UI kit's transitions,
 * snapshots in PSRAM. The walk moves through screens like the app's (see
 * lab01_scenes.hpp) for CONFIG_LAB01_ROUNDS rounds and prints:
 *
 *   KIT_FRAME mark=<step> cycle=<round> ...   frame timing (lab kit kit_frame)
 *   KIT_MEM phase=<step> ...                  memory at each step
 *   LAB_METRIC name=<n> value=<v> unit=<u>   allocation timings and counters
 *
 * kit lab matrix lab01 --board <board> runs every variant and prints one table.
 */
#include "kit_board.hpp"
#include "kit_lab.hpp"
#include "kit_frame.hpp"
#include "kit_mem.hpp"
#include "kit_ui_layout.hpp"
#include "kit_ui_view_controller.hpp"
#include "lab01_alloc.hpp"
#include "lab01_scenes.hpp"
#include "lab01_transitions.hpp"

#include <cstdio>
#include <memory>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

#ifndef LAB_SOURCE_COMMIT
#define LAB_SOURCE_COMMIT "-"
#endif

namespace
{

const char *kTag = "lab01";
constexpr uint32_t kMotionMs = 2400;

/* The opacity layer needs more than a 32 KB pool holds at once; the bounded internal pool
 * skips it rather than risk the crash the app saw (no transform layers rule). */
#if CONFIG_LAB01_ALLOC_BUILTIN
constexpr bool kLayerStep = false;
#else
constexpr bool kLayerStep = true;
#endif

kit_ui::RootViewController *s_root = nullptr;
int s_round = 0;

template <typename Screen>
Screen *current()
{
    return s_root ? static_cast<Screen *>(s_root->current()) : nullptr;
}

/* Runs fn with the display lock held. */
template <typename Fn>
void locked(Fn fn)
{
    if (kit_lab::lock()) {
        fn();
        kit_lab::unlock();
    }
}

void wait_ms(uint32_t ms)
{
    vTaskDelay(pdMS_TO_TICKS(ms));
}

/* Waits for a transition to end, at most timeoutMs. */
void wait_idle(uint32_t timeoutMs = 2000)
{
    for (uint32_t waited = 0; waited < timeoutMs; waited += 20) {
        bool busy = false;
        locked([&] { busy = s_root && s_root->busy(); });
        if (!busy)
            return;
        wait_ms(20);
    }
}

/* Ends a step: one KIT_FRAME window for what it drew, then memory, and in the first
 * round a screenshot. The window opened by the previous step's mark. */
void finish_step(const char *step)
{
    locked([&] { kit_frame::mark(step, s_round, kTag); });
    if (s_round == 1) {
        char name[32];
        std::snprintf(name, sizeof(name), "%s", step);
        kit_lab::checkpoint(name);
    } else {
        locked([&] { kit_mem::sample(kTag, step, s_round, true); });
    }
    /* Screenshots and memory reads draw nothing on screen, but the next window starts clean. */
    locked([&] { kit_frame::mark("_between", s_round, kTag); });
}

template <typename Screen>
void go(Screen *next, kit_ui::CoverDirection direction, const char *step)
{
    locked([&] { (void)s_root->replace(std::unique_ptr<kit_ui::ViewController>(next), true, direction); });
    wait_idle();
    wait_ms(150);
    finish_step(step);
}

/* Cross-fades to next, then marks the step. */
void cross_fade(kit_ui::ViewController *next, const char *step)
{
    bool started = false;
    locked([&] { started = lab01::cross_fade_start(*s_root, std::unique_ptr<kit_ui::ViewController>(next)); });
    if (!started) {
        delete next;
        ESP_LOGE(kTag, "LAB_FAILED lab=lab01 stage=%s", step);
        locked([&] {
            (void)s_root->replace(std::unique_ptr<kit_ui::ViewController>(new lab01::CarouselScreen()), false);
        });
    }
    wait_ms(lab01::kFadeMs + 50);
    locked([] { lab01::transition_finish(); });
    wait_ms(150);
    finish_step(step);
}

void round_of_screens()
{
    /* The roster: swipe to the far card and back, one card at a time. */
    for (int i = 1; i < 8; ++i) {
        locked([&] {
            if (auto *s = current<lab01::CarouselScreen>())
                s->showCard(i);
        });
        wait_ms(450);
    }
    for (int i = 6; i >= 0; i -= 2) {
        locked([&] {
            if (auto *s = current<lab01::CarouselScreen>())
                s->showCard(i);
        });
        wait_ms(450);
    }
    finish_step("carousel-swipe");

    go(new lab01::ListScreen(), kit_ui::CoverDirection::Forward, "cover-to-list");
    for (int percent : {35, 70, 100, 0}) {
        locked([&] {
            if (auto *s = current<lab01::ListScreen>())
                s->scrollTo(percent);
        });
        wait_ms(600);
    }
    finish_step("list-scroll");

    go(new lab01::MotionScreen(), kit_ui::CoverDirection::Reverse, "cover-back-to-motion");
    locked([&] {
        if (auto *s = current<lab01::MotionScreen>())
            s->play(kMotionMs);
    });
    wait_ms(kMotionMs + 100);
    finish_step("translate-motion");

    if (kLayerStep) {
        go(new lab01::LayerScreen(), kit_ui::CoverDirection::Forward, "cover-to-layer");
        locked([&] {
            if (auto *s = current<lab01::LayerScreen>())
                s->play(kMotionMs);
        });
        wait_ms(kMotionMs + 100);
        finish_step("layer-motion");
    }

    go(new lab01::CarouselScreen(), kit_ui::CoverDirection::RingWipe, "ring-to-carousel");

    /* Candidate transitions (lab01_transitions.hpp). Each starts on the carousel with the
     * first card centred and ends on the screen it opens. */
    if (kLayerStep) {
        bool started = false;
        locked([&] {
            auto *s = current<lab01::CarouselScreen>();
            started = s && lab01::card_zoom_start(s->card(0));
        });
        wait_ms(lab01::kZoomMs + 50);
        locked([&] {
            lab01::transition_finish();
            if (started)
                (void)s_root->replace(std::unique_ptr<kit_ui::ViewController>(new lab01::ListScreen()), false);
        });
        wait_ms(150);
        finish_step("zoom-card-to-list");
        cross_fade(new lab01::CarouselScreen(), "crossfade-to-carousel");
    }
    bool flew = false;
    locked([&] {
        auto *s = current<lab01::CarouselScreen>();
        flew = s && lab01::card_fly_start(*s_root, s->card(0),
                                          std::unique_ptr<kit_ui::ViewController>(new lab01::ListScreen()));
    });
    wait_ms(lab01::kFlyMs + 50);
    locked([] { lab01::transition_finish(); });
    wait_ms(150);
    finish_step(flew ? "fly-card-to-list" : "fly-card-failed");
    cross_fade(new lab01::CarouselScreen(), "crossfade-back-to-carousel");
}

void walk()
{
    kit_lab::checkpoint("ready");
    lab01_alloc::log("start");
    /* Allocation speed alone, with no drawing: objects and styles are small blocks. */
    locked([] { lab01::alloc_bench(20000); });
    locked([] { lab01::churn(10); });
    locked([] { kit_frame::mark("_between", 0, kTag); });
    for (s_round = 1; s_round <= CONFIG_LAB01_ROUNDS; ++s_round)
        round_of_screens();
    lab01_alloc::log("end");
    if (!kLayerStep)
        ESP_LOGI(kTag, "LAB_METRIC name=layer_step_skipped value=1 unit=flag");
    kit_lab::checkpoint("end");
    kit_lab::done();
}

} /* namespace */

extern "C" void app_main(void)
{
    kit_lab::Options options;
    options.lab = "lab01";
    options.buildId = LAB_SOURCE_COMMIT;
    /* As the first app on these boards ran it: a 12 KB LVGL task and two 40-line draw buffers. */
    options.lvglTaskStack = 12288;
    options.drawLines = 40;
    options.doubleBuffer = true;
    lv_display_t *display = kit_lab::start(options);
    if (display == nullptr)
        return;
    ESP_LOGI(kTag, "LAB01_VARIANT variant=%s rounds=%d", lab01_alloc::variant(), CONFIG_LAB01_ROUNDS);
    if (!kit_lab::lock(5000))
        return;
    const auto &caps = kit_board::caps();
    kit_ui_layout::configure(caps.displayWidth, caps.displayHeight, caps.hardwareButtons);
    if (!lab01::make_portraits())
        ESP_LOGE(kTag, "LAB_FAILED lab=lab01 stage=portraits");
    kit_frame::attach(display);
    s_root = new kit_ui::RootViewController(lv_screen_active());
    (void)s_root->replace(std::unique_ptr<kit_ui::ViewController>(new lab01::CarouselScreen()), false);
    kit_lab::unlock();
    if (kit_lab::wait_for_walk())
        walk();
}
