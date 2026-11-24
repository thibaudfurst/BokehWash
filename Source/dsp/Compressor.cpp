#include "dsp/Compressor.h"

#include <algorithm>
#include <cmath>

namespace bokehwash
{

namespace
{
float timeToCoeff(float ms, double sampleRate) noexcept
{
    return static_cast<float>(std::exp(-1.0 / (static_cast<double>(ms) * 0.001 * sampleRate)));
}
} // namespace

void Compressor::prepare(double newSampleRate)
{
    sampleRate = newSampleRate;
    releaseCoeff = timeToCoeff(releaseMs, sampleRate);
    attackMs = -1.0f; // force recomputation
    makeup.reset(sampleRate, 0.05);
    firstUpdate = true;
    reset();
}

void Compressor::reset() noexcept
{
    gainReductionDb = 0.0f;
    peakGainReductionDb = 0.0f;
    makeup.snapToTarget();
}

void Compressor::setParameters(float newThresholdDb, CompressorRatio ratio, float newAttackMs,
                               float levelDb) noexcept
{
    thresholdDb = newThresholdDb;

    slope = slopeFor(ratio);

    if (newAttackMs != attackMs)
    {
        attackMs = newAttackMs;
        attackCoeff = timeToCoeff(std::max(attackMs, 0.1f), sampleRate);
    }

    const auto gain = dbToGain(levelDb);
    if (firstUpdate)
    {
        makeup.setCurrentAndTarget(gain);
        firstUpdate = false;
    }
    else
    {
        makeup.setTarget(gain);
    }
}

float Compressor::slopeFor(CompressorRatio ratio) noexcept
{
    switch (ratio)
    {
        case CompressorRatio::TwoToOne: return 1.0f - 1.0f / 2.0f;
        case CompressorRatio::FourToOne: return 1.0f - 1.0f / 4.0f;
        case CompressorRatio::EightToOne: return 1.0f - 1.0f / 8.0f;
        case CompressorRatio::Infinite: return 1.0f;
    }
    return 0.5f;
}

float Compressor::staticGainReductionDb(float levelDb, float threshold, float curveSlope) noexcept
{
    const auto over = levelDb - threshold;

    if (2.0f * over < -kneeDb)
        return 0.0f;

    if (2.0f * std::abs(over) <= kneeDb)
    {
        const auto x = over + 0.5f * kneeDb;
        return curveSlope * x * x / (2.0f * kneeDb);
    }

    return curveSlope * over;
}

void Compressor::process(float* left, float* right, int numSamples) noexcept
{
    for (int i = 0; i < numSamples; ++i)
    {
        const auto peak = std::max(std::abs(left[i]), std::abs(right[i]));
        const auto target = computeGainReductionDb(gainToDb(peak));
        const auto coeff = target > gainReductionDb ? attackCoeff : releaseCoeff;
        gainReductionDb = target + coeff * (gainReductionDb - target);
        peakGainReductionDb = std::max(peakGainReductionDb, gainReductionDb);

        const auto gain = dbToGain(-gainReductionDb) * makeup.next();
        left[i] *= gain;
        right[i] *= gain;
    }
}

} // namespace bokehwash
