#pragma once

#include "Filters.h"

#include <utility>

namespace rack
{
/** The three distortions work at the oversampled rate. Knobs run from 0 to 10. */

inline float knobGain (float knob, float lowestDb, float highestDb)
{
    return std::pow (10.0f, (lowestDb + (highestDb - lowestDb) * knob * 0.1f) / 20.0f);
}

/** Tube Screamer style: keeps the lows clean and tight while the mids clip softly. */
class Overdrive
{
public:
    void prepare (double newRate)
    {
        rate = newRate;
        bass.set (720.0, rate);
        reset();
    }

    void reset()
    {
        bass.reset();
        tone.reset();
    }

    void set (float driveKnob, float toneKnob, float levelDb)
    {
        gain = knobGain (driveKnob, 6.0f, 42.0f);
        tone.set (700.0 * std::pow (10.0, 0.09 * toneKnob), rate);
        level = std::pow (10.0f, levelDb / 20.0f);
    }

    float process (float x)
    {
        const auto y = 0.6f * x + 0.22f * std::tanh (gain * bass.highPass (x));
        return level * tone.lowPass (y);
    }

private:
    double rate = 176400.0;
    OnePole bass, tone;
    float gain = 1.0f, level = 1.0f;
};

/** Big Muff style: two clipping stages in a row for a thick, endless wall, then a tone control that tilts from dark to buzzing. */
class Fuzz
{
public:
    void prepare (double rate)
    {
        input.highPass (45.0, rate);
        between.highPass (60.0, rate);
        smooth1.set (4200.0, rate);
        smooth2.set (5500.0, rate);
        dark.set (480.0, rate);
        bright.set (1100.0, rate);
        reset();
    }

    void reset()
    {
        input.reset();
        between.reset();
        smooth1.reset();
        smooth2.reset();
        dark.reset();
        bright.reset();
    }

    void set (float fuzzKnob, float toneKnob, float levelDb)
    {
        gain = knobGain (fuzzKnob, 14.0f, 50.0f);
        tilt = toneKnob * 0.1f;
        level = std::pow (10.0f, levelDb / 20.0f);
    }

    float process (float x)
    {
        x = smooth1.lowPass (std::tanh (gain * input.process (x)));
        x = smooth2.lowPass (std::tanh (5.0f * between.process (x) + 0.15f) - 0.1489f); // slightly lopsided, for even harmonics
        return 0.36f * level * ((1.0f - tilt) * dark.lowPass (x) + tilt * bright.highPass (x));
    }

private:
    Biquad input, between;
    OnePole smooth1, smooth2, dark, bright;
    float gain = 1.0f, tilt = 0.5f, level = 1.0f;
};

/** A plain valve-like amplifier: preamp, tone controls, power stage. */
class Amp
{
public:
    void prepare (double newRate)
    {
        rate = newRate;
        rumble.highPass (35.0, rate);
        coupling.highPass (25.0, rate);
        smooth.set (9000.0, rate);
        reset();
    }

    void reset()
    {
        for (auto* f : { &rumble, &coupling, &low, &middle, &high, &presence })
            f->reset();
        smooth.reset();
    }

    void set (float gainKnob, float bassKnob, float midKnob, float trebleKnob, float presenceKnob, float levelDb)
    {
        gain = knobGain (gainKnob, 6.0f, 46.0f);
        // Quieter amps are turned up to match, so that the gain knob changes the dirt more than the loudness.
        power = knobGain (gainKnob, 5.0f, 1.0f);
        low.lowShelf (140.0, rate, 2.4 * (bassKnob - 5.0));
        middle.peak (600.0, rate, 0.6, 2.4 * (midKnob - 5.0));
        high.highShelf (2200.0, rate, 2.4 * (trebleKnob - 5.0));
        presence.peak (3400.0, rate, 0.6, 2.4 * (presenceKnob - 5.0));
        level = 0.16f * std::pow (10.0f, levelDb / 20.0f); // at 0 dB, about as loud as the clean guitar's attack
    }

    float process (float x)
    {
        constexpr float bias = 0.2f, atRest = 0.19737532f; // tanh (bias)
        x = std::tanh (gain * rumble.process (x) + bias) - atRest;
        hardest = std::max (hardest, std::abs (x));
        x = smooth.lowPass (coupling.process (x));
        x = high.process (middle.process (low.process (x)));
        return level * presence.process (std::tanh (power * x));
    }

    /** How hard the first valve was driven since the last call: about 1 when it distorts heavily. */
    float takeHardest() { return std::exchange (hardest, 0.0f); }

private:
    double rate = 176400.0;
    Biquad rumble, coupling, low, middle, high, presence;
    OnePole smooth;
    float gain = 1.0f, power = 1.0f, level = 0.16f, hardest = 0.0f;
};

/** A closed-back 4x12 heard through a close microphone, as an equaliser. Without it, distortion is all fizz. */
class Cabinet
{
public:
    void prepare (double rate)
    {
        filters[0].highPass (50.0, rate, 0.8); // low enough to let the octave pedal through
        filters[1].peak (115.0, rate, 1.1, 3.5);
        filters[2].peak (420.0, rate, 0.9, -4.0);
        filters[3].peak (2600.0, rate, 1.0, 5.0);
        filters[4].lowPass (4600.0, rate, 0.9);
        filters[5].lowPass (5400.0, rate, 0.6);
        reset();
    }

    void reset()
    {
        for (auto& f : filters)
            f.reset();
    }

    float process (float x)
    {
        for (auto& f : filters)
            x = f.process (x);
        return x;
    }

private:
    std::array<Biquad, 6> filters;
};
} // namespace rack
