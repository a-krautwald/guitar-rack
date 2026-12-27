#pragma once

#include "Drive.h"
#include "Freeze.h"
#include "HissFilter.h"
#include "NoiseGate.h"
#include "Octave.h"
#include "PedalControls.h"
#include "SampleFifo.h"
#include "Space.h"
#include "SuperFreeze.h"
#include "Sustain.h"
#include "Tempo.h"

#include <algorithm>
#include <cstdint>
#include <utility>
#include <vector>

namespace rack
{
/** Everything between the guitar input and the speakers. There are two of each pedal, and they and the amp can go in any order.
    The controls of the first of each pedal are the engine's own, and those of the second are in "second". */
class Engine : public PedalControls
{
public:
    enum class Unit { gate, sustain, octave, overdrive, fuzz, amp, modulation, freeze, delay, reverb, superFreeze };
    static constexpr std::size_t numUnits = 11;
    static constexpr int numCopies = 2;

    /** One particular pedal, or the amp. The copy is 1 for the second of its kind, which the amp doesn't have. */
    struct Item
    {
        constexpr Item (Unit u = Unit::gate, int c = 0) : unit (u), copy (c) {}
        constexpr bool operator== (const Item&) const = default;
        constexpr bool exists() const { return static_cast<std::size_t> (unit) < numUnits && copy >= 0 && copy < copiesOf (unit); }

        Unit unit;
        int copy;
    };
    static constexpr int copiesOf (Unit unit) { return unit == Unit::amp ? 1 : numCopies; }
    using Items = std::vector<Item>;

    /** The usual order of the signal. */
    static constexpr std::array<Unit, numUnits> usualOrder { Unit::gate, Unit::sustain, Unit::octave, Unit::overdrive, Unit::fuzz, Unit::amp,
                                                             Unit::modulation, Unit::superFreeze, Unit::freeze, Unit::delay, Unit::reverb };
    /** One of everything. */
    static Items usualBoard() { return { usualOrder.begin(), usualOrder.end() }; }

    Engine() : PedalControls (0) { setBoard (usualBoard()); }

    PedalControls second { 1 };
    PedalControls& controls (int whichCopy) { return whichCopy == 0 ? *this : second; }
    const PedalControls& controls (int whichCopy) const { return whichCopy == 0 ? *this : second; }

    Parameter tempoBpm        { "tempo", "Tempo", " bpm", 30.0f, 240.0f, 80.0f };
    Parameter beatsPerBar     { "beatsPerBar", "Beats in a bar", "", 2.0f, 7.0f, 4.0f };

    Parameter inputTrimDb     { "inputTrim", "Trim", " dB", -12.0f, 24.0f, 0.0f };

    Switch    ampOn           { "ampOn", true };
    Parameter ampGain         { "ampGain", "Gain", "", 0.0f, 10.0f, 4.0f };
    Parameter ampBass         { "ampBass", "Bass", "", 0.0f, 10.0f, 6.0f };
    Parameter ampMid          { "ampMid", "Mid", "", 0.0f, 10.0f, 5.0f };
    Parameter ampTreble       { "ampTreble", "Treble", "", 0.0f, 10.0f, 5.0f };
    Parameter ampPresence     { "ampPresence", "Presence", "", 0.0f, 10.0f, 5.0f };
    Parameter ampLevelDb      { "ampLevel", "Level", " dB", -12.0f, 12.0f, 0.0f };
    Switch    cabinetOn       { "cabinetOn", true };

    Switch    tunerOn         { "tunerOn", false }; // silences the output, as a tuner pedal does. Not saved
    Switch    muted           { "muted", false };
    Parameter outputDb        { "outputLevel", "Level", " dB", -60.0f, 12.0f, -12.0f };

    /** Everything worth saving. */
    const std::vector<Parameter*> parameters = joined<Parameter> (
        { &inputTrimDb, &ampGain, &ampBass, &ampMid, &ampTreble, &ampPresence, &ampLevelDb, &outputDb, &tempoBpm, &beatsPerBar }, pedalParameters, second.pedalParameters);
    const std::vector<Switch*> switches = joined<Switch> ({ &ampOn, &cabinetOn, &muted }, pedalSwitches, second.pedalSwitches);
    const std::vector<Timing*> timings = joined<Timing> ({}, pedalTimings, second.pedalTimings);

    Tempo tempo() const { return { 60.0f / tempoBpm.load(), static_cast<int> (std::lround (beatsPerBar.load())), beat.load() }; }
    /** Moves the count, for instance to 0 for the first beat of the first bar. */
    void setBeat (double newBeat) { wantedBeat = newBeat; }

    SampleFifo<32768> tunerFeed;

    /** Puts these on the board, in this order. The rest stay on the shelf, where they're silent whatever their switch says.
        The sound dips for a moment if the order changes. Returns false, and changes nothing, if something is in the list twice.
        Call this and the ones below from one thread only. */
    bool setBoard (const Items& items)
    {
        for (auto i = items.begin(); i != items.end(); ++i)
            if (! i->exists() || std::find (items.begin(), i, *i) != i)
                return false;
        onBoard = items;

        Items everything;
        for (auto unit : usualOrder)
            for (int c = 0; c < copiesOf (unit); ++c)
                everything.emplace_back (unit, c);
        const auto all = withTheRest (items, everything);
        ++version; // odd while it's being written
        for (std::size_t i = 0; i < numItems; ++i)
            published[i] = pack (all[i], isOnBoard (all[i]));
        ++version;
        return true;
    }

    /** What's on the board, in the order the signal passes through it. */
    const Items& board() const { return onBoard; }
    bool isOnBoard (Item item) const { return std::find (onBoard.begin(), onBoard.end(), item) != onBoard.end(); }

    /** Adds the ones that are missing, each after the one it usually follows. */
    static Items withTheRest (Items items, const Items& usual)
    {
        for (std::size_t i = 0; i < usual.size(); ++i)
            if (std::find (items.begin(), items.end(), usual[i]) == items.end())
                items.insert (i == 0 ? items.begin() : std::find (items.begin(), items.end(), usual[i - 1]) + 1, usual[i]);
        return items;
    }

    void prepare (double sampleRate)
    {
        for (auto& p : pedals)
            p.prepare (sampleRate);
        cabinet.prepare (sampleRate);
        amp.prepare (4.0 * sampleRate);
        rate = static_cast<float> (sampleRate);
        smoothing = static_cast<float> (1.0 - std::exp (-1.0 / (0.01 * sampleRate)));
        fadeStep = static_cast<float> (1.0 / (0.008 * sampleRate));
        trim = output = 0.0f; // fades in
        receiveBoard();
        arrange();
    }

    /** The recording buffers, if given, get the sound before the output level and mute, so those don't affect recordings. */
    void process (const float* in, float* left, float* right, int numSamples, float* recordLeft = nullptr, float* recordRight = nullptr)
    {
        // Knobs take effect in small steps rather than once per block, so turning them doesn't zip.
        constexpr auto step = static_cast<int> (stepLength);
        for (int start = 0; start < numSamples; start += step)
        {
            const auto count = std::min (step, numSamples - start);
            now = tempo();
            if (const auto moved = wantedBeat.exchange (-1.0); moved >= 0.0)
                now.beat = moved;
            updateSettings();
            beat = now.beat + count / (static_cast<double> (rate) * static_cast<double> (now.beatSeconds));
            for (int c = 0; c < numCopies; ++c)
                if (pedals[static_cast<std::size_t> (c)].frozen)
                    controls (c).freezeSeconds = controls (c).freezeSeconds.load() + static_cast<float> (count) / rate;
            processStep (in != nullptr ? in + start : nullptr, left != nullptr ? left + start : nullptr,
                         right != nullptr ? right + start : nullptr, count,
                         recordLeft != nullptr ? recordLeft + start : nullptr, recordRight != nullptr ? recordRight + start : nullptr);
        }
        for (int c = 0; c < numCopies; ++c)
        {
            auto& p = pedals[static_cast<std::size_t> (c)];
            auto& report = controls (c);
            report.gateOpen = p.gate.isOpen();
            for (std::size_t i = 0; i < report.superLayersLeft.size(); ++i)
            {
                const auto layer = p.superFreeze.left (i);
                report.superLayersLeft[i].hold = layer.hold;
                report.superLayersLeft[i].fade = layer.fade;
            }
        }
    }

    /** Highest level since the last call. The input is measured before the trim, so it shows the soundcard's own level. */
    float takeInputPeak()  { return inputPeak.exchange (0.0f); }
    float takeOutputPeak() { return outputPeak.exchange (0.0f); }
    /** How hard the amp was driven since the last call, from 0 to about 1. */
    float takeAmpDrive()   { return ampDrive.exchange (0.0f); }

    /** Transparent up to -2 dBFS, then rounds off so that nothing leaves above full scale. Invalid samples become silence. */
    static float limit (float x)
    {
        constexpr float knee = 0.8f;
        const auto level = std::abs (x);
        if (level <= knee)
            return x;
        if (! std::isfinite (x))
            return 0.0f;
        return std::copysign (knee + (1.0f - knee) * std::tanh ((level - knee) / (1.0f - knee)), x);
    }

private:
    static constexpr std::size_t numItems = numCopies * numUnits - 1; // there's only one amp

    template <typename Type>
    static std::vector<Type*> joined (std::vector<Type*> all, const std::vector<Type*>& first, const std::vector<Type*>& second)
    {
        for (const auto* more : { &first, &second })
            all.insert (all.end(), more->begin(), more->end());
        return all;
    }

    static std::uint8_t pack (Item item, bool isHere)
    {
        return static_cast<std::uint8_t> (static_cast<unsigned> (item.unit) | (item.copy != 0 ? 16u : 0u) | (isHere ? 32u : 0u));
    }

    /** Takes over a new board on the audio thread. If it's just being written, that waits for the next step. */
    void receiveBoard()
    {
        const auto latest = version.load();
        if (latest == received || (latest & 1u) != 0)
            return;
        std::array<std::uint8_t, numItems> packed {};
        for (std::size_t i = 0; i < numItems; ++i)
            packed[i] = published[i];
        if (version.load() != latest)
            return;

        received = latest;
        for (std::size_t i = 0; i < numItems; ++i)
        {
            wanted[i] = { static_cast<Unit> (packed[i] & 15u), (packed[i] & 16u) != 0 ? 1 : 0 };
            placeInUse (wanted[i]) = (packed[i] & 32u) != 0;
        }
    }

    bool& placeInUse (Item item) { return inUse[static_cast<std::size_t> (item.copy)][static_cast<std::size_t> (item.unit)]; }

    /** Fades an effect in and out, so its footswitch doesn't click. */
    struct Fade
    {
        bool isActive() const { return on || mix > 0.0f; }
        void advance (float amount) { mix = on ? std::min (1.0f, mix + amount) : std::max (0.0f, mix - amount); }
        float blend (float dry, float wet) const { return dry + mix * (wet - dry); }

        /** Returns true when the effect has just been switched on after being silent. */
        bool set (bool nowOn)
        {
            const auto wasSilent = ! isActive();
            on = nowOn;
            return on && wasSilent;
        }

        bool on = false;
        float mix = 0.0f;
    };

    /** Lets echoes and reverb die away naturally after their pedal is switched off. */
    struct Tail
    {
        void prepare (double sampleRate) { patience = static_cast<int> (2.0 * sampleRate); quiet = patience; }

        bool set (bool on)
        {
            const auto wasSilent = quiet >= patience;
            if (on)
                quiet = 0;
            return on && wasSilent;
        }
        bool isActive() const { return quiet < patience; }
        void heard (Stereo s) { quiet = std::abs (s.left) + std::abs (s.right) > 1.0e-5f ? 0 : quiet + 1; }

        int patience = 1, quiet = 1;
    };

    /** A setting that glides to its new value. */
    struct Glide
    {
        float next (float target)
        {
            value = started ? value + 0.08f * (target - value) : target;
            started = true;
            return value;
        }
        float value = 0.0f;
        bool started = false;
    };

    /** Distortions next to each other, which share one trip to the higher sample rate and back. */
    struct DirtGroup
    {
        std::array<Item, 2 * numCopies + 1> items {};
        std::size_t size = 0;
        Oversampler oversampler;
        Fade fade;
    };

    /** The workings of one of each pedal. */
    struct Pedals
    {
        void prepare (double sampleRate)
        {
            gate.prepare (sampleRate);
            for (auto& h : hiss)
                h.prepare (sampleRate);
            sustain.prepare (sampleRate);
            octave.prepare (sampleRate);
            overdrive.prepare (4.0 * sampleRate);
            fuzz.prepare (4.0 * sampleRate);
            modulation.prepare (sampleRate);
            delay.prepare (sampleRate);
            freeze.prepare (sampleRate);
            superFreeze.prepare (sampleRate);
            reverb.prepare (sampleRate);
            delayTail.prepare (sampleRate);
            reverbTail.prepare (sampleRate);
            frozen = false;
            freezeLevel = 0.0f;
        }

        NoiseGate gate;
        std::array<HissFilter, 2> hiss;
        Sustain sustain;
        Octave octave;
        Overdrive overdrive;
        Fuzz fuzz;
        Modulation modulation;
        Delay delay;
        Freeze freeze;
        SuperFreeze superFreeze;
        Reverb reverb;

        Fade gateFade, sustainFade, octaveFade, overdriveFade, fuzzFade, modulationFade, delayFade, reverbFade;
        Tail delayTail, reverbTail;
        std::array<Glide, 21> glides;
        bool frozen = false;
        float freezeLevel = 0.0f, freezeGain = 1.0f, superGain = 1.0f, freezeStep = 0.0f, delayWet = 0.0f, reverbWet = 0.0f;
    };

    static bool isDirt (Item item) { return item.unit == Unit::overdrive || item.unit == Unit::fuzz || item.unit == Unit::amp; }

    Pedals& pedalsOf (Item item) { return pedals[static_cast<std::size_t> (item.copy)]; }
    Fade& fadeOf (Item dirt)
    {
        return dirt.unit == Unit::overdrive ? pedalsOf (dirt).overdriveFade : dirt.unit == Unit::fuzz ? pedalsOf (dirt).fuzzFade : ampFade;
    }

    void arrange()
    {
        chain = wanted;
        numGroups = 0;
        auto open = false;
        for (const auto item : chain)
        {
            if (! isDirt (item))
            {
                open = false;
                continue;
            }
            if (! open)
            {
                groups[numGroups].size = 0;
                groups[numGroups].oversampler.reset();
                groups[numGroups].fade = {};
                ++numGroups;
            }
            auto& g = groups[numGroups - 1];
            g.items[g.size++] = item;
            if (fadeOf (item).isActive())
                g.fade = { true, 1.0f }; // there's silence to start in, so no need to fade in
            open = item != Unit::amp; // the cabinet comes straight after the amp
        }
    }

    void updateSettings()
    {
        receiveBoard();
        if (arrangeGain <= 0.0f)
            arrange();
        rearranging = wanted != chain;

        if (ampFade.set (placeInUse (Unit::amp) && ampOn.load()))         amp.reset();
        if (cabinetFade.set (placeInUse (Unit::amp) && cabinetOn.load())) cabinet.reset();
        std::array<float, 6> a {};
        const std::array<float, 6> targets { ampGain.load(), ampBass.load(), ampMid.load(), ampTreble.load(), ampPresence.load(), ampLevelDb.load() };
        for (std::size_t i = 0; i < a.size(); ++i)
            a[i] = ampGlides[i].next (targets[i]);
        if (ampFade.isActive())
            amp.set (a[0], a[1], a[2], a[3], a[4], a[5]);

        for (int c = 0; c < numCopies; ++c)
            updatePedals (pedals[static_cast<std::size_t> (c)], controls (c));
    }

    void updatePedals (Pedals& p, PedalControls& c)
    {
        const auto isHere = [this, &c] (Unit unit) { return placeInUse ({ unit, c.copy }); };
        const auto uses = [&isHere] (Unit unit, const Switch& on) { return isHere (unit) && on.load(); };

        p.gate.setThreshold (c.gateThresholdDb.load());
        p.gate.setRelease (1000.0f * c.gateTiming.seconds (now));

        p.gateFade.set (uses (Unit::gate, c.gateOn));
        if (p.sustainFade.set (uses (Unit::sustain, c.sustainOn)))     p.sustain.reset();
        if (p.octaveFade.set (uses (Unit::octave, c.octaveOn)))       p.octave.reset();
        if (p.overdriveFade.set (uses (Unit::overdrive, c.overdriveOn))) p.overdrive.reset();
        if (p.fuzzFade.set (uses (Unit::fuzz, c.fuzzOn)))           p.fuzz.reset();

        auto g = p.glides.begin();
        const auto next = [&g] (float target) { return (g++)->next (target); };
        const auto s1 = next (c.sustainAmount.load()), s2 = next (c.sustainLevelDb.load());
        const auto o1 = next (c.octaveDry.load()), o2 = next (c.octaveDown.load());
        const auto d1 = next (c.overdriveDrive.load()), d2 = next (c.overdriveTone.load()), d3 = next (c.overdriveLevelDb.load());
        const auto f1 = next (c.fuzzAmount.load()), f2 = next (c.fuzzTone.load()), f3 = next (c.fuzzLevelDb.load());
        const auto m1 = next (c.modulationSpeed.load()), m2 = next (c.modulationDepth.load());
        const auto e1 = next (1000.0f * c.delayTiming.seconds (now)), e2 = next (c.delayRepeats.load()), e3 = next (c.delayTone.load()), e4 = next (c.delayMix.load());
        const auto r1 = next (c.reverbTiming.seconds (now)), r2 = next (c.reverbTone.load()), r3 = next (c.reverbMix.load());
        const auto z1 = next (c.freezeLevelDb.load()), z2 = next (c.superLevelDb.load());

        if (p.sustainFade.isActive())   p.sustain.set (s1, s2);
        if (p.octaveFade.isActive())    p.octave.set (0.1f * o1, 0.1f * o2);
        if (p.overdriveFade.isActive()) p.overdrive.set (d1, d2, d3);
        if (p.fuzzFade.isActive())      p.fuzz.set (f1, f2, f3);

        if (p.modulationFade.set (uses (Unit::modulation, c.modulationOn))) p.modulation.reset();
        if (p.modulationFade.isActive())
        {
            p.modulation.set (static_cast<Modulation::Type> (std::lround (c.modulationType.load())), m1, m2);
            if (c.modulationTiming.synced.load())
            {
                const auto cycle = static_cast<double> (c.modulationTiming.beats (now.beatsPerBar));
                p.modulation.follow (cycle * static_cast<double> (now.beatSeconds), now.beat / cycle);
            }
        }

        // These two fade their input, not their output, so that they ring on when switched off.
        p.delayFade.set (uses (Unit::delay, c.delayOn));
        p.reverbFade.set (uses (Unit::reverb, c.reverbOn));
        const auto delayStarts = p.delayTail.set (p.delayFade.isActive());
        if (p.delayTail.isActive())
            p.delay.set (e1, e2, e3);
        if (delayStarts)
            p.delay.reset();
        if (p.reverbTail.set (p.reverbFade.isActive()))
            p.reverb.reset();
        if (p.reverbTail.isActive())
            p.reverb.set (r1, r2);
        p.delayWet = 0.1f * e4;
        p.reverbWet = 0.1f * r3;

        p.freezeGain = toGain (z1);
        const auto hold = uses (Unit::freeze, c.freezeOn);
        if (hold && ! p.frozen)
        {
            if (p.freezeLevel <= 0.0f)
                p.freeze.reset();
            p.freeze.capture();
            c.freezeSeconds = 0.0f;
        }
        if (c.addRequested.exchange (false) && hold && p.frozen)
            p.freeze.add();
        p.frozen = hold;

        p.superGain = toGain (z2);
        p.superFreeze.set (c.superHoldTiming.seconds (now), c.superFadeTiming.seconds (now));
        const auto superIsHere = isHere (Unit::superFreeze);
        if (c.superCleared.exchange (false) || ! superIsHere)
            p.superFreeze.release();
        if (c.superTriggered.exchange (false) && superIsHere)
            p.superFreeze.trigger();
        c.superLayers = p.superFreeze.layers();
        c.freezeLayers = hold ? p.freeze.layers() : 0;
        p.freezeStep = 1.0f / (std::max (0.05f, c.freezeTiming.seconds (now)) * rate);
    }

    void processStep (const float* in, float* left, float* right, int numSamples, float* recordLeft, float* recordRight)
    {
        const auto trimTarget = toGain (inputTrimDb.load());
        const auto outputTarget = muted.load() || tunerOn.load() ? 0.0f : toGain (outputDb.load());
        float inPeak = 0.0f, outPeak = 0.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            auto x = in != nullptr ? in[i] : 0.0f;
            if (! std::isfinite (x))
                x = 0.0f;

            inPeak = std::max (inPeak, std::abs (x));
            tunerFeed.push (x);

            trim += smoothing * (trimTarget - trim);
            block[static_cast<std::size_t> (i)] = { trim * x, trim * x };
        }

        std::size_t group = 0;
        for (std::size_t i = 0; i < chain.size(); ++i)
        {
            if (! isDirt (chain[i]))
            {
                processPedal (chain[i].unit, pedalsOf (chain[i]), numSamples);
                continue;
            }
            auto& g = groups[group++];
            processDirt (g, numSamples);
            i += g.size - 1;
            if (chain[i] == Unit::amp)
                forEach (numSamples, cabinetFade, [this] (Stereo s) { return both (cabinet.process (middle (s))); });
        }

        for (int i = 0; i < numSamples; ++i)
        {
            arrangeGain = rearranging ? std::max (0.0f, arrangeGain - fadeStep) : std::min (1.0f, arrangeGain + fadeStep);
            output += smoothing * (outputTarget - output);
            auto s = block[static_cast<std::size_t> (i)];
            s = { s.left * arrangeGain, s.right * arrangeGain };

            if (recordLeft != nullptr)  recordLeft[i] = limit (s.left);
            if (recordRight != nullptr) recordRight[i] = limit (s.right);
            const Stereo y { limit (s.left * output), limit (s.right * output) };
            outPeak = std::max (outPeak, std::max (std::abs (y.left), std::abs (y.right)));
            if (left != nullptr)  left[i] = y.left;
            if (right != nullptr) right[i] = y.right;
        }

        raise (inputPeak, inPeak);
        raise (outputPeak, outPeak);
        raise (ampDrive, amp.takeHardest());
    }

    static float middle (Stereo s) { return 0.5f * (s.left + s.right); }
    static Stereo both (float x)   { return { x, x }; }

    /** Runs an effect over the block, unless it's off. */
    template <typename Function>
    void forEach (int numSamples, Fade& fade, Function&& function)
    {
        if (! fade.isActive())
            return;
        for (int i = 0; i < numSamples; ++i)
        {
            fade.advance (fadeStep);
            auto& s = block[static_cast<std::size_t> (i)];
            const auto wet = function (s);
            s = { fade.blend (s.left, wet.left), fade.blend (s.right, wet.right) };
        }
    }

    void processDirt (DirtGroup& g, int numSamples)
    {
        auto active = false;
        for (std::size_t i = 0; i < g.size; ++i)
            active = active || fadeOf (g.items[i]).isActive();
        if (g.fade.set (active))
            g.oversampler.reset();

        forEach (numSamples, g.fade, [&] (Stereo s)
        {
            for (std::size_t i = 0; i < g.size; ++i)
                fadeOf (g.items[i]).advance (fadeStep);
            return both (g.oversampler.process (middle (s), [&] (float x)
            {
                for (std::size_t i = 0; i < g.size; ++i)
                {
                    const auto& fade = fadeOf (g.items[i]);
                    if (! fade.isActive())
                        continue;
                    auto& p = pedalsOf (g.items[i]);
                    const auto wet = g.items[i].unit == Unit::overdrive ? p.overdrive.process (x)
                                   : g.items[i].unit == Unit::fuzz      ? p.fuzz.process (x)
                                                                        : amp.process (x);
                    x = fade.blend (x, wet);
                }
                return x;
            }));
        });
    }

    void processPedal (Unit unit, Pedals& p, int numSamples)
    {
        switch (unit)
        {
            case Unit::gate:
                forEach (numSamples, p.gateFade, [&p] (Stereo s)
                {
                    const auto resting = ! p.gate.isOpen();
                    s = { p.hiss[0].process (s.left, resting), p.hiss[1].process (s.right, resting) };
                    const auto gain = p.gate.gainFor (middle (s));
                    return Stereo { s.left * gain, s.right * gain };
                });
                break;

            case Unit::sustain:
                forEach (numSamples, p.sustainFade, [&p] (Stereo s)
                {
                    const auto gain = p.sustain.gainFor (middle (s));
                    return Stereo { s.left * gain, s.right * gain };
                });
                break;

            case Unit::octave:
                forEach (numSamples, p.octaveFade, [&p] (Stereo s) { return both (p.octave.process (middle (s))); });
                break;

            case Unit::modulation:
                forEach (numSamples, p.modulationFade, [&p] (Stereo s) { return p.modulation.process (middle (s)); });
                break;

            case Unit::freeze:
                for (int i = 0; i < numSamples; ++i)
                {
                    auto& s = block[static_cast<std::size_t> (i)];
                    p.freeze.listen (middle (s));
                    p.freezeLevel = p.frozen ? std::min (1.0f, p.freezeLevel + p.freezeStep) : std::max (0.0f, p.freezeLevel - p.freezeStep);
                    if (p.freezeLevel > 0.0f)
                        s = add (s, p.freeze.process(), p.freezeLevel * p.freezeGain);
                }
                break;

            case Unit::superFreeze:
                for (int i = 0; i < numSamples; ++i)
                {
                    auto& s = block[static_cast<std::size_t> (i)];
                    p.superFreeze.listen (middle (s));
                    if (p.superFreeze.isActive())
                        s = add (s, p.superFreeze.process(), p.superGain);
                }
                break;

            case Unit::delay:
                ringOn (numSamples, p.delay, p.delayFade, p.delayTail, p.delayWet);
                break;

            case Unit::reverb:
                ringOn (numSamples, p.reverb, p.reverbFade, p.reverbTail, p.reverbWet);
                break;

            case Unit::overdrive:
            case Unit::fuzz:
            case Unit::amp:
                break; // see processDirt
        }
    }

    template <typename Effect>
    void ringOn (int numSamples, Effect& effect, Fade& fade, Tail& tail, float wet)
    {
        if (! tail.isActive())
            return;
        for (int i = 0; i < numSamples; ++i)
        {
            fade.advance (fadeStep);
            auto& s = block[static_cast<std::size_t> (i)];
            const auto echoes = effect.process ({ s.left * fade.mix, s.right * fade.mix });
            tail.heard (echoes);
            s = mix (s, echoes, wet, fade.mix);
        }
    }

    static Stereo add (Stereo a, Stereo b, float gain) { return { a.left + gain * b.left, a.right + gain * b.right }; }

    /** Up to halfway the effect is added to the dry sound. Beyond that the dry sound fades out. */
    static Stereo mix (Stereo dry, Stereo wet, float amount, float on)
    {
        const auto keep = 1.0f - on * std::max (0.0f, 2.0f * amount - 1.0f);
        return add ({ dry.left * keep, dry.right * keep }, wet, std::min (1.0f, 2.0f * amount));
    }

    static float toGain (float db) { return std::pow (10.0f, db / 20.0f); }

    static void raise (std::atomic<float>& peak, float value)
    {
        auto current = peak.load();
        while (value > current && ! peak.compare_exchange_weak (current, value)) {}
    }

    std::array<Pedals, numCopies> pedals;
    Amp amp;
    Cabinet cabinet;
    Fade ampFade, cabinetFade;
    std::array<Glide, 6> ampGlides;

    Items onBoard;
    // On its way to the audio thread: every item in order, with a bit for whether it's on the board
    std::array<std::atomic<std::uint8_t>, numItems> published {};
    std::atomic<unsigned> version { 0 };
    // From here on it's the audio thread's own
    unsigned received = 0;
    std::array<Item, numItems> wanted {}, chain {};
    std::array<std::array<bool, numUnits>, numCopies> inUse {};

    static constexpr std::size_t stepLength = 32;
    std::array<Stereo, stepLength> block;
    std::array<DirtGroup, 2 * numCopies + 1> groups;
    std::size_t numGroups = 0;
    bool rearranging = false;
    float arrangeGain = 1.0f;
    Tempo now;
    std::atomic<double> beat { 0.0 }, wantedBeat { -1.0 };
    float rate = 44100.0f;
    float smoothing = 0.0f, fadeStep = 0.0f, trim = 0.0f, output = 0.0f;
    std::atomic<float> inputPeak { 0.0f }, outputPeak { 0.0f }, ampDrive { 0.0f };
};
} // namespace rack
