#pragma once

#include <algorithm>
#include <cmath>

namespace rack
{
/** Noise gate with hysteresis and hold, so a slowly decaying chord doesn't chatter. */
class NoiseGate
{
public:
    void prepare (double newSampleRate)
    {
        sampleRate = newSampleRate;
        // Slow enough to ride over the cycles of a very low string.
        detectorDecay = coefficient (40.0);
        attack = coefficient (1.0);
        holdLength = static_cast<int> (0.05 * sampleRate);
        setRelease (releaseMs);
        reset();
    }

    void reset()
    {
        envelope = gain = 0.0f;
        holdRemaining = 0;
        open = false;
    }

    void setThreshold (float db)
    {
        openLevel = std::pow (10.0f, db / 20.0f);
        closeLevel = openLevel * 0.5f; // 6 dB lower
    }

    void setRelease (float ms)
    {
        releaseMs = ms;
        release = coefficient (ms);
    }

    float process (float x) { return x * gainFor (x); }

    float gainFor (float x)
    {
        const auto level = std::abs (x);
        envelope = level > envelope ? level : envelope * detectorDecay;

        if (envelope >= openLevel)
        {
            open = true;
            holdRemaining = holdLength;
        }
        else if (envelope >= closeLevel && open)
        {
            holdRemaining = holdLength;
        }
        else if (holdRemaining > 0)
        {
            --holdRemaining;
        }
        else
        {
            open = false;
        }

        const auto target = open ? 1.0f : 0.0f;
        gain = target + (gain - target) * (open ? attack : release);
        return gain;
    }

    bool isOpen() const { return open; }

private:
    float coefficient (double ms) const
    {
        return static_cast<float> (std::exp (-1.0 / (0.001 * std::max (0.01, ms) * sampleRate)));
    }

    double sampleRate = 48000.0;
    float releaseMs = 200.0f;
    float openLevel = 0.001f, closeLevel = 0.0005f;
    float detectorDecay = 0.0f, attack = 0.0f, release = 0.0f;
    float envelope = 0.0f, gain = 0.0f;
    int holdLength = 0, holdRemaining = 0;
    bool open = false;
};
} // namespace rack
