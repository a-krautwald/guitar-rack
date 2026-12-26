#include "dsp/Engine.h"
#include "dsp/Tuner.h"

#include <cstdio>
#include <memory>
#include <random>
#include <vector>

namespace
{
int failures = 0;

void check (bool ok, const char* what, double detail = 0.0)
{
    if (! ok)
    {
        ++failures;
        std::printf ("FAIL %s (%g)\n", what, detail);
    }
}

/** A plucked string: decaying, with a strong second harmonic as a neck pickup gives, plus noise. */
std::vector<float> pluck (double hz, double rate, double seconds, float level = 0.2f)
{
    std::mt19937 random (1);
    std::normal_distribution<float> noise (0.0f, 0.0005f);
    std::vector<float> out (static_cast<std::size_t> (rate * seconds));
    const double harmonics[] = { 0.6, 1.0, 0.5, 0.35, 0.2, 0.15, 0.1, 0.05 };
    for (std::size_t i = 0; i < out.size(); ++i)
    {
        const auto t = static_cast<double> (i) / rate;
        double x = 0.0;
        for (int h = 0; h < 8; ++h)
            if (hz * (h + 1) < rate / 2)
                x += harmonics[h] * std::exp (-t * (0.5 + 0.4 * h)) * std::sin (6.283185307179586 * hz * (h + 1) * t + h);
        out[i] = level * static_cast<float> (x) + noise (random);
    }
    return out;
}

void testTuner()
{
    double worst = 0.0;
    for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
        // Drop A to the 12th fret of the high E, with the standard tuning strings.
        for (double hz : { 55.0, 61.735, 73.416, 82.407, 110.0, 146.832, 195.998, 246.942, 329.628, 659.255 })
            for (double detune : { -30.0, -3.0, 0.0, 3.0, 30.0 })
            {
                rack::Tuner tuner;
                tuner.prepare (rate);
                const auto played = hz * std::exp2 (detune / 1200.0);
                for (auto x : pluck (played, rate, 0.4))
                    tuner.push (x);
                const auto r = tuner.analyse();
                check (r.has_value(), "tuner finds a note", hz);
                if (! r)
                    continue;
                const auto error = std::abs (1200.0 * std::log2 (r->hz / played));
                worst = std::max (worst, error);
                check (error < 1.0, "tuner within 1 cent", error);
            }
    std::printf ("tuner: worst error %.3f cents\n", worst);

    const auto e = rack::Tuner::describe (82.407f, 440.0f);
    check (e.midiNote == 40 && std::abs (e.cents) < 0.1f, "82.4 Hz is E2", e.cents);

    rack::Tuner tuner;
    tuner.prepare (48000.0);
    for (int i = 0; i < 48000; ++i)
        tuner.push (0.0f);
    check (! tuner.analyse(), "tuner ignores silence");

    std::mt19937 random (2);
    std::normal_distribution<float> noise (0.0f, 0.05f);
    for (int i = 0; i < 48000; ++i)
        tuner.push (noise (random));
    check (! tuner.analyse(), "tuner ignores hiss");
}

void testGate()
{
    rack::NoiseGate gate;
    gate.prepare (48000.0);
    gate.setThreshold (-50.0f);

    std::mt19937 random (3);
    std::normal_distribution<float> noise (0.0f, 0.0005f); // about -66 dBFS
    float loudest = 0.0f;
    for (int i = 0; i < 48000; ++i)
        loudest = std::max (loudest, std::abs (gate.process (noise (random))));
    check (loudest < 1.0e-6f, "gate silences hiss", loudest);

    // A low A left to ring: it must open once, close once, and not chatter in between.
    int changes = 0;
    bool was = gate.isOpen();
    float worst = 0.0f;
    const auto note = pluck (55.0, 48000.0, 15.0);
    for (std::size_t i = 0; i < note.size(); ++i)
    {
        const auto y = gate.process (note[i]);
        if (gate.isOpen() != was)
        {
            was = ! was;
            ++changes;
        }
        if (i > 1000 && i < 48000)
            worst = std::max (worst, std::abs (y - note[i]));
    }
    check (changes == 2, "gate opens and closes once over a decaying note", changes);
    check (worst < 1.0e-3f, "open gate leaves the note alone", worst);
}

void testEngine()
{
    const auto engine = std::make_unique<rack::Engine>();
    engine->prepare (48000.0);
    engine->outputDb = 0.0f;
    engine->gateOn = false;

    auto note = pluck (110.0, 48000.0, 1.0);
    std::vector<float> left (note.size()), right (note.size());
    const auto run = [&] { engine->process (note.data(), left.data(), right.data(), static_cast<int> (note.size())); };

    run();
    float worst = 0.0f;
    for (std::size_t i = 24000; i < note.size(); ++i)
        worst = std::max (worst, std::abs (left[i] - note[i]));
    check (worst < 1.0e-4f, "clean path is transparent at 0 dB", worst);
    check (left == right, "mono goes to both speakers");

    engine->tunerOn = true;
    run();
    check (std::abs (left.back()) < 1.0e-6f, "tuner pedal silences the output", left.back());
    engine->tunerOn = false;

    engine->inputTrimDb = 24.0f;
    engine->outputDb = 12.0f;
    note[100] = std::nanf ("");
    run();
    float loudest = 0.0f;
    bool finite = true;
    for (auto y : left)
    {
        finite = finite && std::isfinite (y);
        loudest = std::max (loudest, std::abs (y));
    }
    check (finite, "a bad input sample doesn't spread");
    check (loudest <= 1.0f, "output never exceeds full scale", loudest);
}
} // namespace

int main()
{
    testTuner();
    testGate();
    testEngine();
    std::printf (failures == 0 ? "all passed\n" : "%d failed\n", failures);
    return failures == 0 ? 0 : 1;
}
