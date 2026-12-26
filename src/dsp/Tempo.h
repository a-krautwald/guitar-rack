#pragma once

#include "Parameter.h"

#include <array>
#include <cmath>

namespace rack
{
/** The master tempo, as the audio thread sees it at one moment. */
struct Tempo
{
    float beatSeconds = 0.75f;
    int beatsPerBar = 4;
    double beat = 0.0; // since the first beat of the first bar
};

/** A length of time counted in beats or bars. */
struct Division
{
    const char* name;
    float beats, bars;

    float beatsIn (int beatsPerBar) const { return beats + bars * static_cast<float> (beatsPerBar); }
};

/** T is a triplet, and a dot makes it half as long again. The numbers are used in saved settings, so only add to the end. */
constexpr std::array<Division, 13> divisions { { { "1/16", 0.25f, 0 }, { "1/8T", 1.0f / 3.0f, 0 }, { "1/8", 0.5f, 0 }, { "1/4T", 2.0f / 3.0f, 0 },
                                                 { "1/8.", 0.75f, 0 }, { "1/4", 1, 0 }, { "1/4.", 1.5f, 0 }, { "1/2", 2, 0 },
                                                 { "1 bar", 0, 1 }, { "2 bars", 0, 2 }, { "4 bars", 0, 4 }, { "8 bars", 0, 8 }, { "16 bars", 0, 16 } } };
enum : int { sixteenth = 0, eighth = 2, quarter = 5, half = 7, oneBar = 8, twoBars = 9, fourBars = 10, eightBars = 11, sixteenBars = 12 };

/** Lets a knob that sets a time follow the tempo instead. */
struct Timing
{
    enum class Kind { milliseconds, seconds, speed };

    Timing (Parameter& p, Kind k, const char* syncId, const char* divisionId, int shortest, int longest, int usual)
        : parameter (p), kind (k), synced (syncId, false),
          division (divisionId, p.name, "", static_cast<float> (shortest), static_cast<float> (longest), static_cast<float> (usual),
                    { "1/16", "1/8T", "1/8", "1/4T", "1/8.", "1/4", "1/4.", "1/2", "1 bar", "2 bars", "4 bars", "8 bars", "16 bars" })
    {
        p.timing = this;
    }

    /** From slow to fast on a speed knob, in cycles a second. */
    static float speedToHz (float knob) { return 0.05f * std::pow (160.0f, 0.1f * knob); }

    float beats (int beatsPerBar) const { return divisions[static_cast<std::size_t> (std::lround (division.load()))].beatsIn (beatsPerBar); }

    /** What the knob itself says. For a speed, the length of a cycle. */
    float freeSeconds() const
    {
        const auto v = parameter.load();
        return kind == Kind::milliseconds ? 0.001f * v : kind == Kind::seconds ? v : 1.0f / speedToHz (v);
    }

    float seconds (const Tempo& t) const { return synced.load() ? beats (t.beatsPerBar) * t.beatSeconds : freeSeconds(); }

    /** Starts at the division closest to where the knob is, and comes back to one that was picked before as long as the knob
        hasn't moved. Letting go of the tempo goes back to what the knob said. Not for the audio thread. */
    void follow (bool shouldFollow, const Tempo& t)
    {
        if (shouldFollow && ! synced.load() && std::abs (matched - parameter.load()) > 1.0e-6f)
        {
            matched = parameter.load();
            const auto ratio = [&] (float d) { return std::abs (std::log (divisions[static_cast<std::size_t> (d)].beatsIn (t.beatsPerBar) * t.beatSeconds / std::max (0.001f, freeSeconds()))); };
            auto best = division.min;
            for (auto d = division.min; d <= division.max; d += 1.0f)
                if (ratio (d) < ratio (best))
                    best = d;
            division = best;
        }
        synced = shouldFollow;
    }

    Parameter& parameter;
    const Kind kind;
    Switch synced;
    Parameter division;

private:
    float matched = -1.0e9f;
};
} // namespace rack
