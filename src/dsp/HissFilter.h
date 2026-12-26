#pragma once

#include "Filters.h"

namespace rack
{
/** Takes out hiss and mains buzz while a note rings out.

    A string loses its highs within seconds, and what's left up there is only interference, which
    the pedals then amplify into a metallic buzz. This closes the highs in three steps as they sink
    into the noise, and opens them again on the next pick. It learns the noise between notes.
*/
class HissFilter
{
public:
    void prepare (double rate)
    {
        constexpr std::array<double, 3> cutoffs { 3500.0, 1600.0, 700.0 };
        for (std::size_t i = 0; i < bands.size(); ++i)
        {
            auto& b = bands[i];
            b.keep.lowPass (cutoffs[i], rate);
            // Two in a row, so that the loud lows don't count as highs.
            for (auto& f : b.detect)
                f.highPass (cutoffs[i], rate);
        }
        attack = coefficient (1.0, rate);
        release = coefficient (80.0, rate);
        opening = coefficient (2.0, rate);
        closing = coefficient (150.0, rate);
        learning = coefficient (1500.0, rate);
        patience = static_cast<int> (0.5 * rate);
        reset();
    }

    void reset()
    {
        for (auto& b : bands)
        {
            b.keep.reset();
            for (auto& f : b.detect)
                f.reset();
            b.envelope = 0.0f;
            b.gain = 1.0f;
            b.noise = usualNoise;
        }
        quiet = 0;
    }

    /** resting is true while nobody is playing, which is when the noise can be measured. */
    float process (float x, bool resting)
    {
        quiet = resting ? std::min (quiet + 1, patience) : 0;
        for (auto& b : bands)
        {
            // Detected before the band above closes it down, or one step would trigger the next.
            b.high = x;
            for (auto& f : b.detect)
                b.high = f.process (b.high);
        }
        for (auto& b : bands)
        {
            const auto level = std::abs (b.high);
            b.envelope += (level > b.envelope ? attack : release) * (level - b.envelope);
            if (quiet >= patience)
                b.noise += learning * (std::clamp (b.envelope, lowestNoise, highestNoise) - b.noise);

            // Closed up to 5 dB above the noise, fully open from 14 dB above it.
            const auto target = std::clamp ((b.envelope / b.noise - 1.8f) / 3.2f, 0.0f, 1.0f);
            b.gain += (target > b.gain ? opening : closing) * (target - b.gain);

            const auto low = b.keep.process (x);
            x = low + b.gain * (x - low);
        }
        return x;
    }

private:
    struct Band
    {
        Biquad keep;
        std::array<Biquad, 2> detect;
        float envelope = 0.0f, noise = 0.0f, gain = 1.0f, high = 0.0f;
    };

    static float coefficient (double ms, double rate) { return static_cast<float> (1.0 - std::exp (-1000.0 / (ms * rate))); }

    static constexpr float usualNoise = 3.0e-5f, lowestNoise = 1.0e-6f, highestNoise = 5.0e-4f;

    std::array<Band, 3> bands;
    float attack = 1.0f, release = 1.0f, opening = 1.0f, closing = 1.0f, learning = 0.0f;
    int patience = 1, quiet = 0;
};
} // namespace rack
