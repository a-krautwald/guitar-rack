#pragma once

#include <atomic>

namespace rack
{
/** A knob. Set from any thread, read by the audio thread. The id is used in saved settings, so it mustn't change. */
struct Parameter
{
    Parameter (const char* i, const char* n, const char* u, float lo, float hi, float def)
        : id (i), name (n), unit (u), min (lo), max (hi), defaultValue (def), value (def) {}

    float load() const          { return value.load (std::memory_order_relaxed); }
    void operator= (float v)    { value.store (v, std::memory_order_relaxed); }

    const char* const id;
    const char* const name;
    const char* const unit;
    const float min, max, defaultValue;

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
