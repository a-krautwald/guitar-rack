#pragma once

#include "Filters.h"

#include <complex>
#include <vector>

namespace rack
{
/** Adds the notes an octave below, and works on chords.

    The signal is split into many narrow bands, each roughly holding one partial of one
    string. Halving a band's phase drops it an octave.
*/
class Octave
{
public:
    void prepare (double rate)
    {
        decimation = std::max (1, static_cast<int> (std::lround (rate / 11025.0)));
        const auto slowRate = rate / decimation;
        for (std::size_t i = 0; i < 4; ++i)
        {
            // An 8th order Butterworth low pass, in four sections.
            const auto q = 0.5 / std::cos (pi * (2.0 * static_cast<double> (i) + 1.0) / 16.0);
            before[i].lowPass (3800.0, rate, q);
            after[i].lowPass (3800.0, rate, q);
        }

        bands.clear();
        for (double hz = 55.0; hz < 2000.0;)
        {
            const auto width = 11.0 + 0.055 * hz; // wider higher up, as hearing is
            Band b;
            const auto radius = std::exp (-2.0 * pi * width / slowRate);
            b.pole = std::polar (static_cast<float> (radius), static_cast<float> (2.0 * pi * hz / slowRate));
            b.input = static_cast<float> (1.0 - radius);
            // Partials crowd together higher up, where halving them turns metallic. The sub doesn't need them.
            b.output = static_cast<float> (1.0 / (1.0 + std::pow (hz / 900.0, 4.0)));
            bands.push_back (b);
            hz += 0.75 * width;
        }
        reset();
    }

    void reset()
    {
        for (auto& f : before) f.reset();
        for (auto& f : after) f.reset();
        for (auto& b : bands)
            b.clear();
        phase = 0;
    }

    void set (float dryAmount, float downAmount)
    {
        dry = dryAmount;
        down = downAmount * 1.21f; // evens out the overlap between bands
    }

    float process (float x)
    {
        auto low = x;
        for (auto& f : before)
            low = f.process (low);

        // Zeros between the slow samples, smoothed over by the second filter.
        auto wet = 0.0f;
        if (phase == 0)
            wet = shift (low) * static_cast<float> (decimation);
        phase = (phase + 1) % decimation;
        for (auto& f : after)
            wet = f.process (wet);

        return dry * x + wet;
    }

private:
    using Complex = std::complex<float>;

    struct Band
    {
        Complex pole { 0.0f, 0.0f }, first, second, third, last;
        float input = 0.0f, output = 1.0f;
        float sign = 1.0f;          // which of the two square roots keeps the wave continuous

        void clear()
        {
            first = second = third = last = {};
            sign = 1.0f;
        }
    };

    static Complex times (Complex a, Complex b)
    {
        return { a.real() * b.real() - a.imag() * b.imag(), a.real() * b.imag() + a.imag() * b.real() };
    }

    float shift (float x)
    {
        float lower = 0.0f;

        for (auto& b : bands)
        {
            b.first = times (b.first, b.pole) + b.input * x;
            b.second = times (b.second, b.pole) + b.input * b.first;
            b.third = times (b.third, b.pole) + b.input * b.second;
            const auto z = b.third;
            const auto size = std::sqrt (z.real() * z.real() + z.imag() * z.imag());
            if (size < 1.0e-7f)
            {
                b.last = z;
                continue;
            }

            // Crossing the negative real axis is where the square root jumps.
            if (z.real() < 0.0f && (z.imag() < 0.0f) != (b.last.imag() < 0.0f))
                b.sign = -b.sign;
            b.last = z;

            lower += b.output * size * b.sign * std::sqrt (std::max (0.0f, 0.5f * (1.0f + z.real() / size)));
        }
        return down * lower;
    }

    std::vector<Band> bands;
    std::array<Biquad, 4> before, after;
    int decimation = 4, phase = 0;
    float dry = 1.0f, down = 0.0f;
};
} // namespace rack
