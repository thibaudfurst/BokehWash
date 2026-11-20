#include "dsp/SvfEq.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace bokehwash
{

void SvfFilter::setup(Type type, double sampleRate, float frequencyHz, float q, float gainDb) noexcept
{
    const auto nyquistSafe = static_cast<float>(sampleRate) * 0.49f;
    const auto fc = std::clamp(frequencyHz, 10.0f, nyquistSafe);
    const auto A = std::pow(10.0f, gainDb / 40.0f);
    const auto w = std::tan(std::numbers::pi_v<float> * fc / static_cast<float>(sampleRate));

    float g = w;
    float k = 1.0f / q;

    switch (type)
    {
        case Type::Bell:
            k = 1.0f / (q * A);
            m0 = 1.0f;
            m1 = k * (A * A - 1.0f);
            m2 = 0.0f;
            break;

        case Type::LowShelf:
            g = w / std::sqrt(A);
            m0 = 1.0f;
            m1 = k * (A - 1.0f);
            m2 = A * A - 1.0f;
            break;

        case Type::HighShelf:
            g = w * std::sqrt(A);
            m0 = A * A;
            m1 = k * (1.0f - A) * A;
            m2 = 1.0f - A * A;
            break;
    }

    a1 = 1.0f / (1.0f + g * (g + k));
    a2 = g * a1;
    a3 = g * a2;
}

void SvfFilter::reset() noexcept
{
    state = {};
}

void ThreeBandEq::prepare(double newSampleRate) noexcept
{
    sampleRate = newSampleRate;
    hasValues = false; // coefficients depend on the sample rate
    setParameters(0.0f, 0.0f, 1000.0f, 0.0f);
    reset();
}

void ThreeBandEq::reset() noexcept
{
    low.reset();
    mid.reset();
    high.reset();
}

void ThreeBandEq::setParameters(float lowDb, float midDb, float midHz, float highDb) noexcept
{
    const std::array<float, 4> values{ lowDb, midDb, midHz, highDb };
    if (hasValues && values == lastValues)
        return;

    lastValues = values;
    hasValues = true;
    low.setup(SvfFilter::Type::LowShelf, sampleRate, lowShelfHz, shelfQ, lowDb);
    mid.setup(SvfFilter::Type::Bell, sampleRate, midHz, midQ, midDb);
    high.setup(SvfFilter::Type::HighShelf, sampleRate, highShelfHz, shelfQ, highDb);
}

void ThreeBandEq::process(float* left, float* right, int numSamples) noexcept
{
    for (int i = 0; i < numSamples; ++i)
    {
        left[i] = high.process(mid.process(low.process(left[i], 0), 0), 0);
        right[i] = high.process(mid.process(low.process(right[i], 1), 1), 1);
    }
}

} // namespace bokehwash
