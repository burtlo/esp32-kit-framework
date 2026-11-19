// Core kit v1 host checks, built 32-bit like the app's host tests.
#include "kit_core.hpp"

#include <cassert>
#include <cstdio>

using namespace kit_core;

namespace
{
void watchedFirstLookIsSilent()
{
    Watched<int> seq;
    assert(!seq.known());
    assert(!seq.changed(7)); // First paint: recorded, not a change.
    assert(seq.known() && seq.value() == 7);
    assert(!seq.changed(7));
    assert(seq.changed(8) && seq.previous() == 7 && seq.value() == 8);
    seq.forget();
    assert(!seq.changed(9)); // A first look again.
    seq.reset(3);
    assert(!seq.changed(3) && seq.changed(4));
}

void watchedWithInitialCountsTheFirstChange()
{
    Watched<bool> card(true);
    assert(card.known());
    assert(!card.changed(true));
    assert(card.changed(false) && card.previous());
    assert(card.changed(true) && !card.previous());
}

void deadlines()
{
    Deadline due;
    assert(due.due(0)); // Starts due at once.
    due.after(100, 1000);
    assert(!due.due(1099) && due.due(1100) && due.when() == 1100);
    due.at(5);
    assert(due.due(5) && !due.due(4));
}

void backoffStaysOnItsLastStep()
{
    static const int64_t waits[] = {1000, 2000, 4000, 30000};
    Backoff retry(waits);
    assert(retry.next() == 1000 && retry.next() == 2000 && retry.next() == 4000);
    assert(retry.next() == 30000 && retry.next() == 30000 && retry.step() == 3);
    retry.reset();
    assert(retry.next() == 1000);
}

int64_t fixedNow(void *context)
{
    return *static_cast<int64_t *>(context);
}

void clocks()
{
    Clock unset;
    assert(unset.read(42) == 42);
    int64_t now = 9;
    Clock set{&now, fixedNow};
    assert(set.read(42) == 9);
    now = 10;
    assert(set.read(42) == 10);
}
} // namespace

int main()
{
    watchedFirstLookIsSilent();
    watchedWithInitialCountsTheFirstChange();
    deadlines();
    backoffStaysOnItsLastStep();
    clocks();
    std::puts("kit_core_test ok");
    return 0;
}
