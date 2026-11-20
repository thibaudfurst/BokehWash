#pragma once

#include "dsp/DelayLine.h"
#include "dsp/LinearSmoother.h"

#include <array>

namespace bokehwash
{

/** 8-line feedback delay network reverb (Householder feedback matrix).

    - RT60 (0.3..40 s, original hardware unit's "RVT") sets each line's loop gain exactly.
    - HF (1..10, original hardware unit's "HF") is the high-frequency decay ratio: the RT60 at
      Nyquist is RT60 * HF / 10, realised by a one-pole low-pass per line.
    - Input passes through a pre-delay and a short allpass diffuser.
    - Level compensation: a network's steady-state energy grows as 1 / (1 - g^2) with
      its loop gain g, so longer RT60s get much louder. The input is scaled by
      (sqrt(1 - g^2) / sqrt(1 - gRef^2))^levelCompensationAmount. That removes most of
      the rise but keeps long reverbs slightly bigger, as a listener expects. */
class FdnReverb
{
public:
    static constexpr int numLines = 8;
    static constexpr int numDiffusers = 4;
    static constexpr float maxPreDelayMs = 200.0f;
    static constexpr std::array<float, numLines> lineMs{ 31.7f, 37.3f, 41.9f, 47.3f,
                                                         53.1f, 59.9f, 67.7f, 73.1f };
    static constexpr std::array<float, numDiffusers> diffuserMsL{ 4.77f, 3.59f, 12.73f, 9.31f };
    static constexpr std::array<float, numDiffusers> diffuserMsR{ 5.13f, 3.81f, 11.97f, 8.69f };
    static constexpr float diffuserGain = 0.62f;
    static constexpr float levelReferenceRt60 = 2.0f; // RT60 at which the compensation is unity
    // 0: no compensation. 1: exactly cancels the 1 / (1 - g^2) model, but the measured rise
    // is steeper than that model (short RT60s lose energy to the diffusers and damping), so
    // the exponent is tuned by test to leave about 6 dB between 0.3 s and 40 s.
    static constexpr float levelCompensationAmount = 1.1f;

    void prepare(double sampleRate);
    void reset() noexcept;

    /** rt60Seconds 0.3..40, hfRatio 1..10, preDelayMs 0..200, mix 0..1. Call at control rate. */
    void setParameters(float rt60Seconds, float hfRatio, float preDelayMs, float mix) noexcept;
    void process(float* left, float* right, int numSamples) noexcept;

private:
    struct Allpass
    {
        DelayLine line;
        int length = 1;

        float process(float x) noexcept
        {
            const auto delayed = line.read(length);
            const auto w = x + diffuserGain * delayed;
            line.push(w);
            return delayed - diffuserGain * w;
        }
    };

    void updateDecay() noexcept;

    double sampleRate = 44100.0;
    float samplesPerMs = 44.1f;
    float rt60 = -1.0f;
    float hf = -1.0f;

    std::array<DelayLine, numLines> lines;
    std::array<int, numLines> lengths{};
    std::array<float, numLines> filterA{}; // feed-forward gain of the damping one-pole
    std::array<float, numLines> filterB{}; // feedback coefficient of the damping one-pole
    std::array<float, numLines> filterState{};

    std::array<Allpass, numDiffusers> diffusersL, diffusersR;
    DelayLine preDelayL, preDelayR;
    float levelTarget = 1.0f;
    LinearSmoother preDelaySamples, mixAmount, inputLevel;
    bool firstUpdate = true;
};

} // namespace bokehwash
