#pragma once

#include "Modulation.h"

#include <complex>
#include <cstdint>
#include <utility>

namespace rack
{
/** Holds the sound of the moment for as long as you like, to play over.

    It takes the spectrum of the last third of a second and keeps resynthesising it with
    random phases, so it hums on evenly instead of looping. The work is spread out over many
    samples, since doing it at once would take longer than a small audio buffer lasts.

    More sounds can be layered on top, each held just the same.
*/
class Freeze
{
public:
    Freeze() = default;
    virtual ~Freeze() = default;

    void prepare (double rate)
    {
        size = 2;
        while (static_cast<double> (size) < 0.3 * rate)
            size *= 2;
        history.assign (size, 0.0f);
        window.resize (size);
        for (std::size_t i = 0; i < size; ++i)
            window[i] = static_cast<float> (0.5 - 0.5 * std::cos (2.0 * pi * static_cast<double> (i) / static_cast<double> (size)));
        twiddles.resize (size / 2);
        for (std::size_t i = 0; i < size / 2; ++i)
            twiddles[i] = std::polar (1.0f, static_cast<float> (-2.0 * pi * static_cast<double> (i) / static_cast<double> (size)));
        work.resize (size);
        snapshot.assign (size, 0.0f);
        reversed.assign (size, 0);
        for (std::size_t i = 1; i < size; ++i)
            reversed[i] = (reversed[i / 2] / 2) | ((i & 1) != 0 ? size / 2 : 0);
        magnitudes.assign (size / 2 + 1, 0.0f);
        layer = magnitudes;
        output.assign (size, {});
        lowestBin = static_cast<std::size_t> (30.0 * static_cast<double> (size) / rate) + 1;
        reset();
    }

    void reset()
    {
        std::fill (output.begin(), output.end(), Stereo {});
        position = untilGrain = 0;
        task = Task::nothing;
        capturing = waiting = grainReady = false;
        numLayers = 0;
    }

    /** Always call this, so that there's something to freeze. */
    void listen (float x)
    {
        history[written] = x;
        written = (written + 1) & (size - 1);
    }

    /** Takes the current sound. It starts to be heard within a tenth of a second. */
    void capture()
    {
        takeSnapshot();
        std::fill (magnitudes.begin(), magnitudes.end(), 0.0f);
        numLayers = 0;
        loudestLayer = 0.0f;
        waiting = grainReady = false;
        capturing = true;
        starting();
        begin (Task::load);
    }

    /** Puts the current sound on top of what's held. A second one within about 0.2 seconds is ignored. */
    void add()
    {
        if (capturing || waiting)
            return;
        takeSnapshot();
        waiting = true; // until there's time for it between two grains, so that the held sound doesn't falter
    }

    int layers() const { return numLayers; }

    Stereo process()
    {
        if (++pause >= 32)
        {
            pause = 0;
            workABit();
        }

        if (untilGrain > 0)
            --untilGrain;
        if (untilGrain == 0 && grainReady)
        {
            for (std::size_t i = 0; i < size; ++i)
            {
                auto& o = output[(position + i) & (size - 1)];
                o.left += window[i] * work[i].real();
                o.right += window[i] * work[i].imag();
            }
            grainReady = false;
            untilGrain = size / 4;
            capturing = std::exchange (waiting, false);
            begin (capturing ? Task::load : nextTask());
        }

        const auto out = output[position];
        output[position] = {};
        position = (position + 1) & (size - 1);
        return out;
    }

protected:
    enum class Task { nothing, load, combine, spectrum, shuffle, butterflies, measure };

    std::size_t numBins() const { return size / 2 + 1; }
    bool isIdle() const { return task == Task::nothing && ! grainReady; }

    // What sets the super freeze apart.
    virtual void starting() {}
    virtual Task nextTask() { return Task::spectrum; }
    virtual float combined (std::size_t bin) const { return magnitudes[bin]; }

    /** Takes the layer that was just measured, unless it's silent. */
    virtual void keepLayer (float scale, float energy)
    {
        loudestLayer = std::max (loudestLayer, energy);
        float sum = 0.0f;
        for (std::size_t i = 0; i < magnitudes.size(); ++i)
        {
            magnitudes[i] = std::sqrt (magnitudes[i] * magnitudes[i] + scale * scale * layer[i] * layer[i]);
            sum += magnitudes[i] * magnitudes[i];
        }

        // However many there are, they never get more than 6 dB louder than the loudest one alone.
        if (sum > 4.0f * loudestLayer)
            for (auto& m : magnitudes)
                m *= std::sqrt (4.0f * loudestLayer / sum);
        ++numLayers;
    }

    std::vector<float> layer; // the spectrum of the latest one

private:
    void takeSnapshot()
    {
        std::copy (history.begin() + static_cast<std::ptrdiff_t> (written), history.end(), snapshot.begin());
        std::copy (history.begin(), history.begin() + static_cast<std::ptrdiff_t> (written),
                   snapshot.begin() + static_cast<std::ptrdiff_t> (size - written));
        power = 0.0f;
    }

    void begin (Task t)
    {
        task = t;
        index = 0;
        half = 1;
    }

    void workABit()
    {
        constexpr std::size_t budget = 32 * 96;
        std::size_t done = 0;
        while (done < budget && task != Task::nothing)
        {
            const auto total = task == Task::load || task == Task::shuffle ? size : task == Task::measure || task == Task::combine ? size / 2 + 1 : size / 2;
            const auto end = std::min (total, index + budget - done);
            done += end - index + 1;
            for (; index < end; ++index)
                workOn (index);
            if (index == total)
                finishTask();
        }
    }

    void workOn (std::size_t i)
    {
        switch (task)
        {
            case Task::load:
                power += snapshot[i] * snapshot[i];
                work[i] = snapshot[i] * window[i];
                break;

            case Task::combine:
                magnitudes[i] = combined (i);
                break;

            case Task::spectrum:
                // Two real signals fit in one complex transform: left in the real part, right in the imaginary.
                if (i == 0)
                {
                    work[0] = work[size / 2] = {};
                }
                else
                {
                    const auto l = magnitudes[i] * randomPhase(), r = magnitudes[i] * randomPhase();
                    work[i] = { l.real() - r.imag(), l.imag() + r.real() };
                    work[size - i] = { l.real() + r.imag(), r.real() - l.imag() };
                }
                break;

            // An FFT. Scaling and direction don't matter here.
            case Task::shuffle:
                if (i < reversed[i])
                    std::swap (work[i], work[reversed[i]]);
                break;

            case Task::butterflies:
            {
                const auto k = i & (half - 1);
                const auto first = 2 * (i - k) + k;
                const auto w = twiddles[k * (size / (2 * half))], a = work[first], b = work[first + half];
                const std::complex<float> t { b.real() * w.real() - b.imag() * w.imag(), b.real() * w.imag() + b.imag() * w.real() };
                work[first] = a + t;
                work[first + half] = a - t;
                break;
            }

            case Task::measure:
                layer[i] = i < lowestBin ? 0.0f : std::sqrt (work[i].real() * work[i].real() + work[i].imag() * work[i].imag());
                break;

            case Task::nothing:
                break;
        }
    }

    void finishTask()
    {
        switch (task)
        {
            case Task::combine:
                begin (Task::spectrum);
                break;

            case Task::load:
            case Task::spectrum:
                begin (Task::shuffle);
                break;

            case Task::shuffle:
                begin (Task::butterflies);
                break;

            case Task::butterflies:
                index = 0;
                half *= 2;
                if (half < size)
                    break;
                if (capturing)
                {
                    begin (Task::measure);
                }
                else
                {
                    grainReady = true;
                    task = Task::nothing;
                }
                break;

            case Task::measure:
            {
                // Match the loudness of what was played. Four overlapping windows add up to 1.5 in power.
                float total = 0.0f;
                for (auto m : layer)
                    total += m * m;
                const auto wanted = std::sqrt (power / static_cast<float> (size)), made = std::sqrt (2.0f * total * 1.5f);
                const auto scale = made > 0.0f ? wanted / made : 0.0f;
                if (wanted > 1.0e-4f) // silence isn't a layer
                    keepLayer (scale, total * scale * scale);
                capturing = false;
                begin (nextTask());
                break;
            }

            case Task::nothing:
                break;
        }
    }

    std::complex<float> randomPhase()
    {
        random = random * 1664525u + 1013904223u;
        return twiddles[(random >> 12) & (size / 2 - 1)] * ((random >> 30) & 1u ? 1.0f : -1.0f);
    }

    std::size_t size = 2, written = 0, position = 0, untilGrain = 0, lowestBin = 1;
    std::size_t index = 0, half = 1;
    int pause = 0;
    Task task = Task::nothing;
    bool capturing = false, waiting = false, grainReady = false;
    int numLayers = 0;
    float power = 0.0f, loudestLayer = 0.0f;
    std::vector<std::size_t> reversed;
    std::vector<float> history { 0.0f, 0.0f }, window, magnitudes, snapshot;
    std::vector<std::complex<float>> twiddles, work;
    std::vector<Stereo> output;
    std::uint32_t random = 1;
};
} // namespace rack
