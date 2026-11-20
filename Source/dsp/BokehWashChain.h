#pragma once

#include "BokehWashDefaults.h"
#include "dsp/Compressor.h"
#include "dsp/Decibels.h"
#include "dsp/FdnReverb.h"
#include "dsp/LinearSmoother.h"
#include "dsp/StereoDelay.h"
#include "dsp/SvfEq.h"
#include "dsp/Symphonic.h"

#include <array>

namespace bokehwash
{

enum class BlockOrder
{
    ModThenRev = 0,
    RevThenMod
};

/** Plain-value snapshot of every parameter. Percentages are 0..100.
    Member defaults come from BokehWashDefaults.h, the single source of truth. */
struct ChainSettings
{
    float inputDb = defaults::inputDb;

    bool compOn = defaults::compOn;
    float compThresholdDb = defaults::compThresholdDb;
    CompressorRatio compRatio = static_cast<CompressorRatio>(defaults::compRatioIndex);
    float compAttackMs = defaults::compAttackMs;
    float compLevelDb = defaults::compLevelDb;

    bool eqOn = defaults::eqOn;
    float eqLowDb = defaults::eqLowDb;
    float eqMidDb = defaults::eqMidDb;
    float eqMidHz = defaults::eqMidHz;
    float eqHighDb = defaults::eqHighDb;

    bool symOn = defaults::symOn;
    float symSpeedHz = defaults::symSpeedHz;
    float symDepthPercent = defaults::symDepthPercent;
    float symMixPercent = defaults::symMixPercent;

    bool revOn = defaults::revOn;
    float delayLeftMs = defaults::delayLeftMs;
    float delayRightMs = defaults::delayRightMs;
    float delayFeedbackPercent = defaults::delayFeedbackPercent;
    float delayMixPercent = defaults::delayMixPercent;
    float reverbTimeSeconds = defaults::reverbTimeSeconds;
    float reverbHf = defaults::reverbHf;
    float reverbPreDelayMs = defaults::reverbPreDelayMs;
    float reverbMixPercent = defaults::reverbMixPercent;

    BlockOrder order = static_cast<BlockOrder>(defaults::orderIndex);
    float outputDb = defaults::outputDb;
};

/** The factory settings (same as a default-constructed ChainSettings). */
[[nodiscard]] ChainSettings makeDefaultSettings() noexcept;

/** How long the chain keeps sounding after its input goes silent, for these settings:
    the time for the delay and reverb tails to fall by about 60 dB, plus the short
    Symphonic/EQ ring. Used for the host's tail length. */
[[nodiscard]] double computeTailSeconds(const ChainSettings& settings) noexcept;

/** The full chain, laid out like the original hardware unit: COMP -> EQ -> [MOD <-> REV],
    preceded by a smoothed input gain and followed by a smoothed output gain.

    The settings snapshot passed to process() covers the whole host block; it is applied
    at the start of every control-rate sub-block of at most controlBlockSize samples, and
    per-sample smoothers inside each block do the interpolation. Non-finite input samples
    are zeroed, and if the output ever turns non-finite the chain resets itself.
    All memory is allocated in prepare(). */
class BokehWashChain
{
public:
    static constexpr int controlBlockSize = 32;
    static constexpr double bypassFadeSeconds = 0.02;

    void prepare(double sampleRate);
    void reset() noexcept;

    /** Processes a stereo pair in place. Any numSamples is accepted. */
    void process(float* left, float* right, int numSamples, const ChainSettings& settings) noexcept;

private:
    struct BlockState
    {
        LinearSmoother enable;
        bool active = true;
    };

    void applySettings(const ChainSettings& settings) noexcept;
    void processSubBlock(float* left, float* right, int numSamples, BlockOrder order) noexcept;

    template <typename ProcessFn, typename ResetFn>
    void runWithBypass(BlockState& state, float* left, float* right, int numSamples, ProcessFn&& process,
                       ResetFn&& resetBlock) noexcept;

    Compressor compressor;
    ThreeBandEq eq;
    Symphonic symphonic;
    StereoDelay delay;
    FdnReverb reverb;

    BlockState compState, eqState, symState, revState;
    LinearSmoother inputGain;
    LinearSmoother outputGain;
    std::array<float, controlBlockSize> dryL{}, dryR{};
    bool firstBlock = true;
};

} // namespace bokehwash
