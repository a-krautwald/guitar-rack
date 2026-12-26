#pragma once

#include "Freeze.h"

namespace rack
{
/** Freezes a new layer with every press of its trigger. Each holds for a while, then fades out by itself. */
class SuperFreeze final : public Freeze
{
public:
    static constexpr int mostLayers = 8;

    void prepare (double newRate)
    {
        rate = newRate;
        Freeze::prepare (rate);
        for (auto& h : held)
            h.power.assign (numBins(), 0.0f);
        clear();
        reset();
    }

    /** Also changes the layers that are already sounding, so turning hold down lets go of the older ones. */
    void set (float holdSeconds, float fadeSeconds)
    {
        hold = holdSeconds;
        fade = std::max (0.1f, fadeSeconds);
    }

    /** Pressing again within about 0.2 seconds does nothing. With every layer in use, the oldest makes way. */
    void trigger()
    {
        if (isIdle())
            capture();
        else
            add();
    }

    /** Lets everything go in half a second. */
    void release()
    {
        for (auto& h : held)
            if (h.alive && ! h.released)
            {
                h.released = true;
                h.releasedAt = clock;
            }
    }

    int layers() const { return static_cast<int> (std::count_if (held.begin(), held.end(), [] (const Held& h) { return h.alive; })); }
    /** How long one of them still has, or nothing for an unused place. */
    struct Left
    {
        float hold = 0.0f, fade = 0.0f;
    };
    Left left (std::size_t place) const
    {
        const auto& h = held[place];
        if (! h.alive)
            return {};
        if (h.released)
            return { 0.0f, std::max (0.0f, 0.5f - seconds (h.releasedAt)) };
        const auto age = seconds (h.born);
        return { std::max (0.0f, hold - age), std::clamp (hold + fade - age, 0.0f, fade) };
    }

    bool isActive() const { return draining > 0; }

    Stereo process()
    {
        ++clock;
        draining = isIdle() ? draining - 1 : static_cast<int> (numBins()) * 2;
        return Freeze::process();
    }

private:
    struct Held
    {
        std::vector<float> power; // of each frequency
        float energy = 0.0f, gain = 0.0f;
        std::uint64_t born = 0, releasedAt = 0;
        bool alive = false, released = false;
    };

    void clear()
    {
        for (auto& h : held)
            h.alive = false;
        draining = 0;
    }

    float seconds (std::uint64_t since) const { return static_cast<float> (static_cast<double> (clock - since) / rate); }

    float gainOf (const Held& h) const
    {
        const auto left = std::clamp (1.0f - (seconds (h.born) - hold) / fade, 0.0f, 1.0f);
        const auto letGo = h.released ? std::max (0.0f, 1.0f - 2.0f * seconds (h.releasedAt)) : 1.0f;
        return left * left * letGo; // falls quickly at first and then lingers, as a string does
    }

    void starting() override { draining = 1; }

    void keepLayer (float scale, float energy) override
    {
        auto place = std::find_if (held.begin(), held.end(), [] (const Held& h) { return ! h.alive; });
        if (place == held.end())
            place = std::min_element (held.begin(), held.end(), [] (const Held& a, const Held& b) { return a.born < b.born; });

        for (std::size_t i = 0; i < place->power.size(); ++i)
            place->power[i] = scale * scale * layer[i] * layer[i];
        place->energy = energy;
        place->born = clock;
        place->alive = true;
        place->released = false;
    }

    /** Works out how loud each layer is in the next grain, a tenth of a second long. */
    Task nextTask() override
    {
        auto loudest = 0.0f, sum = 0.0f;
        auto any = false;
        for (auto& h : held)
        {
            h.gain = h.alive ? gainOf (h) : 0.0f;
            h.alive = h.gain > 0.001f;
            any = any || h.alive;
            const auto energy = h.alive ? h.gain * h.gain * h.energy : 0.0f;
            loudest = std::max (loudest, energy);
            sum += energy;
        }
        total = sum > 4.0f * loudest ? std::sqrt (4.0f * loudest / sum) : 1.0f; // as in a plain freeze
        return any ? Task::combine : Task::nothing;
    }

    float combined (std::size_t bin) const override
    {
        auto sum = 0.0f;
        for (const auto& h : held)
            if (h.alive)
                sum += h.gain * h.gain * h.power[bin];
        return total * std::sqrt (sum);
    }

    std::array<Held, mostLayers> held;
    double rate = 44100.0;
    float hold = 8.0f, fade = 4.0f, total = 1.0f;
    std::uint64_t clock = 0;
    int draining = 0; // samples until the last grain has rung out
};
} // namespace rack
