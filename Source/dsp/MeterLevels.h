#pragma once

// Plain C++20, no JUCE: written by the audio thread, read by the UI.

#include <algorithm>
#include <atomic>

namespace bokehwash
{

/** Levels for the UI's LEDs and meters. The audio thread pushes once per block; the UI takes them at its own
    frame rate. Peaks accumulate (the largest since the last take), so no short hit is missed between frames.
    Lock-free and allocation-free on both sides. take() resets the values, so there must be a single reader (the
    rack's frame timer), which shares each snapshot with everything that shows it. */
class MeterLevels
{
public:
    static_assert(std::atomic<float>::is_always_lock_free);

    /** Audio thread: the block's peaks (linear gain) and the compressor's current gain reduction (dB, >= 0). */
    void push(float inputPeak, float outputPeakLeft, float outputPeakRight, float gainReductionDb) noexcept
    {
        raiseTo(input, inputPeak);
        raiseTo(outputLeft, outputPeakLeft);
        raiseTo(outputRight, outputPeakRight);
        raiseTo(gainReduction, gainReductionDb);
    }

    struct Snapshot
    {
        float inputPeak = 0.0f;
        float outputPeakLeft = 0.0f;
        float outputPeakRight = 0.0f;
        float gainReductionDb = 0.0f;
    };

    /** UI thread, single reader: the largest values pushed since the previous take, and resets them. */
    [[nodiscard]] Snapshot take() noexcept
    {
        return { input.exchange(0.0f, std::memory_order_relaxed), outputLeft.exchange(0.0f, std::memory_order_relaxed),
                 outputRight.exchange(0.0f, std::memory_order_relaxed),
                 gainReduction.exchange(0.0f, std::memory_order_relaxed) };
    }

private:
    static void raiseTo(std::atomic<float>& slot, float value) noexcept
    {
        auto current = slot.load(std::memory_order_relaxed);
        while (value > current && !slot.compare_exchange_weak(current, value, std::memory_order_relaxed))
        {
        }
    }

    std::atomic<float> input{ 0.0f };
    std::atomic<float> outputLeft{ 0.0f };
    std::atomic<float> outputRight{ 0.0f };
    std::atomic<float> gainReduction{ 0.0f };
};

} // namespace bokehwash
