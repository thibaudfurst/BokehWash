#pragma once

#include "dsp/DelayLine.h"
#include "dsp/LinearSmoother.h"

#include <array>

namespace bokehwash
{

/** Multi-voice chorus in the spirit of the original hardware unit's "Symphonic" modulation:
    three modulated taps per channel with LFO phases spread over the cycle,
    and the right channel offset by a quarter cycle to widen a mono source. */
class Symphonic
{
public:
    static constexpr int numVoices = 3;
    static constexpr std::array<float, numVoices> baseDelayMs{ 7.0f, 9.5f, 12.0f };
    static constexpr float maxModulationMs = 3.0f;

    void prepare(double sampleRate);
    void reset() noexcept;

    /** speedHz 0.1..20, depth 0..1, mix 0..1. Call at control rate. */
    void setParameters(float speedHz, float depth, float mix) noexcept;
    void process(float* left, float* right, int numSamples) noexcept;

private:
    double sampleRate = 44100.0;
    float samplesPerMs = 44.1f;
    float phase = 0.0f;
    float phaseIncrement = 0.0f;
    DelayLine lineL, lineR;
    LinearSmoother depthMs, mixAmount;
    bool firstUpdate = true;
};

} // namespace bokehwash
