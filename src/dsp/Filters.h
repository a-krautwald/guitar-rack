#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace rack
{
constexpr double pi = 3.14159265358979323846;

/** The usual audio EQ cookbook filters. */
class Biquad
{
public:
    static constexpr double butterworth = 0.70710678;

    void lowPass (double hz, double rate, double q = butterworth)
    {
        const auto [c, alpha] = prepare (hz, rate, q);
        set ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + alpha, -2 * c, 1 - alpha);
    }

    void highPass (double hz, double rate, double q = butterworth)
    {
        const auto [c, alpha] = prepare (hz, rate, q);
        set ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + alpha, -2 * c, 1 - alpha);
    }

    void peak (double hz, double rate, double q, double db)
    {
        const auto [c, alpha] = prepare (hz, rate, q);
        const auto a = std::pow (10.0, db / 40.0);
        set (1 + alpha * a, -2 * c, 1 - alpha * a, 1 + alpha / a, -2 * c, 1 - alpha / a);
    }

    void lowShelf (double hz, double rate, double db)
    {
        const auto [c, alpha] = prepare (hz, rate, butterworth);
        const auto a = std::pow (10.0, db / 40.0), s = 2 * std::sqrt (a) * alpha;
        set (a * ((a + 1) - (a - 1) * c + s), 2 * a * ((a - 1) - (a + 1) * c), a * ((a + 1) - (a - 1) * c - s),
             (a + 1) + (a - 1) * c + s, -2 * ((a - 1) + (a + 1) * c), (a + 1) + (a - 1) * c - s);
    }

    void highShelf (double hz, double rate, double db)
    {
        const auto [c, alpha] = prepare (hz, rate, butterworth);
        const auto a = std::pow (10.0, db / 40.0), s = 2 * std::sqrt (a) * alpha;
        set (a * ((a + 1) + (a - 1) * c + s), -2 * a * ((a - 1) + (a + 1) * c), a * ((a + 1) + (a - 1) * c - s),
             (a + 1) - (a - 1) * c + s, 2 * ((a - 1) - (a + 1) * c), (a + 1) - (a - 1) * c - s);
    }

    void reset() { z1 = z2 = 0.0; }

    float process (float input)
    {
        const double x = input;
        const auto y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return static_cast<float> (y);
    }

private:
    static std::array<double, 2> prepare (double hz, double rate, double q)
    {
        const auto w = 2.0 * pi * std::min (hz, 0.45 * rate) / rate;
        return { std::cos (w), std::sin (w) / (2.0 * q) };
    }

    void set (double nb0, double nb1, double nb2, double na0, double na1, double na2)
    {
        b0 = nb0 / na0; b1 = nb1 / na0; b2 = nb2 / na0;
        a1 = na1 / na0; a2 = na2 / na0;
    }

    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0; // double, as low cutoffs at high rates need it
};

/** A gentle 6 dB per octave filter. */
class OnePole
{
public:
    void set (double hz, double rate) { a = static_cast<float> (1.0 - std::exp (-2.0 * pi * hz / rate)); }
    void reset()                      { z = 0.0f; }
    float lowPass (float x)           { return z += a * (x - z); }
    float highPass (float x)          { return x - lowPass (x); }

private:
    float a = 1.0f, z = 0.0f;
};

/** Doubles or halves the sample rate with a linear-phase half-band filter. Taps must be 4n + 3. */
template <int Taps>
class HalfBand
{
    static_assert (Taps % 4 == 3);
    static constexpr int side = (Taps + 1) / 2, centre = (Taps - 1) / 4;

public:
    HalfBand()
    {
        const auto bessel = [] (double x)
        {
            double sum = 1.0, term = 1.0;
            for (int k = 1; k < 30; ++k)
                sum += term *= (x / (2.0 * k)) * (x / (2.0 * k));
            return sum;
        };

        double total = 0.0;
        for (int j = 0; j < side; ++j)
        {
            const auto n = 2.0 * j - (Taps - 1) / 2;
            const auto r = 2.0 * n / (Taps - 1);
            const auto h = std::sin (pi * n / 2.0) / (pi * n) * bessel (8.0 * std::sqrt (std::max (0.0, 1.0 - r * r))) / bessel (8.0);
            taps[static_cast<std::size_t> (j)] = static_cast<float> (h);
            total += h;
        }
        for (auto& h : taps)
            h = static_cast<float> (h * 0.5 / total);
    }

    void reset()
    {
        even.fill (0.0f);
        odd.fill (0.0f);
    }

    void up (float x, float& first, float& second)
    {
        push (even, x);
        first = 2.0f * sum (even);
        second = at (even, centre);
    }

    float down (float first, float second)
    {
        push (even, first);
        const auto y = sum (even) + 0.5f * at (odd, centre);
        push (odd, second); // after reading, which makes the centre tap one step older
        return y;
    }

private:
    // Written twice, so that the most recent samples are always contiguous.
    using History = std::array<float, 2 * static_cast<std::size_t> (side)>;

    void push (History& h, float x)
    {
        if (&h == &even)
            position = position == 0 ? side - 1 : position - 1;
        h[static_cast<std::size_t> (position)] = h[static_cast<std::size_t> (position + side)] = x;
    }

    float at (const History& h, int age) const
    {
        // The odd history is read before this step's sample is pushed, so everything in it is one slot behind.
        return h[static_cast<std::size_t> (position + age + (&h == &odd ? 1 : 0))];
    }

    float sum (const History& h) const
    {
        float total = 0.0f;
        for (int j = 0; j < side; ++j)
            total += taps[static_cast<std::size_t> (j)] * h[static_cast<std::size_t> (position + j)];
        return total;
    }

    std::array<float, static_cast<std::size_t> (side)> taps {};
    History even {}, odd {};
    int position = 0;
};

/** Runs a distortion at four times the sample rate, to keep its harmonics from folding back as harsh tones. */
class Oversampler
{
public:
    void reset()
    {
        up1.reset(); up2.reset(); down1.reset(); down2.reset();
    }

    template <typename Function>
    float process (float x, Function&& function)
    {
        float a[2], b[4];
        up1.up (x, a[0], a[1]);
        up2.up (a[0], b[0], b[1]);
        up2.up (a[1], b[2], b[3]);
        for (auto& s : b)
            s = function (s);
        a[0] = down2.down (b[0], b[1]);
        a[1] = down2.down (b[2], b[3]);
        return down1.down (a[0], a[1]);
    }

private:
    HalfBand<63> up1, down1;
    HalfBand<23> up2, down2;
};
} // namespace rack
