#pragma once

#include <algorithm>
#include <cstdint>
#include <vector>

namespace bokehwash
{

/** Power-of-two circular buffer. Memory is allocated only in prepare().

    Convention: read first, then push. A delay of d samples returns the
    sample that was pushed d calls to push() ago (d >= 1). */
class DelayLine
{
public:
    void prepare(int maxDelaySamples)
    {
        std::uint32_t size = 1;
        while (size < static_cast<std::uint32_t>(maxDelaySamples) + 4u)
            size <<= 1u;

        buffer.assign(size, 0.0f);
        mask = size - 1u;
        writeIndex = 0;
    }

    void clear() noexcept { std::fill(buffer.begin(), buffer.end(), 0.0f); }

    void push(float sample) noexcept
    {
        buffer[writeIndex] = sample;
        writeIndex = (writeIndex + 1u) & mask;
    }

    [[nodiscard]] float read(int delaySamples) const noexcept
    {
        return buffer[(writeIndex - static_cast<std::uint32_t>(delaySamples)) & mask];
    }

    /** 4-point, 3rd-order Hermite interpolated read. delaySamples is clamped to >= 2. */
    [[nodiscard]] float readHermite(float delaySamples) const noexcept
    {
        const auto maxDelay = static_cast<float>(mask) - 3.0f;
        const auto d = std::clamp(delaySamples, 2.0f, maxDelay);
        const auto whole = static_cast<int>(d);
        const auto frac = d - static_cast<float>(whole);

        const auto xm1 = read(whole - 1);
        const auto x0 = read(whole);
        const auto x1 = read(whole + 1);
        const auto x2 = read(whole + 2);

        const auto c1 = 0.5f * (x1 - xm1);
        const auto c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
        const auto c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * frac + c2) * frac + c1) * frac + x0;
    }

private:
    std::vector<float> buffer;
    std::uint32_t mask = 0;
    std::uint32_t writeIndex = 0;
};

} // namespace bokehwash
