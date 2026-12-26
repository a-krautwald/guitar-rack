#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <optional>
#include <vector>

namespace rack
{
struct TunerReading
{
    float hz = 0.0f;
    int midiNote = 0;
    float cents = 0.0f; // -50 to +50 from midiNote
};

/** Pitch detector for a single string, using the YIN algorithm.

    A coarse search runs on a decimated signal, then the period is refined at the
    full sample rate. Runs on the UI thread; feed it from the audio thread's queue.
*/
class Tuner
{
public:
    static constexpr float lowestHz = 28.0f;
    static constexpr float highestHz = 1200.0f;

    void prepare (double newSampleRate)
    {
        sampleRate = newSampleRate;
        decimation = std::max (1, static_cast<int> (std::lround (sampleRate / 12000.0)));
        maxLag = static_cast<int> (sampleRate / lowestHz);
        window = static_cast<int> (0.05 * sampleRate);
        history.assign (static_cast<std::size_t> (window + maxLag + 2 * decimation + 2), 0.0f);
        linear.resize (history.size());
        writePosition = 0;

        for (auto& f : filters)
            f.setLowPass (2500.0, sampleRate);
    }

    void push (float x)
    {
        for (auto& f : filters)
            x = f.process (x);

        history[writePosition] = x;
        writePosition = (writePosition + 1) % history.size();
    }

    /** Returns nothing when there's no clear single note. */
    std::optional<TunerReading> analyse (float referenceHz = 440.0f)
    {
        std::rotate_copy (history.begin(), history.begin() + static_cast<std::ptrdiff_t> (writePosition),
                          history.end(), linear.begin());

        float energy = 0.0f;
        for (auto x : linear)
            energy += x * x;
        if (energy / static_cast<float> (linear.size()) < 1.0e-7f) // -70 dBFS
            return {};

        const auto coarse = findCoarsePeriod();
        if (! coarse)
            return {};

        const auto period = refinePeriod (*coarse * decimation);
        const auto hz = static_cast<float> (sampleRate / period);
        if (hz < lowestHz || hz > highestHz)
            return {};

        return describe (hz, referenceHz);
    }

    static TunerReading describe (float hz, float referenceHz)
    {
        const auto note = 69.0f + 12.0f * std::log2 (hz / referenceHz);
        const auto nearest = std::round (note);
        return { hz, static_cast<int> (nearest), 100.0f * (note - nearest) };
    }

private:
    struct Biquad
    {
        void setLowPass (double cutoff, double rate)
        {
            const auto w = 2.0 * 3.14159265358979323846 * cutoff / rate;
            const auto alpha = std::sin (w) / (2.0 * 0.70710678);
            const auto a0 = 1.0 + alpha;
            b0 = static_cast<float> ((1.0 - std::cos (w)) / 2.0 / a0);
            a1 = static_cast<float> (-2.0 * std::cos (w) / a0);
            a2 = static_cast<float> ((1.0 - alpha) / a0);
            z1 = z2 = 0.0f;
        }

        float process (float x)
        {
            const auto y = b0 * x + z1;
            z1 = 2.0f * b0 * x - a1 * y + z2;
            z2 = b0 * x - a2 * y;
            return y;
        }

        float b0 = 1.0f, a1 = 0.0f, a2 = 0.0f, z1 = 0.0f, z2 = 0.0f;
    };

    float difference (int lag, int step) const
    {
        float sum = 0.0f;
        for (int i = 0; i < window; i += step)
        {
            const auto d = linear[static_cast<std::size_t> (i)] - linear[static_cast<std::size_t> (i + lag)];
            sum += d * d;
        }
        return sum;
    }

    std::optional<int> findCoarsePeriod()
    {
        const auto lags = maxLag / decimation;
        const auto firstLag = std::max (2, static_cast<int> (sampleRate / highestHz) / decimation);
        normalised.assign (static_cast<std::size_t> (lags + 1), 1.0f);

        float running = 0.0f;
        for (int lag = 1; lag <= lags; ++lag)
        {
            const auto d = difference (lag * decimation, decimation);
            running += d;
            normalised[static_cast<std::size_t> (lag)] = running > 0.0f ? d * static_cast<float> (lag) / running : 1.0f;
        }

        for (int lag = firstLag; lag < lags; ++lag)
        {
            const auto at = [this] (int i) { return normalised[static_cast<std::size_t> (i)]; };
            if (at (lag) < 0.15f)
            {
                while (lag + 1 < lags && at (lag + 1) < at (lag))
                    ++lag;
                return lag;
            }
        }
        return {};
    }

    double refinePeriod (int centre) const
    {
        const auto first = std::max (2, centre - decimation - 1);
        const auto last = std::min (maxLag + decimation, centre + decimation + 1);
        auto best = first;
        auto bestValue = std::numeric_limits<float>::max();

        for (int lag = first; lag <= last; ++lag)
        {
            const auto d = difference (lag, 1);
            if (d < bestValue)
            {
                bestValue = d;
                best = lag;
            }
        }

        const auto before = static_cast<double> (difference (best - 1, 1));
        const auto after = static_cast<double> (difference (best + 1, 1));
        const auto curvature = before - 2.0 * static_cast<double> (bestValue) + after;
        const auto offset = curvature > 0.0 ? 0.5 * (before - after) / curvature : 0.0;
        return best + std::clamp (offset, -1.0, 1.0);
    }

    double sampleRate = 48000.0;
    int decimation = 4, maxLag = 0, window = 0;
    std::array<Biquad, 2> filters;
    std::vector<float> history, linear, normalised;
    std::size_t writePosition = 0;
};
} // namespace rack
