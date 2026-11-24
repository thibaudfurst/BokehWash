#pragma once

#include <algorithm>
#include <cmath>
#include <functional>

namespace bokehwash
{

/** Linear ramp between parameter values. Real-time safe: no allocation, no locks. */
class LinearSmoother
{
public:
    void reset(double sampleRate, double rampSeconds) noexcept
    {
        rampLength = std::max(1, static_cast<int>(std::lround(sampleRate * rampSeconds)));
        setCurrentAndTarget(target);
    }

    void setCurrentAndTarget(float value) noexcept
    {
        current = value;
        target = value;
        countdown = 0;
        step = 0.0f;
    }

    void setTarget(float value) noexcept
    {
        // Exact on purpose: only an identical target skips restarting the ramp.
        if (std::equal_to<>{}(value, target))
            return;

        target = value;
        countdown = rampLength;
        step = (target - current) / static_cast<float>(countdown);
    }

    float next() noexcept
    {
        if (countdown <= 0)
            return target;

        --countdown;
        current = countdown == 0 ? target : current + step;
        return current;
    }

    /** Ends any ramp in progress: the value jumps to the target. */
    void snapToTarget() noexcept { setCurrentAndTarget(target); }

    [[nodiscard]] float getTarget() const noexcept { return target; }
    [[nodiscard]] float getCurrent() const noexcept { return current; }
    [[nodiscard]] bool isSmoothing() const noexcept { return countdown > 0; }

private:
    float current = 0.0f;
    float target = 0.0f;
    float step = 0.0f;
    int countdown = 0;
    int rampLength = 1;
};

} // namespace bokehwash
