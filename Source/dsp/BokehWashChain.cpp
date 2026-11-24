#include "dsp/BokehWashChain.h"

#include <algorithm>
#include <cmath>

namespace bokehwash
{

ChainSettings makeDefaultSettings() noexcept
{
    return {};
}

double computeTailSeconds(const ChainSettings& s) noexcept
{
    // Symphonic voices (at most ~15 ms of delay) and the EQ's ringing, rounded up.
    constexpr double shortTailSeconds = 0.05;

    if (!s.revOn)
        return shortTailSeconds;

    // Reverb -> delay run in series, so their tails add up.
    double delaySeconds = 0.0;
    if (s.delayMixPercent > 0.0f)
    {
        const auto longestMs = std::clamp(std::max(s.delayLeftMs, s.delayRightMs), 0.1f, StereoDelay::maxDelayMs);
        const auto feedback = static_cast<double>(std::clamp(s.delayFeedbackPercent * 0.01f, 0.0f, 1.0f) *
                                                  StereoDelay::feedbackCeiling);

        // fb^n = 1e-3 after n = 3 / -log10(fb) repeats; plus the first pass. The feedback
        // low-pass has unity DC gain, so low frequencies really do decay this slowly.
        const auto repeats = feedback > 0.0 ? 1.0 + 3.0 / -std::log10(feedback) : 1.0;
        delaySeconds = repeats * static_cast<double>(longestMs) * 0.001;
    }

    double reverbSeconds = 0.0;
    if (s.reverbMixPercent > 0.0f)
    {
        // Same clamps as FdnReverb::setParameters.
        reverbSeconds = static_cast<double>(std::clamp(s.reverbTimeSeconds, 0.1f, 60.0f)) +
                        static_cast<double>(std::clamp(s.reverbPreDelayMs, 0.0f, FdnReverb::maxPreDelayMs)) * 0.001;
    }

    return shortTailSeconds + delaySeconds + reverbSeconds;
}

void BokehWashChain::prepare(double sampleRate)
{
    compressor.prepare(sampleRate);
    eq.prepare(sampleRate);
    symphonic.prepare(sampleRate);
    delay.prepare(sampleRate);
    reverb.prepare(sampleRate);

    for (auto* state : { &compState, &eqState, &symState, &revState })
    {
        state->enable.reset(sampleRate, bypassFadeSeconds);
        state->active = true;
    }

    inputGain.reset(sampleRate, 0.05);
    outputGain.reset(sampleRate, 0.05);
    dryMix.reset(sampleRate, bypassFadeSeconds);
    firstBlock = true;
    resting = false;
}

void BokehWashChain::reset() noexcept
{
    compressor.reset();
    eq.reset();
    symphonic.reset();
    delay.reset();
    reverb.reset();
}

void BokehWashChain::applySettings(const ChainSettings& s) noexcept
{
    compressor.setParameters(s.compThresholdDb, s.compRatio, s.compAttackMs, s.compLevelDb);
    eq.setParameters(s.eqLowDb, s.eqMidDb, s.eqMidHz, s.eqHighDb);
    symphonic.setParameters(s.symSpeedHz, s.symDepthPercent * 0.01f, s.symMixPercent * 0.01f);
    delay.setParameters(s.delayLeftMs, s.delayRightMs, s.delayFeedbackPercent * 0.01f,
                        s.delayMixPercent * 0.01f);
    reverb.setParameters(s.reverbTimeSeconds, s.reverbHf, s.reverbPreDelayMs, s.reverbMixPercent * 0.01f);

    const auto setEnable = [this](BlockState& state, bool on)
    {
        const auto value = on ? 1.0f : 0.0f;
        if (firstBlock)
        {
            state.enable.setCurrentAndTarget(value);
            state.active = on;
        }
        else
        {
            state.enable.setTarget(value);
        }
    };

    setEnable(compState, s.compOn);
    setEnable(eqState, s.eqOn);
    setEnable(symState, s.symOn);
    setEnable(revState, s.revOn);

    if (firstBlock)
    {
        inputGain.setCurrentAndTarget(dbToGain(s.inputDb));
        outputGain.setCurrentAndTarget(dbToGain(s.outputDb));
    }
    else
    {
        inputGain.setTarget(dbToGain(s.inputDb));
        outputGain.setTarget(dbToGain(s.outputDb));
    }

    firstBlock = false;
}

template <typename ProcessFn, typename ResetFn>
void BokehWashChain::runWithBypass(BlockState& state, float* left, float* right, int numSamples,
                                   ProcessFn&& process, ResetFn&& resetBlock) noexcept
{
    if (!state.enable.isSmoothing() && state.enable.getTarget() == 0.0f)
    {
        state.active = false; // fully bypassed: signal passes untouched
        return;
    }

    if (!state.active)
    {
        // Start from silence instead of a stale tail. reset() also snaps the block's
        // parameter smoothers, which froze mid-ramp while it was bypassed.
        resetBlock();
        state.active = true;
    }

    if (!state.enable.isSmoothing())
    {
        process(left, right, numSamples);
        return;
    }

    std::copy_n(left, numSamples, dryL.begin());
    std::copy_n(right, numSamples, dryR.begin());
    process(left, right, numSamples);

    for (int i = 0; i < numSamples; ++i)
    {
        const auto e = state.enable.next();
        const auto idx = static_cast<std::size_t>(i);
        left[i] = dryL[idx] + e * (left[i] - dryL[idx]);
        right[i] = dryR[idx] + e * (right[i] - dryR[idx]);
    }
}

void BokehWashChain::processSubBlock(float* left, float* right, int n, BlockOrder order) noexcept
{
    for (int i = 0; i < n; ++i)
    {
        const auto g = inputGain.next();
        left[i] *= g;
        right[i] *= g;
    }

    runWithBypass(
        compState, left, right, n,
        [this](float* l, float* r, int m)
        {
            compressor.process(l, r, m);
            peakGainReductionDb = std::max(peakGainReductionDb,
                                           compressor.takePeakGainReductionDb() * compState.enable.getCurrent()
                                               * wetAmount);
        },
        [this] { compressor.reset(); });

    runWithBypass(
        eqState, left, right, n, [this](float* l, float* r, int m) { eq.process(l, r, m); },
        [this] { eq.reset(); });

    const auto runMod = [&]
    {
        runWithBypass(
            symState, left, right, n, [this](float* l, float* r, int m) { symphonic.process(l, r, m); },
            [this] { symphonic.reset(); });
    };

    const auto runRev = [&]
    {
        runWithBypass(
            revState, left, right, n,
            [this](float* l, float* r, int m)
            {
                reverb.process(l, r, m);
                delay.process(l, r, m);
            },
            [this]
            {
                reverb.reset();
                delay.reset();
            });
    };

    if (order == BlockOrder::ModThenRev)
    {
        runMod();
        runRev();
    }
    else
    {
        runRev();
        runMod();
    }

    for (int i = 0; i < n; ++i)
    {
        const auto g = outputGain.next();
        left[i] *= g;
        right[i] *= g;
    }
}

namespace
{
// std::isfinite relies on IEEE semantics: BokehWashDsp must never be built with fast-math
// (-ffast-math, /fp:fast), or these checks may be optimised away.
void zeroNonFinite(float* samples, int numSamples) noexcept
{
    for (int i = 0; i < numSamples; ++i)
        if (!std::isfinite(samples[i]))
            samples[i] = 0.0f;
}

bool allFinite(const float* samples, int numSamples) noexcept
{
    for (int i = 0; i < numSamples; ++i)
        if (!std::isfinite(samples[i]))
            return false;
    return true;
}
} // namespace

void BokehWashChain::process(float* left, float* right, int numSamples, const ChainSettings& settings) noexcept
{
    peakGainReductionDb = 0.0f;

    int offset = 0;
    while (offset < numSamples)
    {
        const auto n = std::min(controlBlockSize, numSamples - offset);
        auto* l = left + offset;
        auto* r = right + offset;

        // A single NaN/inf from the host would otherwise latch in the feedback paths forever.
        zeroNonFinite(l, n);
        zeroNonFinite(r, n);

        // POWER back on: start from silence, every block and gain snapped to the current settings, while the
        // dry input fades out.
        const auto waking = resting && settings.powered;
        if (waking)
        {
            reset();
            resting = false;
        }

        const auto dryTarget = settings.bypass || !settings.powered ? 1.0f : 0.0f;
        // A chain that rested from its very first block still has firstBlock set: waking, it fades, not snaps.
        if (firstBlock && !waking)
            dryMix.setCurrentAndTarget(dryTarget);
        else
            dryMix.setTarget(dryTarget);
        if (waking)
            firstBlock = true;

        const auto fullyDry = !dryMix.isSmoothing() && dryMix.getTarget() == 1.0f;
        if (fullyDry && !settings.powered)
        {
            resting = true; // the input passes through untouched; nothing runs
            offset += n;
            continue;
        }

        const auto mixing = fullyDry || dryMix.isSmoothing();
        if (mixing)
        {
            std::copy_n(l, n, inputL.begin());
            std::copy_n(r, n, inputR.begin());
        }
        wetAmount = 1.0f - dryMix.getCurrent();

        applySettings(settings);
        processSubBlock(l, r, n, settings.order);

        // Backstop for anything non-finite produced inside the chain: flush all state.
        if (!allFinite(l, n) || !allFinite(r, n))
        {
            reset();
            std::fill_n(l, n, 0.0f);
            std::fill_n(r, n, 0.0f);
        }

        if (fullyDry)
        {
            // BYPASS: the chain keeps running for its tails, but the input is what comes out.
            std::copy_n(inputL.begin(), n, l);
            std::copy_n(inputR.begin(), n, r);
        }
        else if (mixing)
        {
            for (int i = 0; i < n; ++i)
            {
                const auto d = dryMix.next();
                const auto idx = static_cast<std::size_t>(i);
                l[i] += d * (inputL[idx] - l[i]);
                r[i] += d * (inputR[idx] - r[i]);
            }
        }

        offset += n;
    }
}

} // namespace bokehwash
