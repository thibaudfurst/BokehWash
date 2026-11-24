#pragma once

#include "dsp/Decibels.h"
#include "dsp/LinearSmoother.h"

#include <utility>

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

    /** The largest gain reduction in dB since the previous call (or reset), so a meter misses no short hit. */
    [[nodiscard]] float takePeakGainReductionDb() noexcept { return std::exchange(peakGainReductionDb, 0.0f); }

    static constexpr float releaseMs = 120.0f;
    static constexpr float kneeDb = 6.0f;

    /** 1 - 1/ratio: the share of the overshoot removed above the knee (1 for INF:1). */
    [[nodiscard]] static float slopeFor(CompressorRatio ratio) noexcept;

    /** The static curve: gain reduction in dB for a steady level, with the soft knee. The UI's graph draws
        exactly this. */
    [[nodiscard]] static float staticGainReductionDb(float levelDb, float thresholdDb, float slope) noexcept;

private:
    [[nodiscard]] float computeGainReductionDb(float levelDb) const noexcept
    {
        return staticGainReductionDb(levelDb, thresholdDb, slope);
    }

    double sampleRate = 44100.0;
    float thresholdDb = 0.0f;
    float slope = 0.5f;
    float attackMs = -1.0f;
    float attackCoeff = 0.0f;
    float releaseCoeff = 0.0f;
    float gainReductionDb = 0.0f;
    float peakGainReductionDb = 0.0f;
    LinearSmoother makeup;
    bool firstUpdate = true;
};

} // namespace bokehwash
