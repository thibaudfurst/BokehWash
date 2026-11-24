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

    /** The panel's BYPASS: the dry input passes through while the chain keeps running behind it, so switching
        back brings its tails straight back (a compare). */
    bool bypass = defaults::panelBypass;
    /** POWER (the host's bypass inverted): off fades to the dry input, then the chain rests; it starts again
        from silence when powered back on. */
    bool powered = !defaults::hostBypass;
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
    BYPASS and POWER cross-fade between the chain's output and its untouched input over bypassFadeSeconds.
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

    /** The compressor's largest gain reduction in dB during the last process() call (0 while COMP is off or the
        chain is bypassed), for the UI's GR meter. */
    [[nodiscard]] float getGainReductionDb() const noexcept { return peakGainReductionDb; }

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
    LinearSmoother dryMix; ///< 0: the chain's output, 1: its input (BYPASS, or POWER off)
    std::array<float, controlBlockSize> inputL{}, inputR{};
    float wetAmount = 1.0f;           ///< 1 - dryMix over the current sub-block, for the GR meter
    float peakGainReductionDb = 0.0f; ///< over the current process() call, scaled by COMP's bypass crossfade
    bool firstBlock = true;
    bool resting = false; ///< POWER off and faded out: the chain is not running
};

} // namespace bokehwash
