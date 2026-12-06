#pragma once

#include <cstdint>

/*
 * Small value types for code that runs on a tick (core_kit v1), shared by the app and the labs.
 * Plain C++: no IDF, FreeRTOS, LVGL or app code. Times are int64_t milliseconds from
 * whatever clock the caller uses.
 */
namespace kit_core
{

/*
 * The last value seen of something read every tick, and whether this tick's value is new.
 * The first value after construction without one, or after forget(), is only recorded: a
 * screen's first paint or a session's first look is not a change.
 */
template <typename T>
class Watched
{
  public:
    Watched() = default;
    // Starts known: the first differing value counts as a change.
    explicit Watched(const T &initial) : value_(initial), previous_(initial), known_(true) {}

    // Records next; true when it differs from a known earlier value.
    bool changed(const T &next)
    {
        if (!known_) {
            value_ = previous_ = next;
            known_ = true;
            return false;
        }
        if (next == value_)
            return false;
        previous_ = value_;
        value_ = next;
        return true;
    }
    const T &value() const
    {
        return value_;
    }
    // The value before the last change (equal to value() until something changes).
    const T &previous() const
    {
        return previous_;
    }
    bool known() const
    {
        return known_;
    }
    // The next value is a first look again.
    void forget()
    {
        known_ = false;
    }
    // Sets the value without counting it as a change.
    void reset(const T &value)
    {
        value_ = previous_ = value;
        known_ = true;
    }

  private:
    T value_{};
    T previous_{};
    bool known_ = false;
};

// A point in time something is due. Starts due at once.
class Deadline
{
  public:
    void at(int64_t when)
    {
        at_ = when;
    }
    void after(int64_t now, int64_t ms)
    {
        at_ = now + ms;
    }
    bool due(int64_t now) const
    {
        return now >= at_;
    }
    int64_t when() const
    {
        return at_;
    }

  private:
    int64_t at_ = 0;
};

// Retry waits that grow through a fixed table and stay on its last entry.
class Backoff
{
  public:
    template <int N>
    explicit Backoff(const int64_t (&waits)[N]) : waits_(waits), count_(N)
    {
    }
    // The wait before the next try; each call moves one step along the table.
    int64_t next()
    {
        const int64_t wait = waits_[step_];
        if (step_ + 1 < count_)
            ++step_;
        return wait;
    }
    void reset()
    {
        step_ = 0;
    }
    int step() const
    {
        return step_;
    }

  private:
    const int64_t *waits_;
    int count_;
    int step_ = 0;
};

// How a refused link open should wait. http is the upgrade's HTTP status, or 0 or less for none.
enum class OpenRetry {
    Backoff,      // the doubling wait: no answer, 5xx (a restart), 429, anything else
    NoRoute,      // 404 or 426: a server without the link; ask again after a long wait
    NewCredential // 401 or 403: wait for a new credential
};
inline OpenRetry classify_open(int http)
{
    if (http == 404 || http == 426)
        return OpenRetry::NoRoute;
    if (http == 401 || http == 403)
        return OpenRetry::NewCredential;
    return OpenRetry::Backoff;
}

// When a long-lived link (a WebSocket, a stream) tries to open again. Waits double from 2 s to a
// minute with up to a quarter more at random, so boards do not all return together after a server
// restart; a link that stayed up 30 s starts over at 2 s; a server without the route, or a refused
// credential, waits 15 minutes. random is any 32-bit value (0: no jitter).
class LinkRetry
{
  public:
    static constexpr int64_t kFirstMs = 2000;
    static constexpr int64_t kMaxMs = 60000;
    static constexpr int64_t kNoRouteMs = 15 * 60 * 1000;
    static constexpr int64_t kSteadyMs = 30000;

    bool due(int64_t now_ms) const
    {
        return now_ms >= at_;
    }
    // An open link dropped after up_ms. Returns the wait before the next try.
    int64_t dropped(int64_t now_ms, int64_t up_ms, uint32_t random)
    {
        if (up_ms >= kSteadyMs)
            wait_ = kFirstMs;
        const int64_t wait = backoff(now_ms, random);
        unreached_ = true;
        return wait;
    }
    // An open that failed with the upgrade's status (0 or less: no answer). Returns the wait.
    int64_t refused(int64_t now_ms, int http, uint32_t random)
    {
        unreached_ = http <= 0;
        switch (classify_open(http)) {
            case OpenRetry::NoRoute:
                no_route_ = true;
                at_ = now_ms + kNoRouteMs;
                return kNoRouteMs;
            case OpenRetry::NewCredential:
                awaiting_credential_ = true; // the next credential tries at once
                at_ = now_ms + kNoRouteMs;
                return kNoRouteMs;
            case OpenRetry::Backoff:
                break;
        }
        return backoff(now_ms, random);
    }
    // The app closed the link itself: the next open is at once.
    void reset()
    {
        at_ = 0;
        wait_ = kFirstMs;
        awaiting_credential_ = false;
        no_route_ = false;
        unreached_ = false;
    }
    // The credential changed: a link refused for the old one (401, 403) tries at once.
    void credentialChanged()
    {
        if (!awaiting_credential_)
            return;
        awaiting_credential_ = false;
        at_ = 0;
    }
    bool awaitingCredential() const
    {
        return awaiting_credential_;
    }
    // Another request succeeded while the link waited after a network failure: the network is
    // back, so the doubling starts over and the next try is at once. Waits for a missing route, a
    // new credential or a server's own refusal (5xx, 429) stay. True when it hurried the next try.
    bool networkBack(int64_t now_ms)
    {
        if (!unreached_ || no_route_ || awaiting_credential_)
            return false;
        wait_ = kFirstMs;
        if (due(now_ms))
            return false;
        at_ = 0;
        return true;
    }

  private:
    int64_t backoff(int64_t now_ms, uint32_t random)
    {
        no_route_ = false;
        const int64_t wait = wait_ + static_cast<int64_t>(random % static_cast<uint32_t>(wait_ / 4 + 1));
        at_ = now_ms + wait;
        wait_ = wait_ * 2 > kMaxMs ? kMaxMs : wait_ * 2;
        return wait;
    }
    int64_t at_ = 0;
    int64_t wait_ = kFirstMs;
    bool awaiting_credential_ = false;
    bool no_route_ = false;
    bool unreached_ = false;
};

// A clock a screen is handed by whoever owns time (the runtime, a test). Unset reads fallback.
struct Clock {
    void *context = nullptr;
    int64_t (*now)(void *) = nullptr;
    int64_t read(int64_t fallback) const
    {
        return now ? now(context) : fallback;
    }
};

} // namespace kit_core
