#pragma once

#include "Drive.h"
#include "NoiseGate.h"
#include "Octave.h"
#include "Parameter.h"
#include "SampleFifo.h"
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
    Switch    cabinetOn       { "cabinetOn", true };

    Switch    tunerOn         { "tunerOn", false }; // silences the output, as a tuner pedal does. Not saved
    Switch    muted           { "muted", false };
    Parameter outputDb        { "outputLevel", "Level", " dB", -60.0f, 12.0f, -12.0f };

    /** Everything worth saving. */
    const std::vector<Parameter*> parameters {
        &inputTrimDb, &gateThresholdDb, &gateReleaseMs, &sustainAmount, &sustainLevelDb, &octaveDown, &octaveDry,
        &overdriveDrive, &overdriveTone, &overdriveLevelDb, &fuzzAmount, &fuzzTone, &fuzzLevelDb,
        &ampGain, &ampBass, &ampMid, &ampTreble, &outputDb };
    const std::vector<Switch*> switches {
        &gateOn, &sustainOn, &octaveOn, &overdriveOn, &fuzzOn, &ampOn, &cabinetOn, &muted };

    std::atomic<bool> gateOpen { false };
    SampleFifo<32768> tunerFeed;

    void prepare (double sampleRate)
    {
        gate.prepare (sampleRate);
        sustain.prepare (sampleRate);
        octave.prepare (sampleRate);
        cabinet.prepare (sampleRate);
        oversampler.reset();
        overdrive.prepare (4.0 * sampleRate);
        fuzz.prepare (4.0 * sampleRate);
        amp.prepare (4.0 * sampleRate);
        smoothing = static_cast<float> (1.0 - std::exp (-1.0 / (0.01 * sampleRate)));
        fadeStep = static_cast<float> (1.0 / (0.008 * sampleRate));
        trim = output = 0.0f; // fades in
    }

    /** `recording`, if given, gets the sound before the output level and mute, so those don't affect recordings. */
    void process (const float* in, float* left, float* right, int numSamples, float* recording = nullptr)
    {
        // Knobs take effect in small steps rather than once per block, so turning them doesn't zip.
        constexpr int step = 32;
        for (int start = 0; start < numSamples; start += step)
        {
            const auto count = std::min (step, numSamples - start);
            updateSettings();
            processStep (in != nullptr ? in + start : nullptr, left != nullptr ? left + start : nullptr,
                         right != nullptr ? right + start : nullptr, count, recording != nullptr ? recording + start : nullptr);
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
        const auto a1 = next (ampGain), a2 = next (ampBass), a3 = next (ampMid), a4 = next (ampTreble);

        if (sustainFade.isActive())   sustain.set (s1, s2);
        if (octaveFade.isActive())    octave.set (0.1f * o1, 0.1f * o2);
        if (overdriveFade.isActive()) overdrive.set (d1, d2, d3);
        if (fuzzFade.isActive())      fuzz.set (f1, f2, f3);
        if (ampFade.isActive())       amp.set (a1, a2, a3, a4);
    }

    void processStep (const float* in, float* left, float* right, int numSamples, float* recording)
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
            for (auto* f : { &gateFade, &sustainFade, &octaveFade, &overdriveFade, &fuzzFade, &ampFade, &cabinetFade })
                f->advance (fadeStep);

            x *= trim;
            const auto gated = gate.process (x);
            x = gateFade.blend (x, gated);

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

            const auto y = limit (x * output);
            if (recording != nullptr)
                recording[i] = limit (x);
            outPeak = std::max (outPeak, std::abs (y));

            if (left != nullptr)  left[i] = y;
            if (right != nullptr) right[i] = y;
        }

        raise (inputPeak, inPeak);
        raise (outputPeak, outPeak);
    }

    static float toGain (float db) { return std::pow (10.0f, db / 20.0f); }

    static void raise (std::atomic<float>& peak, float value)
    {
        auto current = peak.load();
        while (value > current && ! peak.compare_exchange_weak (current, value)) {}
    }

    NoiseGate gate;
    Sustain sustain;
    Octave octave;
    Oversampler oversampler;
    Overdrive overdrive;
    Fuzz fuzz;
    Amp amp;
    Cabinet cabinet;

    Fade gateFade, sustainFade, octaveFade, overdriveFade, fuzzFade, ampFade, cabinetFade;
    std::array<Glide, 14> glides;
    float smoothing = 0.0f, fadeStep = 0.0f, trim = 0.0f, output = 0.0f;
    std::atomic<float> inputPeak { 0.0f }, outputPeak { 0.0f };
};
} // namespace rack
