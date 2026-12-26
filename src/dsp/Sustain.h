#pragma once

#include <algorithm>
#include <cmath>

namespace rack
{
/** Compressor pedal: pulls the pick attack down and the tail up, so notes ring for longer. */
class Sustain
{
public:
    void prepare (double rate)
    {
        attack = coefficient (4.0, rate);
        release = coefficient (250.0, rate);
        envelope = 0.0f;
    }

    void reset() { envelope = 0.0f; }

    /** amount from 0 to 10. */
    void set (float amount, float levelDb)
    {
        threshold = std::pow (10.0f, (-12.0f - 3.6f * amount) / 20.0f); // -12 to -48 dB
        makeup = std::pow (10.0f, levelDb / 20.0f) * std::pow (0.2f / std::min (threshold, 0.2f), 0.85f);
    }

    float process (float x)
    {
        const auto level = std::abs (x);
        envelope += (level > envelope ? attack : release) * (level - envelope);
        const auto gain = envelope > threshold ? std::pow (threshold / envelope, 0.85f) : 1.0f; // about 7:1
        return x * gain * makeup;
    }

private:
    static float coefficient (double ms, double rate) { return static_cast<float> (1.0 - std::exp (-1000.0 / (ms * rate))); }

    float attack = 1.0f, release = 1.0f, envelope = 0.0f, threshold = 0.1f, makeup = 1.0f;
};
} // namespace rack
