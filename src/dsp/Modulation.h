#pragma once

#include "Filters.h"

#include <vector>

namespace rack
{
/** A delay line that can be read between samples. */
class DelayLine
{
public:
    void prepare (int longest)
    {
        std::size_t size = 1;
        while (size < static_cast<std::size_t> (longest) + 4)
            size *= 2;
        data.assign (size, 0.0f);
        mask = size - 1;
        position = 0;
    }

    void reset() { std::fill (data.begin(), data.end(), 0.0f); }

    void push (float x)
    {
        position = (position + 1) & mask;
        data[position] = x;
    }

    /** 0 is the sample just pushed. */
    float read (float samples) const
    {
        const auto whole = static_cast<std::size_t> (samples);
        const auto fraction = samples - static_cast<float> (whole);
        const auto a = data[(position - whole) & mask], b = data[(position - whole - 1) & mask];
        return a + fraction * (b - a);
    }

    float read (int samples) const { return data[(position - static_cast<std::size_t> (samples)) & mask]; }

private:
    std::vector<float> data { 0.0f, 0.0f };
    std::size_t mask = 1, position = 0;
};

struct Stereo
{
    float left = 0.0f, right = 0.0f;
};

/** Chorus, phaser and tremolo in one pedal. */
class Modulation
{
public:
    enum class Type { chorus, phaser, tremolo };

    void prepare (double newRate)
    {
        rate = newRate;
        line.prepare (static_cast<int> (0.04 * rate));
        reset();
    }

    void reset()
    {
        line.reset();
        for (auto& side : stages)
            side.fill (0.0f);
        feedback = {};
    }

    /** Knobs from 0 to 10. */
    void set (Type newType, float speedKnob, float depthKnob)
    {
        if (newType != type)
            reset();
        type = newType;
        step = 0.05 * std::pow (160.0, 0.1 * static_cast<double> (speedKnob)) / rate; // 0.05 to 8 Hz
        depth = 0.1f * depthKnob;
    }

    /** Follows the tempo instead of the speed knob, with the tremolo at its loudest when the cycle count is whole.
        It drifts into place over half a second or so, since a jump would click. */
    void follow (double cycleSeconds, double cycles)
    {
        auto behind = cycles + 0.75 - phase;
        behind -= std::round (behind);
        step = (1.0 / cycleSeconds + 5.0 * behind) / rate;
    }

    Stereo process (float x)
    {
        phase += step;
        if (phase >= 1.0)
            phase -= 1.0;
        else if (phase < 0.0)
            phase += 1.0;
        const auto a = wave (phase), b = wave (phase + 0.25);

        switch (type)
        {
            case Type::chorus:
            {
                line.push (x);
                const auto ms = static_cast<float> (0.001 * rate);
                return { 0.7f * (x + line.read ((9.0f + 6.0f * depth * a) * ms)),
                         0.7f * (x + line.read ((11.0f + 6.0f * depth * b) * ms)) };
            }
            case Type::phaser:
                return { phaseShift (x, a, stages[0], feedback.left), phaseShift (x, b, stages[1], feedback.right) };
            case Type::tremolo:
                break;
        }
        const auto gain = 1.0f - depth * (0.5f + 0.5f * a);
        return { x * gain, x * gain };
    }

private:
    static float wave (double p) { return static_cast<float> (std::sin (2.0 * pi * p)); }

    float phaseShift (float x, float lfo, std::array<float, 6>& state, float& last)
    {
        const auto hz = 600.0f * std::exp2 (1.8f * depth * lfo);
        const auto t = std::tan (static_cast<float> (pi / rate) * hz);
        const auto c = (t - 1.0f) / (t + 1.0f);
        auto y = x + 0.45f * last;
        for (auto& z : state)
        {
            const auto out = c * y + z;
            z = y - c * out;
            y = out;
        }
        last = y;
        return 0.65f * (x + y);
    }

    double rate = 44100.0, phase = 0.0, step = 0.0;
    float depth = 0.5f;
    Type type = Type::chorus;
    DelayLine line;
    std::array<std::array<float, 6>, 2> stages {};
    Stereo feedback;
};
} // namespace rack
