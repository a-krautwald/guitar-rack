#include "dsp/Engine.h"
#include "dsp/Tuner.h"

#include <cstdio>
#include <functional>
#include <memory>
#include <random>
#include <set>
#include <string>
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

std::vector<float> sine (double hz, double rate, double seconds, double level)
{
    std::vector<float> out (static_cast<std::size_t> (rate * seconds));
    for (std::size_t i = 0; i < out.size(); ++i)
        out[i] = static_cast<float> (level * std::sin (2.0 * rack::pi * hz * static_cast<double> (i) / rate));
    return out;
}

/** The level of one frequency in the last half of a signal. */
double levelAt (const std::vector<float>& y, double hz, double rate)
{
    double re = 0.0, im = 0.0, total = 0.0;
    const auto start = y.size() / 2;
    for (std::size_t i = start; i < y.size(); ++i)
    {
        const auto window = 0.5 - 0.5 * std::cos (2.0 * rack::pi * static_cast<double> (i - start) / static_cast<double> (y.size() - start));
        const auto angle = 2.0 * rack::pi * hz * static_cast<double> (i) / rate;
        re += window * static_cast<double> (y[i]) * std::cos (angle);
        im += window * static_cast<double> (y[i]) * std::sin (angle);
        total += window;
    }
    return 2.0 * std::sqrt (re * re + im * im) / total;
}

void testHissFilter()
{
    const auto highs = [] (const std::vector<float>& x, std::size_t from, std::size_t to)
    {
        rack::Biquad first, second;
        first.highPass (2500.0, 44100.0);
        second.highPass (2500.0, 44100.0);
        double sum = 0.0;
        for (std::size_t i = from - 4410; i < to; ++i) // the filters settle first
        {
            const auto high = second.process (first.process (x[i]));
            if (i >= from)
                sum += high * high;
        }
        return std::sqrt (sum / static_cast<double> (to - from));
    };

    // Two seconds of rest, then a low note without highs, then a bright pick. Hiss and buzz throughout.
    rack::HissFilter filter;
    filter.prepare (44100.0);
    std::mt19937 random (1);
    std::normal_distribution<float> hiss (0.0f, 6.0e-5f);
    std::vector<float> x, y;
    for (int i = 0; i < 6 * 44100; ++i)
    {
        const auto t = i / 44100.0;
        auto s = hiss (random) + 3.0e-5f * static_cast<float> (std::sin (2.0 * rack::pi * 3050.0 * t));
        if (t >= 2.0)
            s += 0.02f * static_cast<float> (std::sin (2.0 * rack::pi * 82.41 * t));
        if (t >= 5.0)
            s += 0.01f * static_cast<float> (std::sin (2.0 * rack::pi * 3000.0 * t) * std::exp (5.0 - t));
        x.push_back (s);
        y.push_back (filter.process (s, t < 2.0));
    }
    const auto left = highs (y, 132300, 220000) / highs (x, 132300, 220000);
    check (left < 0.1, "buzz goes while a note rings out", left);
    const auto low = levelAt ({ y.begin() + 132300, y.begin() + 220500 }, 82.41, 44100.0);
    check (std::abs (low - 0.02) < 0.001, "the note itself stays", low);
    const auto pick = highs (y, 220500, 222700) / highs (x, 220500, 222700);
    check (pick > 0.85, "a new pick is bright at once", pick);
}

void testOversampler()
{
    for (double hz : { 100.0, 5000.0, 15000.0 })
    {
        rack::Oversampler o;
        auto x = sine (hz, 48000.0, 0.5, 0.5);
        for (auto& s : x)
            s = o.process (s, [] (float v) { return v; });
        check (std::abs (levelAt (x, hz, 48000.0) - 0.5) < 0.005, "oversampling is flat", hz);
    }

    // Hard clipping of a high note: folded-back tones must be far below the note itself.
    rack::Oversampler o;
    auto x = sine (2500.0, 48000.0, 0.5, 1.0);
    for (auto& s : x)
        s = o.process (s, [] (float v) { return std::tanh (20.0f * v); });
    double worst = 0.0;
    for (double hz = 500.0; hz < 15000.0; hz += 250.0)
        if (std::fmod (hz, 2500.0) != 0.0)
            worst = std::max (worst, levelAt (x, hz, 48000.0));
    check (worst < 0.003 * levelAt (x, 2500.0, 48000.0), "distortion doesn't fold back", worst);
}

void testOctave()
{
    for (double rate : { 44100.0, 96000.0 })
    {
        double lowest = 10.0, highest = 0.0;
        for (double hz = 82.41; hz < 450.0; hz *= 1.06) // higher notes fade out on purpose
        {
            rack::Octave octave;
            octave.prepare (rate);
            octave.set (0.0f, 1.0f);
            auto x = sine (hz, rate, 0.8, 0.2);
            for (auto& s : x)
                s = octave.process (s);
            const auto level = levelAt (x, hz / 2.0, rate) / 0.2;
            lowest = std::min (lowest, level);
            highest = std::max (highest, level);
            check (levelAt (x, hz, rate) < 0.05 * 0.2, "no trace of the original note", hz);
        }
        check (lowest > 0.85 && highest < 1.15, "every note comes out as loud an octave down", lowest);
    }

    // An E5 power chord: each of its notes needs its own octave.
    rack::Octave octave;
    octave.prepare (44100.0);
    octave.set (0.0f, 1.0f);
    const auto e2 = sine (82.41, 44100.0, 1.5, 0.1), b2 = sine (123.47, 44100.0, 1.5, 0.1), e3 = sine (164.81, 44100.0, 1.5, 0.1);
    std::vector<float> y (e2.size());
    for (std::size_t i = 0; i < y.size(); ++i)
        y[i] = octave.process (e2[i] + b2[i] + e3[i]);
    for (double hz : { 41.205, 61.735, 82.405 })
        check (levelAt (y, hz, 44100.0) > 0.05, "a power chord keeps all its notes", hz);
}

/** Two of each pedal, and the amp. */
rack::Engine::Items everything()
{
    rack::Engine::Items items;
    for (auto unit : rack::Engine::usualOrder)
        for (int copy = 0; copy < rack::Engine::copiesOf (unit); ++copy)
            items.emplace_back (unit, copy);
    return items;
}

void testPedals()
{
    // Any setting of any pedal must stay finite and in range, and footswitches must not click.
    const auto engine = std::make_unique<rack::Engine>();
    engine->prepare (44100.0);
    engine->outputDb = 0.0f;
    engine->setBoard (everything());
    const auto note = pluck (82.41, 44100.0, 1.0);
    std::vector<float> y (note.size());
    std::mt19937 random (4);
    for (int round = 0; round < 40; ++round)
    {
        for (auto* p : engine->parameters)
            if (p != &engine->outputDb)
                *p = p->min + (p->max - p->min) * static_cast<float> (random() % 5) / 4.0f;
        for (auto* s : engine->switches)
            *s = random() % 2 == 0;
        engine->freezeOn = random() % 3 == 0;
        engine->muted = false;
        const auto length = 4410;
        engine->process (note.data() + (round % 8) * length, y.data(), nullptr, length);
        for (int i = 0; i < length; ++i)
            check (std::isfinite (y[static_cast<std::size_t> (i)]) && std::abs (y[static_cast<std::size_t> (i)]) <= 1.0f, "output is sane at any setting", round);
    }

    const auto untouched = std::make_unique<rack::Engine>();
    untouched->prepare (44100.0);
    untouched->outputDb = 0.0f;
    std::vector<float> hush (44100), out (44100);
    untouched->process (hush.data(), out.data(), nullptr, 44100);
    untouched->process (hush.data(), out.data(), nullptr, 44100);
    float loudest = 0.0f;
    for (auto v : out)
        loudest = std::max (loudest, std::abs (v));
    check (loudest < 1.0e-4f, "silence in is silence out, even with the fuzz on", loudest);
}

std::vector<float> through (rack::Engine& engine, const std::vector<float>& x, std::vector<float>& right)
{
    std::vector<float> left (x.size());
    right.resize (x.size());
    engine.process (x.data(), left.data(), right.data(), static_cast<int> (x.size()));
    return left;
}

float rms (const std::vector<float>& x)
{
    double sum = 0.0;
    for (auto v : x)
        sum += static_cast<double> (v * v);
    return static_cast<float> (std::sqrt (sum / static_cast<double> (x.size())));
}

std::unique_ptr<rack::Engine> cleanEngine()
{
    auto engine = std::make_unique<rack::Engine>();
    engine->prepare (44100.0);
    for (auto* s : engine->switches)
        *s = false;
    engine->outputDb = 0.0f;
    return engine;
}

void testSpace()
{
    const std::vector<float> silence (44100);
    const auto note = sine (220.0, 44100.0, 1.0, 0.2);
    std::vector<float> right;

    auto engine = cleanEngine();
    engine->freezeLevelDb = 0.0f;
    const auto played = rms (through (*engine, note, right));
    engine->freezeOn = true;
    through (*engine, silence, right);
    through (*engine, silence, right);
    float quietest = 1.0f, loudest = 0.0f;
    for (int second = 0; second < 20; ++second)
    {
        const auto level = rms (through (*engine, silence, right));
        quietest = std::min (quietest, level);
        loudest = std::max (loudest, level);
    }
    check (quietest > 0.5f * played && loudest < 1.6f * played, "freeze holds a note evenly", quietest / played);
    const auto held = through (*engine, silence, right);
    check (levelAt (held, 220.0, 44100.0) > 20.0 * levelAt (held, 330.0, 44100.0), "at the right pitch");

    // Layering a fifth on top must not disturb what's there, or falter.
    const auto fifth = sine (330.0, 44100.0, 1.0, 0.2);
    // Random phases make one long measurement cancel itself out, so average many short ones.
    const auto partial = [] (const std::vector<float>& y, double hz)
    {
        auto sum = 0.0;
        auto count = 0;
        for (auto i = y.begin(); y.end() - i >= 4410; i += 4410, ++count)
            sum += std::pow (levelAt ({ i, i + 4410 }, hz, 44100.0), 2.0);
        return std::sqrt (sum / count);
    };
    const auto before = partial (held, 220.0);
    engine->addToFreeze();
    through (*engine, silence, right); // nothing was playing
    check (engine->freezeLayers.load() == 1, "silence isn't counted as a layer");
    through (*engine, fifth, right);
    engine->addToFreeze();
    std::vector<float> joined;
    for (int second = 0; second < 6; ++second)
        for (auto y : through (*engine, silence, right))
            joined.push_back (y);
    const std::vector<float> settled (joined.begin() + 44100, joined.end());
    const auto lower = partial (settled, 220.0), upper = partial (settled, 330.0);
    check (engine->freezeLayers.load() == 2, "layers are counted");
    check (upper > 0.6 * before && upper < 1.6 * before && lower > 0.6 * before && lower < 1.6 * before, "a layer joins the held sound", upper / before);
    auto weakest = 1.0f;
    for (std::size_t i = 0; i + 8820 <= joined.size(); i += 2205)
        weakest = std::min (weakest, rms ({ joined.begin() + static_cast<std::ptrdiff_t> (i), joined.begin() + static_cast<std::ptrdiff_t> (i) + 8820 }));
    check (weakest > 0.3f * played, "without a gap", weakest / played);
    for (int layer = 0; layer < 20; ++layer)
    {
        through (*engine, fifth, right);
        engine->addToFreeze();
    }
    through (*engine, silence, right);
    const auto stacked = rms (through (*engine, silence, right));
    check (stacked > 1.2f * played && stacked < 2.8f * played, "many layers don't get out of hand", stacked / played);

    engine->freezeOn = false;
    through (*engine, silence, right);
    through (*engine, silence, right);
    check (rms (through (*engine, silence, right)) < 1.0e-5f, "and lets go");

    engine = cleanEngine();
    engine->reverbOn = true;
    engine->reverbSeconds = 10.0f;
    through (*engine, note, right);
    const auto early = rms (through (*engine, silence, right));
    for (int second = 0; second < 4; ++second)
        through (*engine, silence, right);
    const auto later = rms (through (*engine, silence, right));
    const auto fallen = 20.0f * std::log10 (early / later);
    check (fallen > 20.0f && fallen < 42.0f, "a 10 second reverb falls about 6 dB a second", fallen);
    engine->reverbOn = false;
    check (rms (through (*engine, silence, right)) > 0.2f * later, "the tail rings on when it's switched off");

    engine = cleanEngine();
    engine->delayOn = true;
    engine->delayRepeats = 10.0f;
    engine->delayMix = 10.0f;
    float peak = 0.0f;
    through (*engine, note, right);
    for (int second = 0; second < 60; ++second)
        for (auto v : through (*engine, silence, right))
            peak = std::max (peak, std::abs (v));
    check (peak > 0.01f && peak < 0.99f, "endless repeats never run away", peak);
}

void testEngine()
{
    const auto engine = std::make_unique<rack::Engine>();
    engine->prepare (48000.0);
    for (auto* s : engine->switches)
        *s = false;
    engine->outputDb = 0.0f;

    auto note = pluck (110.0, 48000.0, 1.0);
    std::vector<float> left (note.size()), right (note.size());
    const auto run = [&] { engine->process (note.data(), left.data(), right.data(), static_cast<int> (note.size())); };

    run();
    float worst = 0.0f;
    for (std::size_t i = 24000; i < note.size(); ++i)
        worst = std::max (worst, std::abs (left[i] - note[i]));
    check (worst < 3.0e-3f, "clean path is transparent at 0 dB", worst);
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

    engine->outputDb = std::nanf ("");
    check (engine->outputDb.load() == 12.0f, "a knob ignores what isn't a number");
    check (rack::Engine::limit (std::nanf ("")) == 0.0f && rack::Engine::limit (HUGE_VALF) == 0.0f, "invalid samples become silence");
}

void testSuperFreeze()
{
    const std::vector<float> silence (44100);
    const auto low = sine (220.0, 44100.0, 1.0, 0.2), high = sine (330.0, 44100.0, 1.0, 0.2);
    std::vector<float> right;
    // The share of the sound at a frequency, over short stretches since the phases are random.
    const auto partial = [] (const std::vector<float>& y, double hz)
    {
        auto sum = 0.0;
        for (auto i = y.begin(); y.end() - i >= 4410; i += 4410)
            sum += std::pow (levelAt ({ i, i + 4410 }, hz, 44100.0), 2.0) / 10.0;
        return std::sqrt (sum);
    };

    auto engine = cleanEngine();
    engine->superLevelDb = 0.0f;
    engine->superHold = 4.0f;
    engine->superFade = 2.0f;
    through (*engine, low, right);
    check (rms (through (*engine, silence, right)) < 1.0e-5f, "nothing is held before the trigger");
    through (*engine, low, right);
    engine->triggerSuperFreeze();          // the first layer lasts from 0 to 6 seconds
    through (*engine, silence, right);
    through (*engine, high, right);
    engine->triggerSuperFreeze();          // the second from 2 to 8
    std::vector<double> lows, highs;
    for (int second = 2; second < 10; ++second)
    {
        const auto y = through (*engine, silence, right);
        lows.push_back (partial (y, 220.0));
        highs.push_back (partial (y, 330.0));
        if (second == 3)
            check (engine->superLayers.load() == 2, "each press adds a layer", engine->superLayers.load());
    }
    check (lows[1] > 0.08 && highs[1] > 0.08, "both are heard together", lows[1]);
    check (lows[4] < 0.1 * lows[1] && highs[4] > 0.4 * highs[1], "the first fades out before the second", lows[4]);
    check (highs[7] < 1.0e-4 && lows[7] < 1.0e-4, "and then the second", highs[7]);
    check (engine->superLayers.load() == 0, "with nothing left");

    // More presses than there are layers, then clear.
    engine->superHold = 60.0f;
    auto weakest = 1.0f, strongest = 0.0f;
    for (int press = 0; press < 12; ++press)
    {
        through (*engine, press % 2 == 0 ? low : high, right);
        engine->triggerSuperFreeze();
        const auto level = rms (through (*engine, silence, right));
        weakest = std::min (weakest, level);
        strongest = std::max (strongest, level);
    }
    check (engine->superLayers.load() == rack::SuperFreeze::mostLayers, "the oldest layer makes way", engine->superLayers.load());
    check (weakest > 0.08f && strongest < 0.4f, "many layers don't get out of hand", strongest);
    engine->clearSuperFreeze();
    through (*engine, silence, right);
    through (*engine, silence, right);
    check (rms (through (*engine, silence, right)) < 1.0e-6f && engine->superLayers.load() == 0, "clear lets go of everything");
    through (*engine, low, right);
    engine->triggerSuperFreeze();
    through (*engine, silence, right);
    check (rms (through (*engine, silence, right)) > 0.08f, "and it can start again");
}

void testOrder()
{
    using Unit = rack::Engine::Unit;
    const auto engine = std::make_unique<rack::Engine>();
    check (engine->board() == rack::Engine::usualBoard(), "starts in the usual order");

    // Any order of two of each pedal must work, also when it changes in the middle of a note.
    engine->prepare (44100.0);
    engine->outputDb = 0.0f;
    for (auto* s : engine->switches)
        *s = true;
    engine->muted = false;
    const auto note = pluck (82.41, 44100.0, 1.0);
    std::vector<float> left (4410), right (4410);
    std::mt19937 random (7);
    auto order = everything();
    for (int round = 0; round < 60; ++round)
    {
        std::shuffle (order.begin(), order.end(), random);
        check (engine->setBoard (order) && engine->board() == order, "takes any order", round);
        engine->process (note.data() + (round % 8) * 4410, left.data(), right.data(), 4410);
        auto loudest = 0.0f;
        for (std::size_t i = 0; i < left.size(); ++i)
            loudest = std::max (loudest, std::isfinite (left[i] + right[i]) ? std::max (std::abs (left[i]), std::abs (right[i])) : 99.0f);
        check (loudest <= 1.0f && loudest > 0.001f, "every order makes a sane sound", loudest);
    }

    // The order must matter: tremolo after the fuzz swings in loudness, and before it the fuzz evens it out.
    const auto swing = [] (bool fuzzLast)
    {
        const auto e = std::make_unique<rack::Engine>();
        for (auto* s : e->switches)
            *s = false;
        e->fuzzOn = true;
        e->modulationOn = true;
        e->modulationType = 2.0f;
        e->modulationDepth = 6.0f;
        if (fuzzLast)
            e->setBoard ({ Unit::gate, Unit::sustain, Unit::octave, Unit::overdrive, Unit::modulation, Unit::fuzz, Unit::amp,
                           Unit::superFreeze, Unit::freeze, Unit::delay, Unit::reverb });
        e->prepare (44100.0);
        const auto x = sine (110.0, 44100.0, 3.0, 0.2);
        std::vector<float> y (x.size());
        e->process (x.data(), y.data(), nullptr, static_cast<int> (x.size()));
        auto low = 1.0e9, high = 0.0;
        for (std::size_t i = 44100; i + 2205 <= y.size(); i += 2205)
        {
            auto sum = 0.0;
            for (std::size_t j = i; j < i + 2205; ++j)
                sum += y[j] * y[j];
            low = std::min (low, sum);
            high = std::max (high, sum);
        }
        return high / low;
    };
    const auto after = swing (false), before = swing (true);
    check (after > 2.0 * before, "the order changes the sound", after / before);

    // Changing it doesn't click: with everything off, the sound only dips and comes back.
    const auto plain = std::make_unique<rack::Engine>();
    for (auto* s : plain->switches)
        *s = false;
    plain->outputDb = 0.0f;
    plain->prepare (44100.0);
    const auto x = sine (110.0, 44100.0, 1.0, 0.5);
    std::vector<float> y (x.size());
    plain->process (x.data(), y.data(), nullptr, 22050);
    plain->setBoard (order);
    plain->process (x.data() + 22050, y.data() + 22050, nullptr, 22050);
    auto steepest = 0.0f;
    for (std::size_t i = 20000; i < 30000; ++i)
        steepest = std::max (steepest, std::abs (y[i] - y[i - 1]));
    check (steepest < 0.012f && std::abs (y[29999] - x[29999]) < 1.0e-3f, "changing the order doesn't click", steepest);
}

void testBoard()
{
    using Unit = rack::Engine::Unit;
    const auto engine = std::make_unique<rack::Engine>();
    check (engine->board().size() == rack::Engine::numUnits, "starts with one of everything on the board");
    check (! engine->setBoard ({ Unit::fuzz, Unit::amp, Unit::fuzz }) && ! engine->setBoard ({ Unit::fuzz, { Unit::fuzz, 2 } }) && ! engine->setBoard ({ { Unit::amp, 1 } })
               && engine->board().size() == rack::Engine::numUnits, "a board with the very same pedal twice, a third one or a second amp is ignored");
    const rack::Engine::Items small { Unit::fuzz, Unit::gate, Unit::amp, Unit::reverb };
    check (engine->setBoard (small) && engine->board() == small, "a small board keeps its order");

    // On the shelf a pedal is as good as switched off.
    const auto play = [] (bool shelved, bool withAmp = true)
    {
        const auto e = std::make_unique<rack::Engine>();
        for (auto* s : e->switches)
            *s = false;
        if (shelved)
        {
            e->setBoard (withAmp ? rack::Engine::Items { Unit::amp } : rack::Engine::Items {});
            for (auto* s : e->switches)
                *s = s != &e->muted && (! withAmp || (s != &e->ampOn && s != &e->cabinetOn));
            e->freezeOn = true;
            e->triggerSuperFreeze();
        }
        e->prepare (44100.0);
        const auto x = sine (110.0, 44100.0, 1.0, 0.2);
        std::vector<float> y (x.size());
        e->process (x.data(), y.data(), nullptr, static_cast<int> (x.size()));
        return y;
    };
    const auto bare = play (false), shelved = play (true), noAmp = play (true, false);
    auto difference = 0.0f;
    for (std::size_t i = 0; i < bare.size(); ++i)
        difference = std::max (difference, std::max (std::abs (bare[i] - shelved[i]), std::abs (bare[i] - noAmp[i])));
    check (difference < 1.0e-6f, "pedals on the shelf leave the sound alone, and so does the amp with its cabinet", difference);

    // Taking one off in the middle of a note doesn't click.
    const auto plain = std::make_unique<rack::Engine>();
    for (auto* s : plain->switches)
        *s = false;
    plain->sustainOn = true;
    plain->outputDb = 0.0f;
    plain->prepare (44100.0);
    const auto x = sine (110.0, 44100.0, 1.0, 0.3);
    std::vector<float> y (x.size());
    plain->process (x.data(), y.data(), nullptr, 22050);
    plain->setBoard ({ Unit::amp });
    plain->process (x.data() + 22050, y.data() + 22050, nullptr, 22050);
    auto before = 0.0f, after = 0.0f;
    for (std::size_t i = 15000; i < 40000; ++i)
        (i < 22050 ? before : after) = std::max (i < 22050 ? before : after, std::abs (y[i] - y[i - 1]));
    check (after < 1.3f * std::max (before, 0.0047f), "taking a pedal off doesn't click", after / before);
}

/** The second of a pedal has knobs, a footswitch and a memory of its own. */
void testTwoOfAKind()
{
    using Unit = rack::Engine::Unit;
    using Items = rack::Engine::Items;
    const auto note = sine (110.0, 44100.0, 1.0, 0.1);
    std::vector<float> right;
    const auto difference = [] (const std::vector<float>& a, const std::vector<float>& b)
    {
        auto most = 0.0f;
        for (std::size_t i = a.size() / 2; i < a.size(); ++i)
            most = std::max (most, std::abs (a[i] - b[i]));
        return most;
    };
    const auto play = [&] (const Items& items, const std::function<void (rack::Engine&)>& set)
    {
        const auto e = cleanEngine();
        e->setBoard (items);
        set (*e);
        e->prepare (44100.0);
        return through (*e, note, right);
    };

    const auto one = play ({ Unit::fuzz }, [] (auto& e) { e.fuzzOn = true; });
    const auto other = play ({ { Unit::fuzz, 1 } }, [] (auto& e) { e.second.fuzzOn = true; });
    check (difference (one, other) < 1.0e-6f, "the second fuzz sounds like the first", difference (one, other));
    const auto both = play ({ Unit::fuzz, { Unit::fuzz, 1 } }, [] (auto& e) { e.fuzzOn = true; e.second.fuzzOn = true; });
    check (difference (one, both) > 0.05f, "two in a row are more than one", difference (one, both));
    const auto bypassed = play ({ Unit::fuzz, { Unit::fuzz, 1 } }, [] (auto& e) { e.fuzzOn = true; });
    check (difference (one, bypassed) < 1.0e-6f, "each has its own footswitch", difference (one, bypassed));
    const auto shelved = play ({ Unit::fuzz }, [] (auto& e) { e.fuzzOn = true; e.second.fuzzOn = true; });
    check (difference (one, shelved) < 1.0e-6f, "the second is silent on the shelf", difference (one, shelved));

    // One up and one down
    const auto louder = [] (auto& e) { e.sustainOn = true; e.second.sustainOn = true; e.sustainAmount = 0.0f; e.second.sustainAmount = 0.0f; e.sustainLevelDb = 6.0f; e.second.sustainLevelDb = -12.0f; };
    const auto up = levelAt (play ({ Unit::sustain }, louder), 110.0, 44100.0), down = levelAt (play ({ { Unit::sustain, 1 } }, louder), 110.0, 44100.0);
    const auto together = levelAt (play ({ { Unit::sustain, 1 }, Unit::sustain }, louder), 110.0, 44100.0);
    check (up > 5.0 * down && together > 1.5 * down && together < 0.6 * up, "each has its own knobs", together);

    // One freeze holds a note while the other holds a fifth, and lets go of it.
    const std::vector<float> silence (44100);
    const auto low = sine (220.0, 44100.0, 1.0, 0.2), high = sine (330.0, 44100.0, 1.0, 0.2);
    const auto partial = [] (const std::vector<float>& y, double hz)
    {
        auto sum = 0.0;
        for (auto i = y.begin(); y.end() - i >= 4410; i += 4410)
            sum += std::pow (levelAt ({ i, i + 4410 }, hz, 44100.0), 2.0) / 10.0;
        return std::sqrt (sum);
    };
    const auto e = cleanEngine();
    e->setBoard ({ { Unit::freeze, 1 }, Unit::freeze });
    e->freezeFade = 0.0f;
    e->second.freezeFade = 0.0f;
    e->freezeLevelDb = 0.0f;
    e->second.freezeLevelDb = 0.0f;
    through (*e, silence, right);
    through (*e, low, right);
    e->freezeOn = true;
    through (*e, silence, right);
    through (*e, high, right);
    e->second.freezeOn = true;
    through (*e, silence, right);
    auto y = through (*e, silence, right);
    check (partial (y, 220.0) > 0.05 && partial (y, 330.0) > 0.05 && e->freezeLayers.load() == 1 && e->second.freezeLayers.load() == 1, "two freezes hold a note each", partial (y, 330.0));
    e->freezeOn = false;
    through (*e, silence, right);
    y = through (*e, silence, right);
    check (partial (y, 220.0) < 0.005 && partial (y, 330.0) > 0.05, "and let go one at a time", partial (y, 220.0));

    // Saved settings go by these names, so they must all differ, and the first ones stay as they were.
    std::set<std::string> ids;
    for (const auto* p : e->parameters)
        ids.insert (p->id);
    for (const auto* s : e->switches)
        ids.insert (s->id);
    check (ids.size() == e->parameters.size() + e->switches.size() && ids.count ("fuzzTone") == 1 && ids.count ("fuzzTone2") == 1 && ids.count ("delaySync2") == 1, "every knob has a name of its own");
}

void testTempo()
{
    // Counting, and moving the count.
    const auto engine = std::make_unique<rack::Engine>();
    engine->tempoBpm = 60.0f;
    engine->prepare (48000.0);
    std::vector<float> silence (48000), y (silence);
    const auto run = [&] (rack::Engine& e, std::vector<float>& x) { e.process (x.data(), y.data(), nullptr, static_cast<int> (x.size())); };
    run (*engine, silence);
    check (std::abs (engine->tempo().beat - 1.0) < 1.0e-3, "60 bpm is a beat a second", engine->tempo().beat);
    engine->tempoBpm = 120.0f;
    run (*engine, silence);
    check (std::abs (engine->tempo().beat - 3.0) < 1.0e-3, "and 120 is two", engine->tempo().beat);
    engine->setBeat (0.0);
    run (*engine, silence);
    check (std::abs (engine->tempo().beat - 2.0) < 1.0e-3, "it can start over", engine->tempo().beat);

    // Every timing starts at the division nearest to its knob.
    engine->delayMs = 380.0f;
    engine->delayTiming.follow (true, engine->tempo());
    check (std::abs (engine->delayTiming.seconds (engine->tempo()) - 0.375f) < 1.0e-4f, "380 ms at 120 bpm becomes a dotted eighth", engine->delayTiming.seconds (engine->tempo()));
    engine->delayTiming.division = static_cast<float> (rack::half);
    engine->delayTiming.follow (false, engine->tempo());
    check (std::abs (engine->delayTiming.seconds (engine->tempo()) - 0.38f) < 1.0e-4f, "letting go brings back the knob's own time");
    engine->delayTiming.follow (true, engine->tempo());
    check (std::abs (engine->delayTiming.seconds (engine->tempo()) - 1.0f) < 1.0e-4f, "and syncing again the division that was picked");

    // An echo lands on the beat, also at the slowest tempo with the longest division.
    for (const auto& [bpm, division, expected] : { std::tuple { 90.0f, rack::quarter, 60.0 / 90.0 }, std::tuple { 30.0f, rack::half, 4.0 } })
    {
        const auto e = std::make_unique<rack::Engine>();
        for (auto* s : e->switches)
            *s = false;
        e->delayOn = true;
        e->delayMix = 5.0f;
        e->outputDb = 0.0f;
        e->tempoBpm = bpm;
        e->delayTiming.division = static_cast<float> (division);
        e->delayTiming.synced = true;
        e->prepare (48000.0);
        std::vector<float> x (48000 * 5);
        y.assign (x.size(), 0.0f);
        for (std::size_t i = 0; i < 480; ++i)
            x[4800 + i] = 0.5f * std::sin (0.1f * static_cast<float> (i));
        run (*e, x);
        std::size_t loudest = 10000;
        for (std::size_t i = 10000; i < y.size(); ++i)
            if (std::abs (y[i]) > std::abs (y[loudest]))
                loudest = i;
        const auto arrived = (static_cast<double> (loudest) - 4800.0) / 48000.0;
        check (std::abs (y[loudest]) > 0.1f && arrived > expected - 0.001 && arrived < expected + 0.012, "a synced echo arrives in time", arrived);
    }

    // A synced tremolo is loudest on the beat.
    const auto e = std::make_unique<rack::Engine>();
    for (auto* s : e->switches)
        *s = false;
    e->modulationOn = true;
    e->modulationType = 2.0f;
    e->modulationDepth = 10.0f;
    e->outputDb = 0.0f;
    e->tempoBpm = 100.0f;
    e->modulationTiming.division = static_cast<float> (rack::quarter);
    e->modulationTiming.synced = true;
    e->prepare (48000.0);
    auto x = sine (1000.0, 48000.0, 12.0, 0.5);
    y.assign (x.size(), 0.0f);
    run (*e, x);
    const auto levelAt = [&] (double beat)
    {
        const auto centre = static_cast<std::size_t> (beat * 0.6 * 48000.0);
        auto peak = 0.0f;
        for (std::size_t i = centre - 240; i < centre + 240; ++i)
            peak = std::max (peak, std::abs (y[i]));
        return peak;
    };
    check (levelAt (15.0) > 0.45f && levelAt (18.0) > 0.45f && levelAt (18.5) < 0.05f, "a synced tremolo swells on the beat", levelAt (18.0));

    // A layer that's held for two bars reports what it has left, and fades on time.
    const auto s = std::make_unique<rack::Engine>();
    s->tempoBpm = 120.0f;
    s->superHoldTiming.division = static_cast<float> (rack::oneBar);
    s->superFadeTiming.division = static_cast<float> (rack::oneBar);
    s->superHoldTiming.synced = true;
    s->superFadeTiming.synced = true;
    s->prepare (48000.0);
    x = sine (200.0, 48000.0, 1.0, 0.3);
    run (*s, x);
    s->triggerSuperFreeze();
    run (*s, x);
    auto& left = s->superLayersLeft[0];
    check (left.hold.load() > 0.9f && left.hold.load() < 1.3f && std::abs (left.fade.load() - 2.0f) < 0.01f, "a held layer shows what it has left", left.hold.load());
    run (*s, silence);
    run (*s, silence);
    check (left.hold.load() <= 0.0f && left.fade.load() > 0.9f && left.fade.load() < 1.3f, "then how long it fades", left.fade.load());
    run (*s, silence);
    run (*s, silence);
    check (s->superLayers.load() == 0 && left.fade.load() <= 0.0f, "and is gone after two bars");
}
} // namespace

int main()
{
    testTuner();
    testGate();
    testHissFilter();
    testOversampler();
    testOctave();
    testPedals();
    testSpace();
    testEngine();
    testSuperFreeze();
    testOrder();
    testBoard();
    testTwoOfAKind();
    testTempo();
    std::printf (failures == 0 ? "all passed\n" : "%d failed\n", failures);
    return failures == 0 ? 0 : 1;
}
