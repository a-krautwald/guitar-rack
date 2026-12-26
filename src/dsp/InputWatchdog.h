#pragma once

#include <algorithm>
#include <atomic>
#include <functional>

namespace rack
{
/** Notices when a soundcard stops delivering live input while still appearing to be open.

    A real input always carries a little noise, so blocks that repeat exactly, silence
    included, mean that nothing new is arriving.
*/
class InputWatchdog
{
public:
    /** Audio thread. */
    void blockArrived (const float* in, int numSamples)
    {
        blocks.fetch_add (1, std::memory_order_relaxed);
        if (in == nullptr || numSamples <= 0)
            return;

        float sum = 0.0f;
        for (int i = 0; i < numSamples; ++i)
            sum += in[i] * static_cast<float> (1 + (i & 7));

        if (std::equal_to<float>{} (sum, lastSum)) // exact on purpose
        {
            repeated.fetch_add (numSamples, std::memory_order_relaxed);
        }
        else
        {
            repeated.store (0, std::memory_order_relaxed);
            live.store (true, std::memory_order_relaxed);
        }
        lastSum = sum;
    }

    /** UI thread, at a steady rate. Returns true when the soundcard should be restarted.
        Waits longer after each attempt, so a card that stays dead isn't restarted constantly. */
    bool shouldRestart (double secondsSinceLastCall, double sampleRate)
    {
        const auto count = blocks.load (std::memory_order_relaxed);
        stalled = count == lastCount ? stalled + secondsSinceLastCall : 0.0;
        lastCount = count;
        sinceRestart += secondsSinceLastCall;

        const auto frozen = live.load (std::memory_order_relaxed)
                            && repeated.load (std::memory_order_relaxed) > static_cast<int> (1.5 * sampleRate);
        if (stalled < 1.5 && ! frozen)
        {
            if (sinceRestart > 60.0)
                wait = firstWait;
            return false;
        }

        if (sinceRestart < wait)
            return false;

        wait = std::min (60.0, wait * 2.0);
        restarted();
        return true;
    }

    /** UI thread, whenever a soundcard is opened. */
    void restarted()
    {
        stalled = sinceRestart = 0.0;
        repeated = 0;
        live = false;
    }

private:
    static constexpr double firstWait = 3.0;

    std::atomic<unsigned> blocks { 0 };
    std::atomic<int> repeated { 0 };
    std::atomic<bool> live { false };
    float lastSum = 0.0f;       // audio thread
    unsigned lastCount = 0;     // UI thread from here on
    double stalled = 0.0, sinceRestart = 1.0e6, wait = firstWait;
};
} // namespace rack
