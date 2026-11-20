#pragma once

#include "dsp/DelayLine.h"
#include "dsp/LinearSmoother.h"

namespace bokehwash
{

/** Stereo delay with independent L/R times (original hardware unit's "Dly": 0.1..740 ms),
    per-channel feedback through a gentle low-pass, and a wet/dry mix. */
class StereoDelay
{
public:
    static constexpr float maxDelayMs = 740.0f;
    static constexpr float feedbackCeiling = 0.98f; // 100% feedback still decays
    static constexpr float feedbackLowpassHz = 6000.0f;

    void prepare(double sampleRate);
    void reset() noexcept;

    /** feedback and mix in 0..1. Call at control rate. */
    void setParameters(float leftMs, float rightMs, float feedback, float mix) noexcept;
    void process(float* left, float* right, int numSamples) noexcept;

private:
    double sampleRate = 44100.0;
    float samplesPerMs = 44.1f;
    float lowpassCoeff = 0.0f;
    float feedbackGain = 0.0f;
    float stateL = 0.0f;
    float stateR = 0.0f;
    DelayLine lineL, lineR;
    LinearSmoother timeL, timeR, mixAmount;
    bool firstUpdate = true;
};

} // namespace bokehwash
