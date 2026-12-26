#pragma once

#include "Drive.h"
#include "Freeze.h"
#include "HissFilter.h"
#include "NoiseGate.h"
#include "Octave.h"
#include "Parameter.h"
#include "SampleFifo.h"
#include "Space.h"
#include "SuperFreeze.h"
#include "Sustain.h"
#include "Tempo.h"

#include <algorithm>
#include <cstdint>
#include <vector>

namespace rack
{
/** Everything between the guitar input and the speakers. The pedals and the amp can go in any order. */
class Engine
{
public:
    enum class Unit { gate, sustain, octave, overdrive, fuzz, amp, modulation, freeze, delay, reverb, superFreeze };
    static constexpr std::size_t numUnits = 11;
    using Order = std::array<Unit, numUnits>;
    static constexpr Order usualOrder { Unit::gate, Unit::sustain, Unit::octave, Unit::overdrive, Unit::fuzz, Unit::amp,
                                        Unit::modulation, Unit::superFreeze, Unit::freeze, Unit::delay, Unit::reverb };

    Parameter tempoBpm        { "tempo", "Tempo", " bpm", 30.0f, 240.0f, 80.0f };
    Parameter beatsPerBar     { "beatsPerBar", "Beats in a bar", "", 2.0f, 7.0f, 4.0f };

    Parameter inputTrimDb     { "inputTrim", "Trim", " dB", -12.0f, 24.0f, 0.0f };

    Switch    gateOn          { "gateOn", true };
    Parameter gateThresholdDb { "gateThreshold", "Threshold", " dB", -80.0f, -20.0f, -60.0f };
    Parameter gateReleaseMs   { "gateRelease", "Release", " ms", 20.0f, 1000.0f, 200.0f };
    Timing    gateTiming { gateReleaseMs, Timing::Kind::milliseconds, "gateSync", "gateDivision", sixteenth, quarter, eighth };

    Switch    sustainOn       { "sustainOn", false };
    Parameter sustainAmount   { "sustainAmount", "Sustain", "", 0.0f, 10.0f, 5.0f };
    Parameter sustainLevelDb  { "sustainLevel", "Level", " dB", -12.0f, 12.0f, 0.0f };

    Switch    octaveOn        { "octaveOn", false };
    Parameter octaveDown      { "octaveDown", "Octave down", "", 0.0f, 10.0f, 7.0f };
    Parameter octaveDry       { "octaveDry", "Guitar", "", 0.0f, 10.0f, 10.0f };

    Switch    overdriveOn     { "overdriveOn", false };
    Parameter overdriveDrive  { "overdriveDrive", "Drive", "", 0.0f, 10.0f, 5.0f };
    Parameter overdriveTone   { "overdriveTone", "Tone", "", 0.0f, 10.0f, 5.0f };
    Parameter overdriveLevelDb { "overdriveLevel", "Level", " dB", -12.0f, 12.0f, 0.0f };

    Switch    fuzzOn          { "fuzzOn", true };
    Parameter fuzzAmount      { "fuzzAmount", "Fuzz", "", 0.0f, 10.0f, 6.0f };
    Parameter fuzzTone        { "fuzzTone", "Tone", "", 0.0f, 10.0f, 4.0f };
    Parameter fuzzLevelDb     { "fuzzLevel", "Level", " dB", -12.0f, 12.0f, 0.0f };

    Switch    ampOn           { "ampOn", true };
    Parameter ampGain         { "ampGain", "Gain", "", 0.0f, 10.0f, 4.0f };
    Parameter ampBass         { "ampBass", "Bass", "", 0.0f, 10.0f, 6.0f };
    Parameter ampMid          { "ampMid", "Mid", "", 0.0f, 10.0f, 5.0f };
    Parameter ampTreble       { "ampTreble", "Treble", "", 0.0f, 10.0f, 5.0f };
    Parameter ampPresence     { "ampPresence", "Presence", "", 0.0f, 10.0f, 5.0f };
    Parameter ampLevelDb      { "ampLevel", "Level", " dB", -12.0f, 12.0f, 0.0f };
    Switch    cabinetOn       { "cabinetOn", true };

    // These make the sound stereo. The octave, distortions and amp have a single input, as real ones do.
    Switch    modulationOn    { "modulationOn", false };
    Parameter modulationType  { "modulationType", "Type", "", 0.0f, 2.0f, 0.0f, { "Chorus", "Phaser", "Tremolo" } };
    Parameter modulationSpeed { "modulationSpeed", "Speed", "", 0.0f, 10.0f, 4.0f };
    Timing    modulationTiming { modulationSpeed, Timing::Kind::speed, "modulationSync", "modulationDivision", sixteenth, eightBars, quarter };
    Parameter modulationDepth { "modulationDepth", "Depth", "", 0.0f, 10.0f, 5.0f };

    Switch    delayOn         { "delayOn", false };
    Parameter delayMs         { "delayTime", "Time", " ms", 50.0f, Delay::longestMs, 480.0f };
    Timing    delayTiming { delayMs, Timing::Kind::milliseconds, "delaySync", "delayDivision", sixteenth, half, quarter };
    Parameter delayRepeats    { "delayRepeats", "Repeats", "", 0.0f, 10.0f, 5.0f };
    Parameter delayTone       { "delayTone", "Tone", "", 0.0f, 10.0f, 4.0f };
    Parameter delayMix        { "delayMix", "Mix", "", 0.0f, 10.0f, 3.0f };

    Switch    freezeOn        { "freezeOn", false }; // Not saved, since there'd be nothing to hold
    Parameter freezeLevelDb   { "freezeLevel", "Level", " dB", -24.0f, 6.0f, -6.0f };
    Parameter freezeFade      { "freezeFade", "Fade", " s", 0.0f, 10.0f, 1.0f };
    Timing    freezeTiming { freezeFade, Timing::Kind::seconds, "freezeSync", "freezeDivision", sixteenth, fourBars, oneBar };

    Parameter superHold       { "superFreezeHold", "Hold", " s", 0.5f, 60.0f, 8.0f };
    Timing    superHoldTiming { superHold, Timing::Kind::seconds, "superFreezeHoldSync", "superFreezeHoldDivision", quarter, sixteenBars, twoBars };
    Parameter superFade       { "superFreezeFade", "Fade", " s", 0.1f, 30.0f, 4.0f };
    Timing    superFadeTiming { superFade, Timing::Kind::seconds, "superFreezeFadeSync", "superFreezeFadeDivision", quarter, eightBars, oneBar };
    Parameter superLevelDb    { "superFreezeLevel", "Level", " dB", -24.0f, 6.0f, -6.0f };

    Switch    reverbOn        { "reverbOn", false };
    Parameter reverbSeconds   { "reverbDecay", "Decay", " s", 1.0f, 30.0f, 8.0f };
    Timing    reverbTiming { reverbSeconds, Timing::Kind::seconds, "reverbSync", "reverbDivision", half, fourBars, twoBars };
    Parameter reverbTone      { "reverbTone", "Tone", "", 0.0f, 10.0f, 4.0f };
    Parameter reverbMix       { "reverbMix", "Mix", "", 0.0f, 10.0f, 4.0f };

    Switch    tunerOn         { "tunerOn", false }; // silences the output, as a tuner pedal does. Not saved
    Switch    muted           { "muted", false };
    Parameter outputDb        { "outputLevel", "Level", " dB", -60.0f, 12.0f, -12.0f };

    /** Everything worth saving. */
    const std::vector<Parameter*> parameters {
        &inputTrimDb, &gateThresholdDb, &gateReleaseMs, &sustainAmount, &sustainLevelDb, &octaveDown, &octaveDry,
        &overdriveDrive, &overdriveTone, &overdriveLevelDb, &fuzzAmount, &fuzzTone, &fuzzLevelDb,
        &ampGain, &ampBass, &ampMid, &ampTreble, &ampPresence, &ampLevelDb,
        &modulationType, &modulationSpeed, &modulationDepth, &delayMs, &delayRepeats, &delayTone, &delayMix,
        &freezeLevelDb, &freezeFade, &superHold, &superFade, &superLevelDb, &reverbSeconds, &reverbTone, &reverbMix, &outputDb,
        &tempoBpm, &beatsPerBar, &gateTiming.division, &modulationTiming.division, &delayTiming.division, &freezeTiming.division, &superHoldTiming.division, &superFadeTiming.division, &reverbTiming.division };
    const std::vector<Switch*> switches {
        &gateOn, &sustainOn, &octaveOn, &overdriveOn, &fuzzOn, &ampOn, &cabinetOn,
        &modulationOn, &delayOn, &reverbOn, &muted,
        &gateTiming.synced, &modulationTiming.synced, &delayTiming.synced, &freezeTiming.synced, &superHoldTiming.synced, &superFadeTiming.synced, &reverbTiming.synced };
    const std::vector<Timing*> timings { &gateTiming, &modulationTiming, &delayTiming, &freezeTiming, &superHoldTiming, &superFadeTiming, &reverbTiming };

    Tempo tempo() const { return { 60.0f / tempoBpm.load(), static_cast<int> (std::lround (beatsPerBar.load())), beat.load() }; }
    /** Moves the count, for instance to 0 for the first beat of the first bar. */
    void setBeat (double newBeat) { wantedBeat = newBeat; }

    std::atomic<bool> gateOpen { false };

    /** Layers the sound of the moment on top of what the freeze pedal holds. */
    void addToFreeze() { addRequested = true; }
    std::atomic<int> freezeLayers { 0 };
    std::atomic<float> freezeSeconds { 0.0f }; // since it was stepped on

    /** Holds the sound of the moment as a new layer, which fades out by itself. */
    void triggerSuperFreeze() { superTriggered = true; }
    void clearSuperFreeze()   { superCleared = true; }
    std::atomic<int> superLayers { 0 };
    /** How long each layer still has at full strength, and fading. Both 0 for an unused place. */
    struct LayerLeft
    {
        std::atomic<float> hold { 0.0f }, fade { 0.0f };
    };
    std::array<LayerLeft, SuperFreeze::mostLayers> superLayersLeft;
    SampleFifo<32768> tunerFeed;

    /** The sound dips for a moment while the order changes. Every unit must be in it once, or it's ignored. */
    bool setOrder (const Order& newOrder)
    {
        unsigned seen = 0;
        for (auto unit : newOrder)
            seen |= static_cast<std::size_t> (unit) < numUnits ? 1u << static_cast<unsigned> (unit) : 0u;
        if (seen != (1u << numUnits) - 1)
            return false;
        wanted = pack (newOrder) | (wanted.load() & ~orderBits);
        return true;
    }

    /** Puts these on the board, in this order. The rest stay on the shelf, where they're silent whatever their switch says.
        The amp is always there. Returns false, and changes nothing, if it's missing or if something is in the list twice. */
    bool setBoard (const std::vector<Unit>& units)
    {
        std::uint64_t seen = 0;
        for (auto unit : units)
        {
            if (static_cast<std::size_t> (unit) >= numUnits || (seen & bitOf (unit)) != 0)
                return false;
            seen |= bitOf (unit);
        }
        if ((seen & bitOf (Unit::amp)) == 0)
            return false;
        wanted = pack (withTheRest (units)) | seen;
        return true;
    }

    /** What's on the board, in the order the signal passes through it. */
    std::vector<Unit> board() const
    {
        std::vector<Unit> units;
        for (auto unit : order())
            if (isOnBoard (unit))
                units.push_back (unit);
        return units;
    }

    bool isOnBoard (Unit unit) const { return (wanted.load() & bitOf (unit)) != 0; }

    /** Adds the units that are missing, each after the one it usually follows. */
    static Order withTheRest (std::vector<Unit> units)
    {
        for (std::size_t i = 0; i < numUnits; ++i)
            if (std::find (units.begin(), units.end(), usualOrder[i]) == units.end())
                units.insert (i == 0 ? units.begin() : std::find (units.begin(), units.end(), usualOrder[i - 1]) + 1, usualOrder[i]);
        Order o {};
        std::copy_n (units.begin(), numUnits, o.begin());
        return o;
    }

    Order order() const
    {
        const auto packed = wanted.load();
        Order o {};
        for (std::size_t i = 0; i < numUnits; ++i)
            o[i] = static_cast<Unit> ((packed >> (4 * i)) & 15u);
        return o;
    }

    void prepare (double sampleRate)
    {
        gate.prepare (sampleRate);
        for (auto& h : hiss)
            h.prepare (sampleRate);
        sustain.prepare (sampleRate);
        octave.prepare (sampleRate);
        cabinet.prepare (sampleRate);
        overdrive.prepare (4.0 * sampleRate);
        fuzz.prepare (4.0 * sampleRate);
        amp.prepare (4.0 * sampleRate);
        modulation.prepare (sampleRate);
        delay.prepare (sampleRate);
        freeze.prepare (sampleRate);
        superFreeze.prepare (sampleRate);
        reverb.prepare (sampleRate);
        rate = static_cast<float> (sampleRate);
        delayTail.prepare (sampleRate);
        reverbTail.prepare (sampleRate);
        frozen = false;
        freezeLevel = 0.0f;
        smoothing = static_cast<float> (1.0 - std::exp (-1.0 / (0.01 * sampleRate)));
        fadeStep = static_cast<float> (1.0 / (0.008 * sampleRate));
        trim = output = 0.0f; // fades in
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
            if (frozen)
                freezeSeconds = freezeSeconds.load() + static_cast<float> (count) / rate;
            processStep (in != nullptr ? in + start : nullptr, left != nullptr ? left + start : nullptr,
                         right != nullptr ? right + start : nullptr, count,
                         recordLeft != nullptr ? recordLeft + start : nullptr, recordRight != nullptr ? recordRight + start : nullptr);
        }
        gateOpen = gate.isOpen();
        for (std::size_t i = 0; i < superLayersLeft.size(); ++i)
        {
            const auto layer = superFreeze.left (i);
            superLayersLeft[i].hold = layer.hold;
            superLayersLeft[i].fade = layer.fade;
        }
    }

    /** Highest level since the last call. The input is measured before the trim, so it shows the soundcard's own level. */
    float takeInputPeak()  { return inputPeak.exchange (0.0f); }
    float takeOutputPeak() { return outputPeak.exchange (0.0f); }
    /** How hard the amp was driven since the last call, from 0 to about 1. */
    float takeAmpDrive()   { return ampDrive.exchange (0.0f); }

    /** Transparent up to -2 dBFS, then rounds off so that nothing leaves above full scale. */
    static float limit (float x)
    {
        constexpr float knee = 0.8f;
        const auto level = std::abs (x);
        if (level <= knee)
            return x;
        return std::copysign (knee + (1.0f - knee) * std::tanh ((level - knee) / (1.0f - knee)), x);
    }

private:
    static constexpr std::uint64_t orderBits = (std::uint64_t { 1 } << (4 * numUnits)) - 1;
    static constexpr std::uint64_t bitOf (Unit unit) { return std::uint64_t { 1 } << (4 * numUnits + static_cast<std::size_t> (unit)); }
    static constexpr std::uint64_t everything = ((std::uint64_t { 1 } << numUnits) - 1) << (4 * numUnits);

    /** Four bits a unit, the first one lowest, so that a whole order changes at once. Above them, a bit for each unit that's on the board. */
    static constexpr std::uint64_t pack (const Order& o)
    {
        std::uint64_t packed = 0;
        for (std::size_t i = 0; i < numUnits; ++i)
            packed |= static_cast<std::uint64_t> (o[i]) << (4 * i);
        return packed;
    }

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
        std::array<Unit, 3> units {};
        std::size_t size = 0;
        Oversampler oversampler;
        Fade fade;
    };

    static bool isDirt (Unit u) { return u == Unit::overdrive || u == Unit::fuzz || u == Unit::amp; }

    Fade& fadeOf (Unit dirt) { return dirt == Unit::overdrive ? overdriveFade : dirt == Unit::fuzz ? fuzzFade : ampFade; }

    void arrange()
    {
        arranged = wanted.load() & orderBits;
        for (std::size_t i = 0; i < numUnits; ++i)
            chain[i] = static_cast<Unit> ((arranged >> (4 * i)) & 15u);
        numGroups = 0;
        auto open = false;
        for (const auto unit : chain)
        {
            if (! isDirt (unit))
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
            g.units[g.size++] = unit;
            if (fadeOf (unit).isActive())
                g.fade = { true, 1.0f }; // there's silence to start in, so no need to fade in
            open = unit != Unit::amp; // the cabinet comes straight after the amp
        }
    }

    void updateSettings()
    {
        if (arrangeGain <= 0.0f)
            arrange();
        const auto onBoard = wanted.load();
        rearranging = (onBoard & orderBits) != arranged;
        const auto uses = [onBoard] (Unit unit, const Switch& on) { return (onBoard & bitOf (unit)) != 0 && on.load(); };

        gate.setThreshold (gateThresholdDb.load());
        gate.setRelease (1000.0f * gateTiming.seconds (now));

        gateFade.set (uses (Unit::gate, gateOn));
        if (sustainFade.set (uses (Unit::sustain, sustainOn)))     sustain.reset();
        if (octaveFade.set (uses (Unit::octave, octaveOn)))       octave.reset();
        if (overdriveFade.set (uses (Unit::overdrive, overdriveOn))) overdrive.reset();
        if (fuzzFade.set (uses (Unit::fuzz, fuzzOn)))           fuzz.reset();
        if (ampFade.set (uses (Unit::amp, ampOn)))             amp.reset();
        if (cabinetFade.set (cabinetOn.load()))     cabinet.reset();

        auto g = glides.begin();
        const auto next = [&g] (float target) { return (g++)->next (target); };
        const auto s1 = next (sustainAmount.load()), s2 = next (sustainLevelDb.load());
        const auto o1 = next (octaveDry.load()), o2 = next (octaveDown.load());
        const auto d1 = next (overdriveDrive.load()), d2 = next (overdriveTone.load()), d3 = next (overdriveLevelDb.load());
        const auto f1 = next (fuzzAmount.load()), f2 = next (fuzzTone.load()), f3 = next (fuzzLevelDb.load());
        const auto a1 = next (ampGain.load()), a2 = next (ampBass.load()), a3 = next (ampMid.load()), a4 = next (ampTreble.load()), a5 = next (ampPresence.load()), a6 = next (ampLevelDb.load());
        const auto m1 = next (modulationSpeed.load()), m2 = next (modulationDepth.load());
        const auto e1 = next (1000.0f * delayTiming.seconds (now)), e2 = next (delayRepeats.load()), e3 = next (delayTone.load()), e4 = next (delayMix.load());
        const auto r1 = next (reverbTiming.seconds (now)), r2 = next (reverbTone.load()), r3 = next (reverbMix.load());
        const auto z1 = next (freezeLevelDb.load()), z2 = next (superLevelDb.load());

        if (sustainFade.isActive())   sustain.set (s1, s2);
        if (octaveFade.isActive())    octave.set (0.1f * o1, 0.1f * o2);
        if (overdriveFade.isActive()) overdrive.set (d1, d2, d3);
        if (fuzzFade.isActive())      fuzz.set (f1, f2, f3);
        if (ampFade.isActive())       amp.set (a1, a2, a3, a4, a5, a6);

        if (modulationFade.set (uses (Unit::modulation, modulationOn))) modulation.reset();
        if (modulationFade.isActive())
        {
            modulation.set (static_cast<Modulation::Type> (std::lround (modulationType.load())), m1, m2);
            if (modulationTiming.synced.load())
            {
                const auto cycle = static_cast<double> (modulationTiming.beats (now.beatsPerBar));
                modulation.follow (cycle * static_cast<double> (now.beatSeconds), now.beat / cycle);
            }
        }

        // These two fade their input, not their output, so that they ring on when switched off.
        delayFade.set (uses (Unit::delay, delayOn));
        reverbFade.set (uses (Unit::reverb, reverbOn));
        const auto delayStarts = delayTail.set (delayFade.isActive());
        if (delayTail.isActive())
            delay.set (e1, e2, e3);
        if (delayStarts)
            delay.reset();
        if (reverbTail.set (reverbFade.isActive()))
            reverb.reset();
        if (reverbTail.isActive())
            reverb.set (r1, r2);
        delayWet = 0.1f * e4;
        reverbWet = 0.1f * r3;

        freezeGain = toGain (z1);
        const auto hold = uses (Unit::freeze, freezeOn);
        if (hold && ! frozen)
        {
            if (freezeLevel <= 0.0f)
                freeze.reset();
            freeze.capture();
            freezeSeconds = 0.0f;
        }
        if (addRequested.exchange (false) && hold && frozen)
            freeze.add();
        frozen = hold;

        superGain = toGain (z2);
        superFreeze.set (superHoldTiming.seconds (now), superFadeTiming.seconds (now));
        const auto superIsHere = (onBoard & bitOf (Unit::superFreeze)) != 0;
        if (superCleared.exchange (false) || ! superIsHere)
            superFreeze.release();
        if (superTriggered.exchange (false) && superIsHere)
            superFreeze.trigger();
        superLayers = superFreeze.layers();
        freezeLayers = hold ? freeze.layers() : 0;
        freezeStep = 1.0f / (std::max (0.05f, freezeTiming.seconds (now)) * rate);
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
        for (std::size_t i = 0; i < numUnits; ++i)
        {
            if (! isDirt (chain[i]))
            {
                processUnit (chain[i], numSamples);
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
            active = active || fadeOf (g.units[i]).isActive();
        if (g.fade.set (active))
            g.oversampler.reset();

        forEach (numSamples, g.fade, [&] (Stereo s)
        {
            for (std::size_t i = 0; i < g.size; ++i)
                fadeOf (g.units[i]).advance (fadeStep);
            return both (g.oversampler.process (middle (s), [&] (float x)
            {
                for (std::size_t i = 0; i < g.size; ++i)
                {
                    const auto& fade = fadeOf (g.units[i]);
                    if (! fade.isActive())
                        continue;
                    const auto wet = g.units[i] == Unit::overdrive ? overdrive.process (x)
                                   : g.units[i] == Unit::fuzz      ? fuzz.process (x)
                                                                   : amp.process (x);
                    x = fade.blend (x, wet);
                }
                return x;
            }));
        });
    }

    void processUnit (Unit unit, int numSamples)
    {
        switch (unit)
        {
            case Unit::gate:
                forEach (numSamples, gateFade, [this] (Stereo s)
                {
                    const auto resting = ! gate.isOpen();
                    s = { hiss[0].process (s.left, resting), hiss[1].process (s.right, resting) };
                    const auto gain = gate.gainFor (middle (s));
                    return Stereo { s.left * gain, s.right * gain };
                });
                break;

            case Unit::sustain:
                forEach (numSamples, sustainFade, [this] (Stereo s)
                {
                    const auto gain = sustain.gainFor (middle (s));
                    return Stereo { s.left * gain, s.right * gain };
                });
                break;

            case Unit::octave:
                forEach (numSamples, octaveFade, [this] (Stereo s) { return both (octave.process (middle (s))); });
                break;

            case Unit::modulation:
                forEach (numSamples, modulationFade, [this] (Stereo s) { return modulation.process (middle (s)); });
                break;

            case Unit::freeze:
                for (int i = 0; i < numSamples; ++i)
                {
                    auto& s = block[static_cast<std::size_t> (i)];
                    freeze.listen (middle (s));
                    freezeLevel = frozen ? std::min (1.0f, freezeLevel + freezeStep) : std::max (0.0f, freezeLevel - freezeStep);
                    if (freezeLevel > 0.0f)
                        s = add (s, freeze.process(), freezeLevel * freezeGain);
                }
                break;

            case Unit::superFreeze:
                for (int i = 0; i < numSamples; ++i)
                {
                    auto& s = block[static_cast<std::size_t> (i)];
                    superFreeze.listen (middle (s));
                    if (superFreeze.isActive())
                        s = add (s, superFreeze.process(), superGain);
                }
                break;

            case Unit::delay:
                ringOn (numSamples, delay, delayFade, delayTail, delayWet);
                break;

            case Unit::reverb:
                ringOn (numSamples, reverb, reverbFade, reverbTail, reverbWet);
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

    NoiseGate gate;
    std::array<HissFilter, 2> hiss;
    Sustain sustain;
    Octave octave;
    Overdrive overdrive;
    Fuzz fuzz;
    Amp amp;
    Cabinet cabinet;
    Modulation modulation;
    Delay delay;
    Freeze freeze;
    SuperFreeze superFreeze;
    Reverb reverb;

    Fade gateFade, sustainFade, octaveFade, overdriveFade, fuzzFade, ampFade, cabinetFade, modulationFade, delayFade, reverbFade;
    Tail delayTail, reverbTail;

    static constexpr std::size_t stepLength = 32;
    std::array<Stereo, stepLength> block;
    Order chain = usualOrder;
    std::array<DirtGroup, 3> groups;
    std::size_t numGroups = 0;
    std::atomic<std::uint64_t> wanted { pack (usualOrder) | everything };
    std::uint64_t arranged = 0;
    bool rearranging = false;
    float arrangeGain = 1.0f;
    std::array<Glide, 27> glides;
    std::atomic<bool> addRequested { false }, superTriggered { false }, superCleared { false };
    bool frozen = false;
    Tempo now;
    std::atomic<double> beat { 0.0 }, wantedBeat { -1.0 };
    float rate = 44100.0f, freezeLevel = 0.0f, freezeGain = 1.0f, superGain = 1.0f, freezeStep = 0.0f, delayWet = 0.0f, reverbWet = 0.0f;
    float smoothing = 0.0f, fadeStep = 0.0f, trim = 0.0f, output = 0.0f;
    std::atomic<float> inputPeak { 0.0f }, outputPeak { 0.0f }, ampDrive { 0.0f };
};
} // namespace rack
