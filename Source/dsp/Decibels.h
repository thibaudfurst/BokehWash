#pragma once

#include <algorithm>
#include <cmath>

namespace bokehwash
{

[[nodiscard]] inline float dbToGain(float db) noexcept
{
    return std::pow(10.0f, db * 0.05f);
}

/** Gains below 1e-9 (-180 dB) are clamped so silence never yields -inf. */
[[nodiscard]] inline float gainToDb(float gain) noexcept
{
    return 20.0f * std::log10(std::max(gain, 1.0e-9f));
}

} // namespace bokehwash
