#include "dsp/FdnReverb.h"

#include <algorithm>
#include <cmath>

namespace bokehwash
{

namespace
{
constexpr float inputGain = 0.5f;
// Wet level, calibrated so the fully wet reverb (factory RMX 100 %, RVT 3.4 s) carries about the same
// energy as the dry signal it replaces; switching REV on no longer drops the level.
constexpr float outputGain = 0.7f;

int msToSamples(float ms, float samplesPerMs) noexcept
{
    return std::max(1, static_cast<int>(std::lround(ms * samplesPerMs)));
}
} // namespace

void FdnReverb::prepare(double newSampleRate)
{
    sampleRate = newSampleRate;
    samplesPerMs = static_cast<float>(sampleRate * 0.001);

    for (std::size_t i = 0; i < lines.size(); ++i)
    {
        lengths[i] = msToSamples(lineMs[i], samplesPerMs);
        lines[i].prepare(lengths[i]);
    }

    for (std::size_t i = 0; i < diffusersL.size(); ++i)
    {
        diffusersL[i].length = msToSamples(diffuserMsL[i], samplesPerMs);
        diffusersL[i].line.prepare(diffusersL[i].length);
        diffusersR[i].length = msToSamples(diffuserMsR[i], samplesPerMs);
        diffusersR[i].line.prepare(diffusersR[i].length);
    }

    const auto maxPre = msToSamples(maxPreDelayMs + 1.0f, samplesPerMs);
    preDelayL.prepare(maxPre);
    preDelayR.prepare(maxPre);

    preDelaySamples.reset(sampleRate, 0.1);
    mixAmount.reset(sampleRate, 0.05);
    inputLevel.reset(sampleRate, 0.05);
    rt60 = -1.0f;
    hf = -1.0f;
    firstUpdate = true;
    reset();
}

void FdnReverb::reset() noexcept
{
    for (auto& line : lines)
        line.clear();
    for (auto& ap : diffusersL)
        ap.line.clear();
    for (auto& ap : diffusersR)
        ap.line.clear();
    preDelayL.clear();
    preDelayR.clear();
    filterState.fill(0.0f);
    preDelaySamples.snapToTarget();
    mixAmount.snapToTarget();
    inputLevel.snapToTarget();
}

void FdnReverb::setParameters(float rt60Seconds, float hfRatio, float preDelayMs, float mix) noexcept
{
    const auto newRt = std::clamp(rt60Seconds, 0.1f, 60.0f);
    const auto newHf = std::clamp(hfRatio, 1.0f, 10.0f);
    if (newRt != rt60 || newHf != hf)
    {
        rt60 = newRt;
        hf = newHf;
        updateDecay();
    }

    const auto pre = std::clamp(preDelayMs, 0.0f, maxPreDelayMs) * samplesPerMs;
    const auto m = std::clamp(mix, 0.0f, 1.0f);

    if (firstUpdate)
    {
        preDelaySamples.setCurrentAndTarget(pre);
        mixAmount.setCurrentAndTarget(m);
        inputLevel.setCurrentAndTarget(levelTarget);
        firstUpdate = false;
    }
    else
    {
        preDelaySamples.setTarget(pre);
        mixAmount.setTarget(m);
        inputLevel.setTarget(levelTarget);
    }
}

void FdnReverb::updateDecay() noexcept
{
    const auto fs = static_cast<float>(sampleRate);
    const auto rtHigh = rt60 * hf / 10.0f;
    const auto meanLength = [this]
    {
        float sum = 0.0f;
        for (const auto len : lengths)
            sum += static_cast<float>(len);
        return sum / static_cast<float>(numLines);
    }();

    for (std::size_t i = 0; i < lines.size(); ++i)
    {
        const auto len = static_cast<float>(lengths[i]);
        const auto gDc = std::pow(10.0f, -3.0f * len / (rt60 * fs));
        const auto gNyq = std::pow(10.0f, -3.0f * len / (rtHigh * fs));

        // One-pole y = a*x + b*y1 with DC gain a/(1-b) = gDc and Nyquist gain a/(1+b) = gNyq.
        const auto b = (gDc - gNyq) / (gDc + gNyq);
        filterB[i] = b;
        filterA[i] = gDc * (1.0f - b);
    }

    // Level compensation from the mean loop gain (see the class comment).
    const auto energyScale = [&](float rt)
    {
        const auto g = std::pow(10.0f, -3.0f * meanLength / (rt * fs));
        return std::sqrt(std::max(1.0f - g * g, 1.0e-6f));
    };
    levelTarget = std::pow(energyScale(rt60) / energyScale(levelReferenceRt60), levelCompensationAmount);
}

void FdnReverb::process(float* left, float* right, int numSamples) noexcept
{
    std::array<float, numLines> taps{};

    for (int n = 0; n < numSamples; ++n)
    {
        const auto pre = preDelaySamples.next();
        const auto mix = mixAmount.next();
        const auto feed = inputGain * inputLevel.next();

        auto inL = preDelayL.readHermite(pre);
        auto inR = preDelayR.readHermite(pre);
        preDelayL.push(left[n]);
        preDelayR.push(right[n]);

        for (auto& ap : diffusersL)
            inL = ap.process(inL);
        for (auto& ap : diffusersR)
            inR = ap.process(inR);

        float sum = 0.0f;
        for (std::size_t i = 0; i < lines.size(); ++i)
        {
            const auto y = filterA[i] * lines[i].read(lengths[i]) + filterB[i] * filterState[i];
            filterState[i] = y;
            taps[i] = y;
            sum += y;
        }

        const auto householder = sum * (2.0f / static_cast<float>(numLines));
        float outL = 0.0f;
        float outR = 0.0f;

        for (std::size_t i = 0; i < lines.size(); ++i)
        {
            const bool isLeft = (i % 2u) == 0u;
            lines[i].push(taps[i] - householder + feed * (isLeft ? inL : inR));

            const auto sign = (i / 2u) % 2u == 0u ? 1.0f : -1.0f;
            if (isLeft)
                outL += sign * taps[i];
            else
                outR += sign * taps[i];
        }

        left[n] += mix * (outL * outputGain - left[n]);
        right[n] += mix * (outR * outputGain - right[n]);
    }
}

} // namespace bokehwash
