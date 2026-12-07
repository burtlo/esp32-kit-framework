// Core kit v1 host checks, built 32-bit like the app's host tests.
#include "kit_core.hpp"

#include <cassert>
#include <cstdio>
#include <initializer_list>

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
void linkRetry()
{
    assert(classify_open(404) == OpenRetry::NoRoute && classify_open(426) == OpenRetry::NoRoute);
    assert(classify_open(401) == OpenRetry::NewCredential && classify_open(403) == OpenRetry::NewCredential);
    assert(classify_open(502) == OpenRetry::Backoff && classify_open(0) == OpenRetry::Backoff);

    LinkRetry retry; // random 0: no jitter
    assert(retry.due(0));
    assert(retry.dropped(1000, 0, 0) == 2000 && !retry.due(2999) && retry.due(3000));
    assert(retry.dropped(3000, 0, 0) == 4000);
    assert(retry.dropped(7000, 0, 0) == 8000);
    for (int i = 0; i < 6; ++i)
        (void)retry.dropped(0, 0, 0);
    assert(retry.dropped(0, 0, 0) == LinkRetry::kMaxMs);
    assert(retry.dropped(0, 0, 999999) <= LinkRetry::kMaxMs + LinkRetry::kMaxMs / 4);
    assert(retry.dropped(0, LinkRetry::kSteadyMs, 0) == LinkRetry::kFirstMs); // stayed up: start over

    LinkRetry restart; // a server restart's 5xx and a cap's 429 double, not 15 minutes
    assert(restart.refused(0, 502, 0) == 2000 && restart.refused(0, 530, 0) == 4000);
    assert(restart.refused(0, 429, 0) == 8000 && restart.refused(0, -1, 0) == 16000);

    LinkRetry route;
    assert(route.refused(0, 404, 0) == LinkRetry::kNoRouteMs && !route.awaitingCredential());
    route.credentialChanged();
    assert(!route.due(1000) && route.due(LinkRetry::kNoRouteMs));

    LinkRetry credential;
    assert(credential.refused(5000, 401, 0) == LinkRetry::kNoRouteMs && credential.awaitingCredential());
    assert(!credential.due(6000));
    credential.credentialChanged();
    assert(credential.due(6000) && !credential.awaitingCredential());
    (void)credential.dropped(6000, 0, 0);
    credential.credentialChanged(); // nothing was refused: no change
    assert(!credential.due(6000));
    credential.reset();
    assert(credential.due(0) && credential.dropped(0, 0, 0) == LinkRetry::kFirstMs);

    LinkRetry outage; // another request succeeded: the network is back
    for (int i = 0; i < 6; ++i)
        (void)outage.refused(0, -1, 0);
    assert(!outage.due(50000));
    assert(outage.networkBack(50000) && outage.due(50000));
    assert(outage.refused(50000, -1, 0) == LinkRetry::kFirstMs);
    LinkRetry fresh;
    assert(!fresh.networkBack(0) && fresh.due(0));
    for (int http : {404, 426, 401, 403, 502, 503, 429}) {
        LinkRetry held;
        (void)held.refused(0, http, 0);
        assert(!held.networkBack(1000) && !held.due(1000));
    }
    LinkRetry after; // no answer after a 404 is the network again
    (void)after.refused(0, 404, 0);
    (void)after.refused(LinkRetry::kNoRouteMs, 0, 0);
    assert(after.networkBack(LinkRetry::kNoRouteMs + 1));
}
} // namespace

int main()
{
    watchedFirstLookIsSilent();
    watchedWithInitialCountsTheFirstChange();
    deadlines();
    backoffStaysOnItsLastStep();
    clocks();
    linkRetry();
    std::puts("kit_core_test ok");
    return 0;
}
