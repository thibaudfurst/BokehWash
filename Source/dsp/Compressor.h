#pragma once

#include "dsp/Decibels.h"
#include "dsp/LinearSmoother.h"

namespace bokehwash
{

enum class CompressorRatio
{
    TwoToOne = 0,
    FourToOne,
    EightToOne,
    Infinite
};

/** Stereo-linked feed-forward compressor modelled on the original hardware unit's COMP block
    (threshold, ratio 1/2..1/inf, attack, output level). Release is fixed,
    as on the hardware. */
class Compressor
{
public:
    void prepare(double sampleRate);
    void reset() noexcept;

    void setParameters(float thresholdDb, CompressorRatio ratio, float attackMs, float levelDb) noexcept;
    void process(float* left, float* right, int numSamples) noexcept;

    [[nodiscard]] float getGainReductionDb() const noexcept { return gainReductionDb; }

    static constexpr float releaseMs = 120.0f;
    static constexpr float kneeDb = 6.0f;

private:
    [[nodiscard]] float computeGainReductionDb(float levelDb) const noexcept;

    double sampleRate = 44100.0;
    float thresholdDb = 0.0f;
    float slope = 0.5f;
    float attackMs = -1.0f;
    float attackCoeff = 0.0f;
    float releaseCoeff = 0.0f;
    float gainReductionDb = 0.0f;
    LinearSmoother makeup;
    bool firstUpdate = true;
};

} // namespace bokehwash
