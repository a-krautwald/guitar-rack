#pragma once

#include "NoiseGate.h"
#include "SampleFifo.h"

#include <atomic>
#include <cmath>

namespace rack
{
/** Everything between the guitar input and the speakers. The atomics may be set from any thread. */
class Engine
{
public:
    std::atomic<float> inputTrimDb { 0.0f };
    std::atomic<float> outputDb { -12.0f };
    std::atomic<bool> muted { false };

    std::atomic<bool> tunerOn { false }; // silences the output, as a tuner pedal does

    std::atomic<bool> gateOn { true };
    std::atomic<float> gateThresholdDb { -60.0f };
    std::atomic<float> gateReleaseMs { 200.0f };

    std::atomic<bool> gateOpen { false };
    SampleFifo<32768> tunerFeed;

    void prepare (double sampleRate)
    {
        gate.prepare (sampleRate);
        smoothing = static_cast<float> (1.0 - std::exp (-1.0 / (0.01 * sampleRate)));
        trim = output = 0.0f; // fades in
    }

    /** `recording`, if given, gets the sound before the output level and mute, so those don't affect recordings. */
    void process (const float* in, float* left, float* right, int numSamples, float* recording = nullptr)
    {
        gate.setThreshold (gateThresholdDb.load());
        gate.setRelease (gateReleaseMs.load());
        const auto useGate = gateOn.load();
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
            output += smoothing * (outputTarget - output);

            x *= trim;
            const auto gated = gate.process (x);
            const auto processed = useGate ? gated : x;
            const auto y = limit (processed * output);
            if (recording != nullptr)
                recording[i] = limit (processed);
            outPeak = std::max (outPeak, std::abs (y));

            if (left != nullptr)  left[i] = y;
            if (right != nullptr) right[i] = y;
        }

        gateOpen = gate.isOpen();
        raise (inputPeak, inPeak);
        raise (outputPeak, outPeak);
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
    static float toGain (float db) { return std::pow (10.0f, db / 20.0f); }

    static void raise (std::atomic<float>& peak, float value)
    {
        auto current = peak.load();
        while (value > current && ! peak.compare_exchange_weak (current, value)) {}
    }

    NoiseGate gate;
    float smoothing = 0.0f, trim = 0.0f, output = 0.0f;
    std::atomic<float> inputPeak { 0.0f }, outputPeak { 0.0f };
};
} // namespace rack
