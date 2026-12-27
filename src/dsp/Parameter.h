#pragma once

#include <atomic>
#include <cmath>
#include <initializer_list>
#include <vector>

namespace rack
{
struct Timing;

/** A knob. Set from any thread, read by the audio thread. The id is used in saved settings, so it mustn't change. */
struct Parameter
{
    Parameter (const char* i, const char* n, const char* u, float lo, float hi, float def,
               std::initializer_list<const char*> names = {})
        : id (i), name (n), unit (u), min (lo), max (hi), defaultValue (def), choices (names), value (def) {}

    float load() const          { return value.load (std::memory_order_relaxed); }
    /** Ignores anything that isn't a number, which would silence the sound for good. */
    void operator= (float v)    { if (std::isfinite (v)) value.store (v, std::memory_order_relaxed); }

    const char* const id;
    const char* const name;
    const char* const unit;
    const float min, max, defaultValue;
    const std::vector<const char*> choices; // names for the values 0, 1, 2... of a selector
    Timing* timing = nullptr; // if it can follow the tempo

private:
    std::atomic<float> value;
};

/** A footswitch or button. */
struct Switch
{
    Switch (const char* i, bool def) : id (i), defaultValue (def), value (def) {}

    bool load() const           { return value.load (std::memory_order_relaxed); }
    void operator= (bool v)     { value.store (v, std::memory_order_relaxed); }

    const char* const id;
    const bool defaultValue;

private:
    std::atomic<bool> value;
};
} // namespace rack
