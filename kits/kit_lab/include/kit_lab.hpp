#pragma once

/*
 * The lab entry points every kit lab uses. A lab's app_main calls start(),
 * builds its screens, and marks checkpoints. kitfw/lab.py reads the
 * serial lines these print:
 *
 *   LAB_READY lab=<name> build=<id> board=<board> width=<px> height=<px>
 *   KIT_MEM phase=<checkpoint> ...          (tag lab_mem; see kit_mem.hpp)
 *   KIT_SHOT INFO ... label=<checkpoint> ...  (a screenshot; see kit_shot.hpp)
 *   LAB_CHECKPOINT name=<checkpoint>
 *   LAB_DONE lab=<name>                     (the scripted walk is over)
 */

#include "lvgl.h"

namespace kit_lab
{

struct Options {
    const char *lab = "lab";   /* lab.yaml name, e.g. lab00 */
    const char *buildId = "-"; /* shown in LAB_READY and on every screenshot */
    unsigned lvglTaskStack = 8192;
    unsigned screenshotQueue = 4; /* frames held while being sent; 0 turns checkpoint screenshots off */
    /* BOX-3 draw buffer (kit_board::display_start): 0 keeps the board default of 16 lines.
     * A lab that measures drawing sets the values its app uses (the first app on these boards used 40, double). */
    unsigned drawLines = 0;
    bool doubleBuffer = false;
};

/* Starts the display, touch and the screenshot listener, and prints LAB_READY.
 * Returns the display, or nullptr on failure (a LAB_FAILED line says where). */
lv_display_t *start(const Options &options);

/* Takes the display lock (LVGL is not thread-safe). False on timeout. */
bool lock(int timeoutMs = 2000);
void unlock();

/* Records memory and a screenshot under name, after letting LVGL draw.
 * Call from a lab task, not the LVGL task, and without the lock held. */
void checkpoint(const char *name);

/* Prints LAB_IDLE and waits up to timeoutMs for the host to send LAB_WALK
 * (kit lab run does). True: run the scripted walk, then call done().
 * False: nobody asked, so the lab is being used by hand. */
bool wait_for_walk(int timeoutMs = 10000);

/* Tells the host the scripted walk is finished, after queued screenshots are sent. */
void done();

/* Smallest touch target for this kit, in pixels: buttons and other tappable
 * objects should be at least this wide and tall. */
int32_t min_touch();

} /* namespace kit_lab */
