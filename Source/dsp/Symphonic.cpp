#include "dsp/Symphonic.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace bokehwash
{

void Symphonic::prepare(double newSampleRate)
{
    sampleRate = newSampleRate;
    samplesPerMs = static_cast<float>(sampleRate * 0.001);

    const auto maxMs = baseDelayMs.back() + maxModulationMs + 2.0f;
    const auto maxSamples = static_cast<int>(std::ceil(maxMs * samplesPerMs));
    lineL.prepare(maxSamples);
    lineR.prepare(maxSamples);

    depthMs.reset(sampleRate, 0.05);
    mixAmount.reset(sampleRate, 0.05);
    firstUpdate = true;
    reset();
}

void Symphonic::reset() noexcept
{
    lineL.clear();
    lineR.clear();
    phase = 0.0f;
    depthMs.snapToTarget();
    mixAmount.snapToTarget();
}

void Symphonic::setParameters(float speedHz, float depth, float mix) noexcept
{
    phaseIncrement = speedHz / static_cast<float>(sampleRate);

    // Tame the pitch excursion at high rates: the peak pitch deviation of a
    // sinusoidally modulated delay grows with rate * depth.
    const auto rateScale = std::min(1.0f, 4.0f / std::max(speedHz, 0.1f));
    const auto modMs = std::clamp(depth, 0.0f, 1.0f) * maxModulationMs * rateScale;
    const auto mixClamped = std::clamp(mix, 0.0f, 1.0f);

    if (firstUpdate)
    {
        depthMs.setCurrentAndTarget(modMs);
        mixAmount.setCurrentAndTarget(mixClamped);
        firstUpdate = false;
    }
    else
    {
        depthMs.setTarget(modMs);
        mixAmount.setTarget(mixClamped);
    }
}

void Symphonic::process(float* left, float* right, int numSamples) noexcept
{
    constexpr auto twoPi = 2.0f * std::numbers::pi_v<float>;
    constexpr auto voiceGain = 1.0f / static_cast<float>(numVoices);

    for (int i = 0; i < numSamples; ++i)
    {
        const auto mod = depthMs.next();
        const auto mix = mixAmount.next();

        float wetL = 0.0f;
        float wetR = 0.0f;

        for (int v = 0; v < numVoices; ++v)
        {
            const auto voicePhase = phase + static_cast<float>(v) / static_cast<float>(numVoices);
            const auto base = baseDelayMs[static_cast<std::size_t>(v)];
            const auto lfoL = 0.5f + 0.5f * std::sin(twoPi * voicePhase);
            const auto lfoR = 0.5f + 0.5f * std::sin(twoPi * (voicePhase + 0.25f));

            wetL += lineL.readHermite((base + mod * lfoL) * samplesPerMs);
            wetR += lineR.readHermite((base + mod * lfoR) * samplesPerMs);
        }

        lineL.push(left[i]);
        lineR.push(right[i]);

        left[i] += mix * (wetL * voiceGain - left[i]);
        right[i] += mix * (wetR * voiceGain - right[i]);

        phase += phaseIncrement;
        if (phase >= 1.0f)
            phase -= 1.0f;
    }
}

} // namespace bokehwash
