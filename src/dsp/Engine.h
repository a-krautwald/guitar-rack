#pragma once

#include "Drive.h"
#include "Freeze.h"
#include "HissFilter.h"
#include "NoiseGate.h"
#include "Octave.h"
#include "Parameter.h"
#include "SampleFifo.h"
#include "Space.h"
#include "Sustain.h"

#include <vector>

namespace rack
{
/** Everything between the guitar input and the speakers, in signal order. */
class Engine
{
public:
    Parameter inputTrimDb     { "inputTrim", "Trim", " dB", -12.0f, 24.0f, 0.0f };

    Switch    gateOn          { "gateOn", true };
    Parameter gateThresholdDb { "gateThreshold", "Threshold", " dB", -80.0f, -20.0f, -60.0f };
    Parameter gateReleaseMs   { "gateRelease", "Release", " ms", 20.0f, 1000.0f, 200.0f };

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
    Switch    cabinetOn       { "cabinetOn", true };

    // From here on the sound is stereo.
    Switch    modulationOn    { "modulationOn", false };
    Parameter modulationType  { "modulationType", "Type", "", 0.0f, 2.0f, 0.0f, { "Chorus", "Phaser", "Tremolo" } };
    Parameter modulationSpeed { "modulationSpeed", "Speed", "", 0.0f, 10.0f, 4.0f };
    Parameter modulationDepth { "modulationDepth", "Depth", "", 0.0f, 10.0f, 5.0f };

    Switch    delayOn         { "delayOn", false };
    Parameter delayMs         { "delayTime", "Time", " ms", 50.0f, Delay::longestMs, 480.0f };
    Parameter delayRepeats    { "delayRepeats", "Repeats", "", 0.0f, 10.0f, 5.0f };
    Parameter delayTone       { "delayTone", "Tone", "", 0.0f, 10.0f, 4.0f };
    Parameter delayMix        { "delayMix", "Mix", "", 0.0f, 10.0f, 3.0f };

    Switch    freezeOn        { "freezeOn", false }; // Not saved, since there'd be nothing to hold
    Parameter freezeLevelDb   { "freezeLevel", "Level", " dB", -24.0f, 6.0f, -6.0f };
    Parameter freezeFade      { "freezeFade", "Fade", " s", 0.0f, 10.0f, 1.0f };

    Switch    reverbOn        { "reverbOn", false };
    Parameter reverbSeconds   { "reverbDecay", "Decay", " s", 1.0f, 30.0f, 8.0f };
    Parameter reverbTone      { "reverbTone", "Tone", "", 0.0f, 10.0f, 4.0f };
    Parameter reverbMix       { "reverbMix", "Mix", "", 0.0f, 10.0f, 4.0f };

    Switch    tunerOn         { "tunerOn", false }; // silences the output, as a tuner pedal does. Not saved
    Switch    muted           { "muted", false };
    Parameter outputDb        { "outputLevel", "Level", " dB", -60.0f, 12.0f, -12.0f };

    /** Everything worth saving. */
    const std::vector<Parameter*> parameters {
        &inputTrimDb, &gateThresholdDb, &gateReleaseMs, &sustainAmount, &sustainLevelDb, &octaveDown, &octaveDry,
        &overdriveDrive, &overdriveTone, &overdriveLevelDb, &fuzzAmount, &fuzzTone, &fuzzLevelDb,
        &ampGain, &ampBass, &ampMid, &ampTreble, &ampPresence,
        &modulationType, &modulationSpeed, &modulationDepth, &delayMs, &delayRepeats, &delayTone, &delayMix,
        &freezeLevelDb, &freezeFade, &reverbSeconds, &reverbTone, &reverbMix, &outputDb };
    const std::vector<Switch*> switches {
        &gateOn, &sustainOn, &octaveOn, &overdriveOn, &fuzzOn, &ampOn, &cabinetOn,
        &modulationOn, &delayOn, &reverbOn, &muted };

    std::atomic<bool> gateOpen { false };
    SampleFifo<32768> tunerFeed;

    void prepare (double sampleRate)
    {
        gate.prepare (sampleRate);
        hiss.prepare (sampleRate);
        sustain.prepare (sampleRate);
        octave.prepare (sampleRate);
        cabinet.prepare (sampleRate);
        oversampler.reset();
        overdrive.prepare (4.0 * sampleRate);
        fuzz.prepare (4.0 * sampleRate);
        amp.prepare (4.0 * sampleRate);
        modulation.prepare (sampleRate);
        delay.prepare (sampleRate);
        freeze.prepare (sampleRate);
        reverb.prepare (sampleRate);
        rate = static_cast<float> (sampleRate);
        delayTail.prepare (sampleRate);
        reverbTail.prepare (sampleRate);
        frozen = false;
        freezeLevel = 0.0f;
        smoothing = static_cast<float> (1.0 - std::exp (-1.0 / (0.01 * sampleRate)));
        fadeStep = static_cast<float> (1.0 / (0.008 * sampleRate));
        trim = output = 0.0f; // fades in
    }

    /** The recording buffers, if given, get the sound before the output level and mute, so those don't affect recordings. */
    void process (const float* in, float* left, float* right, int numSamples, float* recordLeft = nullptr, float* recordRight = nullptr)
    {
        // Knobs take effect in small steps rather than once per block, so turning them doesn't zip.
        constexpr int step = 32;
        for (int start = 0; start < numSamples; start += step)
        {
            const auto count = std::min (step, numSamples - start);
            updateSettings();
            processStep (in != nullptr ? in + start : nullptr, left != nullptr ? left + start : nullptr,
                         right != nullptr ? right + start : nullptr, count,
                         recordLeft != nullptr ? recordLeft + start : nullptr, recordRight != nullptr ? recordRight + start : nullptr);
        }
        gateOpen = gate.isOpen();
    }

    /** Highest level since the last call. The input is measured before the trim, so it shows the soundcard's own level. */
    float takeInputPeak()  { return inputPeak.exchange (0.0f); }
    float takeOutputPeak() { return outputPeak.exchange (0.0f); }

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
        float next (const Parameter& p)
        {
            const auto target = p.load();
            value = started ? value + 0.08f * (target - value) : target;
            started = true;
            return value;
        }
        float value = 0.0f;
        bool started = false;
    };

    void updateSettings()
    {
        gate.setThreshold (gateThresholdDb.load());
        gate.setRelease (gateReleaseMs.load());

        gateFade.set (gateOn.load());
        if (sustainFade.set (sustainOn.load()))     sustain.reset();
        if (octaveFade.set (octaveOn.load()))       octave.reset();
        if (overdriveFade.set (overdriveOn.load())) overdrive.reset();
        if (fuzzFade.set (fuzzOn.load()))           fuzz.reset();
        if (ampFade.set (ampOn.load()))             amp.reset();
        if (cabinetFade.set (cabinetOn.load()))     cabinet.reset();

        auto g = glides.begin();
        const auto next = [&g] (const Parameter& p) { return (g++)->next (p); };
        const auto s1 = next (sustainAmount), s2 = next (sustainLevelDb);
        const auto o1 = next (octaveDry), o2 = next (octaveDown);
        const auto d1 = next (overdriveDrive), d2 = next (overdriveTone), d3 = next (overdriveLevelDb);
        const auto f1 = next (fuzzAmount), f2 = next (fuzzTone), f3 = next (fuzzLevelDb);
        const auto a1 = next (ampGain), a2 = next (ampBass), a3 = next (ampMid), a4 = next (ampTreble), a5 = next (ampPresence);
        const auto m1 = next (modulationSpeed), m2 = next (modulationDepth);
        const auto e1 = next (delayMs), e2 = next (delayRepeats), e3 = next (delayTone), e4 = next (delayMix);
        const auto r1 = next (reverbSeconds), r2 = next (reverbTone), r3 = next (reverbMix);
        const auto z1 = next (freezeLevelDb);

        if (sustainFade.isActive())   sustain.set (s1, s2);
        if (octaveFade.isActive())    octave.set (0.1f * o1, 0.1f * o2);
        if (overdriveFade.isActive()) overdrive.set (d1, d2, d3);
        if (fuzzFade.isActive())      fuzz.set (f1, f2, f3);
        if (ampFade.isActive())       amp.set (a1, a2, a3, a4, a5);

        if (modulationFade.set (modulationOn.load())) modulation.reset();
        if (modulationFade.isActive())
            modulation.set (static_cast<Modulation::Type> (std::lround (modulationType.load())), m1, m2);

        // These two fade their input, not their output, so that they ring on when switched off.
        delayFade.set (delayOn.load());
        reverbFade.set (reverbOn.load());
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
        const auto hold = freezeOn.load();
        if (hold && ! frozen)
        {
            if (freezeLevel <= 0.0f)
                freeze.reset();
            freeze.capture();
        }
        frozen = hold;
        freezeStep = 1.0f / (std::max (0.05f, freezeFade.load()) * rate);
    }

    void processStep (const float* in, float* left, float* right, int numSamples, float* recordLeft, float* recordRight)
    {
        const auto trimTarget = toGain (inputTrimDb.load());
        const auto outputTarget = muted.load() || tunerOn.load() ? 0.0f : toGain (outputDb.load());
        const auto dirty = overdriveFade.isActive() || fuzzFade.isActive() || ampFade.isActive();
        float inPeak = 0.0f, outPeak = 0.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            auto x = in != nullptr ? in[i] : 0.0f;
            if (! std::isfinite (x))
                x = 0.0f;

            inPeak = std::max (inPeak, std::abs (x));
            tunerFeed.push (x);

            trim += smoothing * (trimTarget - trim);
            output += smoothing * (outputTarget - output);
            for (auto* f : { &gateFade, &sustainFade, &octaveFade, &overdriveFade, &fuzzFade, &ampFade, &cabinetFade,
                             &modulationFade, &delayFade, &reverbFade })
                f->advance (fadeStep);

            // Before the trim, so that turning it doesn't change how loud the noise seems.
            const auto gated = gate.process (trim * hiss.process (x, ! gate.isOpen()));
            x = gateFade.blend (trim * x, gated);

            if (sustainFade.isActive())
                x = sustainFade.blend (x, sustain.process (x));
            if (octaveFade.isActive())
                x = octaveFade.blend (x, octave.process (x));

            // The oversampler always runs, since its short delay would otherwise come and go with the pedals.
            x = oversampler.process (x, [this, dirty] (float s)
            {
                if (! dirty)
                    return s;
                if (overdriveFade.isActive())
                    s = overdriveFade.blend (s, overdrive.process (s));
                if (fuzzFade.isActive())
                    s = fuzzFade.blend (s, fuzz.process (s));
                if (ampFade.isActive())
                    s = ampFade.blend (s, amp.process (s));
                return s;
            });

            if (cabinetFade.isActive())
                x = cabinetFade.blend (x, cabinet.process (x));

            Stereo s { x, x };
            if (modulationFade.isActive())
            {
                const auto wet = modulation.process (x);
                s = { modulationFade.blend (x, wet.left), modulationFade.blend (x, wet.right) };
            }

            freeze.listen (0.5f * (s.left + s.right));
            freezeLevel = frozen ? std::min (1.0f, freezeLevel + freezeStep) : std::max (0.0f, freezeLevel - freezeStep);
            if (freezeLevel > 0.0f)
                s = add (s, freeze.process(), freezeLevel * freezeGain);

            if (delayTail.isActive())
            {
                const auto echoes = delay.process ({ s.left * delayFade.mix, s.right * delayFade.mix });
                delayTail.heard (echoes);
                s = mix (s, echoes, delayWet, delayFade.mix);
            }
            if (reverbTail.isActive())
            {
                const auto hall = reverb.process ({ s.left * reverbFade.mix, s.right * reverbFade.mix });
                reverbTail.heard (hall);
                s = mix (s, hall, reverbWet, reverbFade.mix);
            }

            if (recordLeft != nullptr)  recordLeft[i] = limit (s.left);
            if (recordRight != nullptr) recordRight[i] = limit (s.right);
            const Stereo y { limit (s.left * output), limit (s.right * output) };
            outPeak = std::max (outPeak, std::max (std::abs (y.left), std::abs (y.right)));
            if (left != nullptr)  left[i] = y.left;
            if (right != nullptr) right[i] = y.right;
        }

        raise (inputPeak, inPeak);
        raise (outputPeak, outPeak);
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
    HissFilter hiss;
    Sustain sustain;
    Octave octave;
    Oversampler oversampler;
    Overdrive overdrive;
    Fuzz fuzz;
    Amp amp;
    Cabinet cabinet;
    Modulation modulation;
    Delay delay;
    Freeze freeze;
    Reverb reverb;

    Fade gateFade, sustainFade, octaveFade, overdriveFade, fuzzFade, ampFade, cabinetFade, modulationFade, delayFade, reverbFade;
    Tail delayTail, reverbTail;
    std::array<Glide, 25> glides;
    bool frozen = false;
    float rate = 44100.0f, freezeLevel = 0.0f, freezeGain = 1.0f, freezeStep = 0.0f, delayWet = 0.0f, reverbWet = 0.0f;
    float smoothing = 0.0f, fadeStep = 0.0f, trim = 0.0f, output = 0.0f;
    std::atomic<float> inputPeak { 0.0f }, outputPeak { 0.0f };
};
} // namespace rack
