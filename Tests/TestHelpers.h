#pragma once

#include <algorithm>
#include <cmath>
#include <random>
#include <vector>

namespace bokehwash::test
{

struct StereoBuffer
{
    explicit StereoBuffer(std::size_t numSamples) : left(numSamples, 0.0f), right(numSamples, 0.0f) {}

    std::vector<float> left;
    std::vector<float> right;
};

inline void fillNoise(StereoBuffer& buffer, std::mt19937& rng, float amplitude = 0.5f)
{
    std::uniform_real_distribution<float> dist(-amplitude, amplitude);
    for (std::size_t i = 0; i < buffer.left.size(); ++i)
    {
        buffer.left[i] = dist(rng);
        buffer.right[i] = dist(rng);
    }
}

inline bool allFinite(const std::vector<float>& samples)
{
    return std::all_of(samples.begin(), samples.end(), [](float x) { return std::isfinite(x); });
}

inline float peak(const std::vector<float>& samples, std::size_t begin = 0)
{
    float result = 0.0f;
    for (std::size_t i = begin; i < samples.size(); ++i)
        result = std::max(result, std::abs(samples[i]));
    return result;
}

} // namespace bokehwash::test
