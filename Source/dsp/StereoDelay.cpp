#include "dsp/StereoDelay.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace bokehwash
{

void StereoDelay::prepare(double newSampleRate)
{
    sampleRate = newSampleRate;
    samplesPerMs = static_cast<float>(sampleRate * 0.001);

    const auto maxSamples = static_cast<int>(std::ceil((maxDelayMs + 1.0f) * samplesPerMs));
    lineL.prepare(maxSamples);
    lineR.prepare(maxSamples);

    lowpassCoeff = 1.0f - std::exp(-2.0f * std::numbers::pi_v<float> * feedbackLowpassHz /
                                   static_cast<float>(sampleRate));

    timeL.reset(sampleRate, 0.2);
    timeR.reset(sampleRate, 0.2);
    mixAmount.reset(sampleRate, 0.05);
    firstUpdate = true;
    reset();
}

void StereoDelay::reset() noexcept
{
    lineL.clear();
    lineR.clear();
    stateL = 0.0f;
    stateR = 0.0f;
    timeL.snapToTarget();
    timeR.snapToTarget();
    mixAmount.snapToTarget();
}

void StereoDelay::setParameters(float leftMs, float rightMs, float feedback, float mix) noexcept
{
    const auto dl = std::clamp(leftMs, 0.1f, maxDelayMs) * samplesPerMs;
    const auto dr = std::clamp(rightMs, 0.1f, maxDelayMs) * samplesPerMs;
    const auto m = std::clamp(mix, 0.0f, 1.0f);
    feedbackGain = std::clamp(feedback, 0.0f, 1.0f) * feedbackCeiling;

    if (firstUpdate)
    {
        timeL.setCurrentAndTarget(dl);
        timeR.setCurrentAndTarget(dr);
        mixAmount.setCurrentAndTarget(m);
        firstUpdate = false;
    }
    else
    {
        timeL.setTarget(dl);
        timeR.setTarget(dr);
        mixAmount.setTarget(m);
    }
}

void StereoDelay::process(float* left, float* right, int numSamples) noexcept
{
    for (int i = 0; i < numSamples; ++i)
    {
        const auto wetL = lineL.readHermite(timeL.next());
        const auto wetR = lineR.readHermite(timeR.next());
        const auto mix = mixAmount.next();

        stateL += lowpassCoeff * (wetL - stateL);
        stateR += lowpassCoeff * (wetR - stateR);

        lineL.push(left[i] + feedbackGain * stateL);
        lineR.push(right[i] + feedbackGain * stateR);

        left[i] += mix * (wetL - left[i]);
        right[i] += mix * (wetR - right[i]);
    }
}

} // namespace bokehwash
