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
    makeup.snapToTarget();
}

void Compressor::setParameters(float newThresholdDb, CompressorRatio ratio, float newAttackMs,
                               float levelDb) noexcept
{
    thresholdDb = newThresholdDb;

    switch (ratio)
    {
        case CompressorRatio::TwoToOne: slope = 1.0f - 1.0f / 2.0f; break;
        case CompressorRatio::FourToOne: slope = 1.0f - 1.0f / 4.0f; break;
        case CompressorRatio::EightToOne: slope = 1.0f - 1.0f / 8.0f; break;
        case CompressorRatio::Infinite: slope = 1.0f; break;
    }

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

float Compressor::computeGainReductionDb(float levelDb) const noexcept
{
    const auto over = levelDb - thresholdDb;

    if (2.0f * over < -kneeDb)
        return 0.0f;

    if (2.0f * std::abs(over) <= kneeDb)
    {
        const auto x = over + 0.5f * kneeDb;
        return slope * x * x / (2.0f * kneeDb);
    }

    return slope * over;
}

void Compressor::process(float* left, float* right, int numSamples) noexcept
{
    for (int i = 0; i < numSamples; ++i)
    {
        const auto peak = std::max(std::abs(left[i]), std::abs(right[i]));
        const auto target = computeGainReductionDb(gainToDb(peak));
        const auto coeff = target > gainReductionDb ? attackCoeff : releaseCoeff;
        gainReductionDb = target + coeff * (gainReductionDb - target);

        const auto gain = dbToGain(-gainReductionDb) * makeup.next();
        left[i] *= gain;
        right[i] *= gain;
    }
}

} // namespace bokehwash
