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
