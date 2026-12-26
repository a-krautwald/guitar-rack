#pragma once

#include <array>
#include <atomic>
#include <cstddef>

namespace rack
{
/** Lock-free queue from the audio thread to one reader. Drops samples when full. */
template <std::size_t Capacity>
class SampleFifo
{
    static_assert ((Capacity & (Capacity - 1)) == 0, "Capacity must be a power of two");

public:
    void push (float x)
    {
        const auto w = writeIndex.load (std::memory_order_relaxed);
        if (w - readIndex.load (std::memory_order_acquire) >= Capacity)
            return;

        data[w & (Capacity - 1)] = x;
        writeIndex.store (w + 1, std::memory_order_release);
    }

    bool pop (float& x)
    {
        const auto r = readIndex.load (std::memory_order_relaxed);
        if (r == writeIndex.load (std::memory_order_acquire))
            return false;

        x = data[r & (Capacity - 1)];
        readIndex.store (r + 1, std::memory_order_release);
        return true;
    }

private:
    std::array<float, Capacity> data {};
    std::atomic<std::size_t> writeIndex { 0 }, readIndex { 0 };
};
} // namespace rack
