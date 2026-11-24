#include "TestHelpers.h"

#include "dsp/BokehWashChain.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <limits>
#include <numbers>

using namespace bokehwash;
using namespace bokehwash::test;

namespace
{
void processInBlocks(BokehWashChain& chain, StereoBuffer& buffer, int blockSize, const ChainSettings& settings)
{
    const auto total = static_cast<int>(buffer.left.size());
    for (int offset = 0; offset < total; offset += blockSize)
    {
        const auto n = std::min(blockSize, total - offset);
        chain.process(buffer.left.data() + offset, buffer.right.data() + offset, n, settings);
    }
}
} // namespace

TEST_CASE("Default chain: impulse decays to silence after the tail", "[chain]")
{
    constexpr double sampleRate = 48000.0;
    BokehWashChain chain;
    chain.prepare(sampleRate);

    StereoBuffer buffer{ static_cast<std::size_t>(sampleRate * 20.0) };
    buffer.left[0] = 1.0f;
    buffer.right[0] = 1.0f;
    processInBlocks(chain, buffer, 512, makeDefaultSettings());

    CHECK(allFinite(buffer.left));
    CHECK(allFinite(buffer.right));
    CHECK(peak(buffer.left) > 0.0f);

    const auto lastSecond = buffer.left.size() - static_cast<std::size_t>(sampleRate);
    CHECK(peak(buffer.left, lastSecond) < 1.0e-4f);
    CHECK(peak(buffer.right, lastSecond) < 1.0e-4f);
}

TEST_CASE("Silence in gives silence out", "[chain]")
{
    BokehWashChain chain;
    chain.prepare(44100.0);

    StereoBuffer buffer{ 44100 };
    processInBlocks(chain, buffer, 256, makeDefaultSettings());

    CHECK(peak(buffer.left) == 0.0f);
    CHECK(peak(buffer.right) == 0.0f);
}

TEST_CASE("All blocks bypassed is bit-transparent", "[chain]")
{
    auto settings = makeDefaultSettings();
    settings.compOn = false;
    settings.eqOn = false;
    settings.symOn = false;
    settings.revOn = false;
    settings.inputDb = 0.0f;
    settings.outputDb = 0.0f;

    BokehWashChain chain;
    chain.prepare(48000.0);

    std::mt19937 rng{ 99u };
    StereoBuffer buffer{ 8192 };
    fillNoise(buffer, rng);
    const auto reference = buffer;

    processInBlocks(chain, buffer, 480, settings);

    CHECK(buffer.left == reference.left);
    CHECK(buffer.right == reference.right);
}

TEST_CASE("Input level applies its gain and ramps to new values", "[chain][input]")
{
    constexpr double sampleRate = 48000.0;
    auto settings = makeDefaultSettings();
    settings.compOn = false;
    settings.eqOn = false;
    settings.symOn = false;
    settings.revOn = false;
    settings.outputDb = 0.0f;
    settings.inputDb = -6.0f;

    BokehWashChain chain;
    chain.prepare(sampleRate);

    // DC input makes the applied gain readable sample by sample.
    StereoBuffer buffer{ static_cast<std::size_t>(sampleRate * 0.5) };
    std::fill(buffer.left.begin(), buffer.left.end(), 0.5f);
    std::fill(buffer.right.begin(), buffer.right.end(), -0.5f);

    // The first block starts at the requested gain, with no ramp from 0 dB.
    const auto firstLength = static_cast<int>(sampleRate * 0.1);
    chain.process(buffer.left.data(), buffer.right.data(), firstLength, settings);
    const auto minus6 = dbToGain(-6.0f);
    CHECK(buffer.left[0] == 0.5f * minus6);
    CHECK(buffer.right[static_cast<std::size_t>(firstLength - 1)] == -0.5f * minus6);

    // A new value ramps over ~50 ms, without jumps, and lands exactly on it.
    settings.inputDb = -18.0f;
    const auto restLength = static_cast<int>(buffer.left.size()) - firstLength;
    chain.process(buffer.left.data() + firstLength, buffer.right.data() + firstLength, restLength, settings);

    const auto minus18 = dbToGain(-18.0f);
    float largestStep = 0.0f;
    for (auto i = static_cast<std::size_t>(firstLength); i < buffer.left.size(); ++i)
    {
        largestStep = std::max(largestStep, std::abs(buffer.left[i] - buffer.left[i - 1]));
        REQUIRE(buffer.left[i] <= buffer.left[i - 1]); // monotonic fade down
    }
    CHECK(largestStep < 0.5f * (minus6 - minus18) / 1000.0f);
    CHECK(buffer.left[static_cast<std::size_t>(firstLength + sampleRate * 0.06)] == 0.5f * minus18);
    CHECK(buffer.left.back() == 0.5f * minus18);
}

TEST_CASE("Input level drives the compressor", "[chain][input]")
{
    constexpr double sampleRate = 48000.0;

    const auto renderRms = [&](float inputDb)
    {
        auto settings = makeDefaultSettings();
        settings.eqOn = false;
        settings.symOn = false;
        settings.revOn = false;
        settings.inputDb = inputDb;

        BokehWashChain chain;
        chain.prepare(sampleRate);

        StereoBuffer buffer{ static_cast<std::size_t>(sampleRate) };
        for (std::size_t i = 0; i < buffer.left.size(); ++i)
        {
            const auto x = 0.1f * static_cast<float>(std::sin(2.0 * std::numbers::pi * 440.0 *
                                                              static_cast<double>(i) / sampleRate));
            buffer.left[i] = x;
            buffer.right[i] = x;
        }
        processInBlocks(chain, buffer, 512, settings);

        // Second half only, once the compressor has settled.
        double sum = 0.0;
        const auto half = buffer.left.size() / 2;
        for (auto i = half; i < buffer.left.size(); ++i)
            sum += static_cast<double>(buffer.left[i]) * buffer.left[i];
        return std::sqrt(sum / static_cast<double>(buffer.left.size() - half));
    };

    // The default threshold (-40 dB) sits well below this signal, so 12 dB more input
    // must come out louder, but by much less than 12 dB.
    const auto ratio = renderRms(12.0f) / renderRms(0.0f);
    INFO("+12 dB of input gives " << 20.0 * std::log10(ratio) << " dB at the output");
    CHECK(ratio > 1.0);
    CHECK(ratio < static_cast<double>(dbToGain(9.0f)));
}

TEST_CASE("Gain reduction reports the block's peak, not its last sample", "[chain][comp]")
{
    constexpr double sampleRate = 48000.0;
    auto settings = makeDefaultSettings();
    settings.eqOn = false;
    settings.symOn = false;
    settings.revOn = false;
    settings.compOn = true;
    settings.compThresholdDb = -40.0f;
    settings.compRatio = CompressorRatio::Infinite;
    settings.compAttackMs = 1.0f;

    BokehWashChain chain;
    chain.prepare(sampleRate);

    // A 5 ms burst at the start of a long block, then silence: the compressor has mostly released by the end.
    StereoBuffer buffer{ 8192 };
    for (std::size_t i = 0; i < 240; ++i)
    {
        buffer.left[i] = 0.9f;
        buffer.right[i] = 0.9f;
    }
    chain.process(buffer.left.data(), buffer.right.data(), 8192, settings);
    const auto peak = chain.getGainReductionDb();

    // A silent block afterwards only sees the release tail, which is already lower.
    StereoBuffer silence{ 32 };
    chain.process(silence.left.data(), silence.right.data(), 32, settings);
    const auto tail = chain.getGainReductionDb();

    INFO("peak " << peak << " dB, tail " << tail << " dB");
    CHECK(peak > 20.0f);
    CHECK(tail < peak * 0.5f);

    settings.compOn = false;
    for (auto block = 0; block < 100; ++block)
        chain.process(silence.left.data(), silence.right.data(), 32, settings);
    CHECK(chain.getGainReductionDb() == 0.0f);
}

TEST_CASE("Output does not depend on the host block size", "[chain]")
{
    constexpr double sampleRate = 48000.0;
    const auto settings = makeDefaultSettings();

    std::mt19937 rng{ 42u };
    StereoBuffer input{ static_cast<std::size_t>(sampleRate) };
    fillNoise(input, rng);

    BokehWashChain referenceChain;
    referenceChain.prepare(sampleRate);
    auto reference = input;
    processInBlocks(referenceChain, reference, 32, settings);

    const auto blockSize = GENERATE(1, 7, 64, 333, 512, 4096);
    BokehWashChain chain;
    chain.prepare(sampleRate);
    auto buffer = input;
    processInBlocks(chain, buffer, blockSize, settings);

    INFO("block size " << blockSize);
    for (std::size_t i = 0; i < buffer.left.size(); ++i)
    {
        REQUIRE(std::abs(buffer.left[i] - reference.left[i]) < 1.0e-5f);
        REQUIRE(std::abs(buffer.right[i] - reference.right[i]) < 1.0e-5f);
    }
}

TEST_CASE("Identical L/R input (mono source) comes out as stereo", "[chain]")
{
    constexpr double sampleRate = 48000.0;
    BokehWashChain chain;
    chain.prepare(sampleRate);

    std::mt19937 rng{ 5u };
    StereoBuffer buffer{ static_cast<std::size_t>(sampleRate) };
    fillNoise(buffer, rng);
    buffer.right = buffer.left;

    processInBlocks(chain, buffer, 512, makeDefaultSettings());

    double difference = 0.0;
    for (std::size_t i = 0; i < buffer.left.size(); ++i)
        difference += std::abs(static_cast<double>(buffer.left[i]) - buffer.right[i]);

    CHECK(difference / static_cast<double>(buffer.left.size()) > 1.0e-3);
}

TEST_CASE("Toggling blocks and order while running stays finite", "[chain]")
{
    constexpr double sampleRate = 48000.0;
    BokehWashChain chain;
    chain.prepare(sampleRate);

    std::mt19937 rng{ 11u };
    StereoBuffer buffer{ static_cast<std::size_t>(sampleRate * 4.0) };
    fillNoise(buffer, rng);

    auto settings = makeDefaultSettings();
    std::bernoulli_distribution coin(0.5);
    const auto total = static_cast<int>(buffer.left.size());

    for (int offset = 0; offset < total; offset += 256)
    {
        settings.compOn = coin(rng);
        settings.eqOn = coin(rng);
        settings.symOn = coin(rng);
        settings.revOn = coin(rng);
        settings.order = coin(rng) ? BlockOrder::ModThenRev : BlockOrder::RevThenMod;
        settings.delayFeedbackPercent = 100.0f;
        settings.reverbTimeSeconds = 40.0f;

        const auto n = std::min(256, total - offset);
        chain.process(buffer.left.data() + offset, buffer.right.data() + offset, n, settings);
    }

    CHECK(allFinite(buffer.left));
    CHECK(allFinite(buffer.right));
    CHECK(peak(buffer.left) < 1.5f);
    CHECK(peak(buffer.right) < 1.5f);
}

TEST_CASE("Output does not depend on the host block size under automation", "[chain]")
{
    constexpr double sampleRate = 48000.0;
    constexpr std::size_t segmentLength = 4096;
    constexpr std::size_t numSegments = 12;

    std::mt19937 rng{ 77u };
    const auto uniform = [&](float lo, float hi) { return std::uniform_real_distribution<float>(lo, hi)(rng); };
    std::bernoulli_distribution coin(0.5);

    // One settings snapshot per segment, changing almost every parameter.
    std::vector<ChainSettings> timeline;
    for (std::size_t s = 0; s < numSegments; ++s)
    {
        auto settings = makeDefaultSettings();
        settings.inputDb = uniform(-24.0f, 12.0f);
        settings.compOn = s % 5 != 3;
        settings.compThresholdDb = uniform(-60.0f, 0.0f);
        settings.eqLowDb = uniform(-15.0f, 15.0f);
        settings.eqMidDb = uniform(-15.0f, 15.0f);
        settings.eqMidHz = uniform(400.0f, 6300.0f);
        settings.eqHighDb = uniform(-15.0f, 15.0f);
        settings.symOn = s % 4 != 2;
        settings.symSpeedHz = uniform(0.1f, 20.0f);
        settings.symDepthPercent = uniform(0.0f, 100.0f);
        settings.symMixPercent = uniform(0.0f, 100.0f);
        settings.revOn = s % 6 != 4;
        settings.delayLeftMs = uniform(0.1f, 740.0f);
        settings.delayRightMs = uniform(0.1f, 740.0f);
        settings.delayFeedbackPercent = uniform(0.0f, 100.0f);
        settings.delayMixPercent = uniform(0.0f, 100.0f);
        settings.reverbTimeSeconds = uniform(0.3f, 40.0f);
        settings.reverbHf = uniform(1.0f, 10.0f);
        settings.reverbPreDelayMs = uniform(0.0f, 200.0f);
        settings.reverbMixPercent = uniform(0.0f, 100.0f);
        settings.order = coin(rng) ? BlockOrder::ModThenRev : BlockOrder::RevThenMod;
        settings.outputDb = uniform(-12.0f, 6.0f);
        settings.bypass = s % 7 == 5;
        settings.powered = s % 9 != 6;
        timeline.push_back(settings);
    }

    StereoBuffer input{ segmentLength * numSegments };
    fillNoise(input, rng);

    // Settings change only at segment starts, so every block size sees the same timeline.
    const auto render = [&](int blockSize)
    {
        BokehWashChain chain;
        chain.prepare(sampleRate);
        auto buffer = input;
        const auto step = static_cast<std::size_t>(blockSize);
        for (std::size_t s = 0; s < numSegments; ++s)
        {
            const auto start = s * segmentLength;
            for (std::size_t offset = 0; offset < segmentLength; offset += step)
            {
                const auto n = std::min(step, segmentLength - offset);
                chain.process(buffer.left.data() + start + offset, buffer.right.data() + start + offset,
                              static_cast<int>(n), timeline[s]);
            }
        }
        return buffer;
    };

    const auto reference = render(32);
    const auto blockSize = GENERATE(1, 7, 64, 333, 512, 4096);
    const auto buffer = render(blockSize);

    // Not always bit-exact (compilers vectorise long and short loops differently, which
    // changes the last bits), but measured errors are below 1e-7. A sub-block alignment bug,
    // such as smoothers frozen mid-ramp across a bypass, shows up as 1e-2 or more.
    float maxError = 0.0f;
    std::size_t worst = 0;
    for (std::size_t i = 0; i < buffer.left.size(); ++i)
    {
        const auto error = std::max(std::abs(buffer.left[i] - reference.left[i]),
                                    std::abs(buffer.right[i] - reference.right[i]));
        if (error > maxError)
        {
            maxError = error;
            worst = i;
        }
    }

    INFO("block size " << blockSize << ", max error " << maxError << " at sample " << worst);
    CHECK(maxError < 1.0e-5f);
}

TEST_CASE("A non-finite input sample does not latch the chain", "[chain][nan]")
{
    constexpr double sampleRate = 48000.0;
    const auto bad = GENERATE(std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(),
                              -std::numeric_limits<float>::infinity());

    BokehWashChain chain;
    chain.prepare(sampleRate);

    std::mt19937 rng{ 3u };
    StereoBuffer buffer{ static_cast<std::size_t>(sampleRate) };
    fillNoise(buffer, rng);
    buffer.left[1000] = bad;
    buffer.right[20000] = bad;

    processInBlocks(chain, buffer, 512, makeDefaultSettings());

    CHECK(allFinite(buffer.left));
    CHECK(allFinite(buffer.right));
    CHECK(peak(buffer.left, buffer.left.size() / 2) > 0.0f); // still producing sound afterwards
}

TEST_CASE("Tail length follows the settings", "[chain][tail]")
{
    const auto defaults = makeDefaultSettings();

    SECTION("REV off leaves only the short Symphonic/EQ tail")
    {
        auto s = defaults;
        s.revOn = false;
        CHECK(computeTailSeconds(s) < 0.1);
    }

    SECTION("No delay or reverb in the mix means no long tail")
    {
        auto s = defaults;
        s.delayMixPercent = 0.0f;
        s.reverbMixPercent = 0.0f;
        CHECK(computeTailSeconds(s) < 0.1);
    }

    SECTION("Default patch: ~8 s of delay feedback plus the 3.4 s reverb")
    {
        const auto tail = computeTailSeconds(defaults);
        CHECK(tail > 10.0);
        CHECK(tail < 13.0);
    }

    SECTION("Longest delay at 100% feedback gives a very long tail")
    {
        auto s = defaults;
        s.delayLeftMs = 740.0f;
        s.delayFeedbackPercent = 100.0f;
        s.reverbTimeSeconds = 40.0f;
        CHECK(computeTailSeconds(s) > 250.0);
    }

    SECTION("More feedback or reverb time never shortens the tail")
    {
        auto s = defaults;
        auto previous = computeTailSeconds(s);
        for (const auto fb : { 80.0f, 90.0f, 100.0f })
        {
            s.delayFeedbackPercent = fb;
            const auto tail = computeTailSeconds(s);
            CHECK(tail > previous);
            previous = tail;
        }
        s.reverbTimeSeconds = 20.0f;
        CHECK(computeTailSeconds(s) > previous);
    }
}

TEST_CASE("Default chain is about 60 dB down once the reported tail has passed", "[chain][tail]")
{
    constexpr double sampleRate = 48000.0;
    const auto settings = makeDefaultSettings();
    const auto tail = computeTailSeconds(settings);

    BokehWashChain chain;
    chain.prepare(sampleRate);

    // Probe with a short 100 Hz burst, not an impulse: the estimate covers the slowest part
    // of the tail (low frequencies decay at the full loop gain), while an impulse's energy is
    // mostly treble that the feedback low-pass and HF damping remove quickly.
    StereoBuffer buffer{ static_cast<std::size_t>(sampleRate * (tail + 1.0)) };
    constexpr auto burstLength = static_cast<std::size_t>(sampleRate * 0.04);
    for (std::size_t i = 0; i < burstLength; ++i)
    {
        const auto t = static_cast<double>(i);
        const auto window = 0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * t / static_cast<double>(burstLength));
        const auto x = static_cast<float>(0.5 * window * std::sin(2.0 * std::numbers::pi * 100.0 * t / sampleRate));
        buffer.left[i] = x;
        buffer.right[i] = x;
    }
    processInBlocks(chain, buffer, 512, settings);

    const auto overall = std::max(peak(buffer.left), peak(buffer.right));
    const auto tailStart = static_cast<std::size_t>(sampleRate * tail);
    const auto after = std::max(peak(buffer.left, tailStart), peak(buffer.right, tailStart));

    // Last sample above -60 dB, to see how conservative the estimate is.
    std::size_t lastLoud = 0;
    for (std::size_t i = 0; i < buffer.left.size(); ++i)
        if (std::max(std::abs(buffer.left[i]), std::abs(buffer.right[i])) > overall * 1.0e-3f)
            lastLoud = i;

    INFO("measured -60 dB at " << static_cast<double>(lastLoud) / sampleRate << " s");
    INFO("tail " << tail << " s, peak " << overall << ", after tail " << after << " ("
                 << 20.0 * std::log10(after / overall) << " dB)");
    CHECK(after < overall * 1.0e-3f);
    // ...but not wildly overestimated: halfway through, the tail is still clearly audible.
    CHECK(std::max(peak(buffer.left, tailStart / 2), peak(buffer.right, tailStart / 2)) > overall * 1.0e-3f);
}

TEST_CASE("BYPASS passes the dry input untouched", "[chain][bypass]")
{
    auto settings = makeDefaultSettings();
    settings.bypass = true;

    BokehWashChain chain;
    chain.prepare(48000.0);

    std::mt19937 rng{ 5u };
    StereoBuffer buffer{ 8192 };
    fillNoise(buffer, rng);
    const auto reference = buffer;

    processInBlocks(chain, buffer, 480, settings);

    CHECK(buffer.left == reference.left);
    CHECK(buffer.right == reference.right);
}

TEST_CASE("BYPASS keeps the chain running, so its tails come back", "[chain][bypass]")
{
    constexpr double sampleRate = 48000.0;
    auto settings = makeDefaultSettings();

    BokehWashChain chain;
    chain.prepare(sampleRate);

    std::mt19937 rng{ 6u };
    StereoBuffer noise{ 24000 };
    fillNoise(noise, rng);
    processInBlocks(chain, noise, 512, settings);

    // Bypassed: silence in, silence out once the 20 ms fade has passed.
    settings.bypass = true;
    StereoBuffer bypassed{ 4800 };
    processInBlocks(chain, bypassed, 512, settings);
    CHECK(peak(bypassed.left, 1200) == 0.0f);
    CHECK(peak(bypassed.right, 1200) == 0.0f);

    // Back in: the reverb and delay tails are still there.
    settings.bypass = false;
    StereoBuffer back{ 4800 };
    processInBlocks(chain, back, 512, settings);
    CHECK(peak(back.left, 1200) > 1.0e-3f);
}

TEST_CASE("BYPASS cross-fades without a jump", "[chain][bypass]")
{
    auto settings = makeDefaultSettings();
    settings.compOn = false;
    settings.eqOn = false;
    settings.symOn = false;
    settings.revOn = false;
    settings.outputDb = -12.0f; // the wet path is the input at a quarter of its level

    BokehWashChain chain;
    chain.prepare(48000.0);

    StereoBuffer buffer{ 4800 };
    std::fill(buffer.left.begin(), buffer.left.end(), 1.0f);
    std::fill(buffer.right.begin(), buffer.right.end(), 1.0f);
    processInBlocks(chain, buffer, 2400, settings);
    REQUIRE(buffer.left.back() < 0.26f);

    settings.bypass = true;
    StereoBuffer fade{ 4800 };
    std::fill(fade.left.begin(), fade.left.end(), 1.0f);
    std::fill(fade.right.begin(), fade.right.end(), 1.0f);
    processInBlocks(chain, fade, 64, settings);

    // A 20 ms ramp from about 0.25 to 1: no step larger than a ramp's.
    auto largestStep = 0.0f;
    for (std::size_t i = 1; i < fade.left.size(); ++i)
        largestStep = std::max(largestStep, std::abs(fade.left[i] - fade.left[i - 1]));
    CHECK(largestStep < 0.01f);
    CHECK(fade.left.back() == 1.0f);
}

TEST_CASE("POWER off passes the input, then restarts the chain from silence", "[chain][power]")
{
    constexpr double sampleRate = 48000.0;
    auto settings = makeDefaultSettings();

    BokehWashChain chain;
    chain.prepare(sampleRate);

    std::mt19937 rng{ 8u };
    StereoBuffer noise{ 24000 };
    fillNoise(noise, rng);
    processInBlocks(chain, noise, 512, settings);

    settings.powered = false;
    StereoBuffer off{ 4800 };
    fillNoise(off, rng);
    const auto offInput = off;
    processInBlocks(chain, off, 512, settings);
    // After the fade, the input itself.
    CHECK(std::equal(off.left.begin() + 1200, off.left.end(), offInput.left.begin() + 1200));
    CHECK(std::equal(off.right.begin() + 1200, off.right.end(), offInput.right.begin() + 1200));

    // Powered again with silence in: no stale tail from before.
    settings.powered = true;
    StereoBuffer on{ 4800 };
    processInBlocks(chain, on, 512, settings);
    CHECK(peak(on.left) < 1.0e-6f);
    CHECK(peak(on.right) < 1.0e-6f);
}

TEST_CASE("POWER on cross-fades even when the chain started off", "[chain][power]")
{
    auto settings = makeDefaultSettings();
    settings.compOn = false;
    settings.eqOn = false;
    settings.symOn = false;
    settings.revOn = false;
    settings.outputDb = -12.0f; // the wet path is the input at a quarter of its level
    settings.powered = false;

    // Prepared while off (a session saved with the host's bypass on): it rests from its first block.
    BokehWashChain chain;
    chain.prepare(48000.0);

    StereoBuffer off{ 4800 };
    std::fill(off.left.begin(), off.left.end(), 1.0f);
    std::fill(off.right.begin(), off.right.end(), 1.0f);
    processInBlocks(chain, off, 512, settings);
    REQUIRE(off.left.back() == 1.0f);

    settings.powered = true;
    StereoBuffer on{ 4800 };
    std::fill(on.left.begin(), on.left.end(), 1.0f);
    std::fill(on.right.begin(), on.right.end(), 1.0f);
    processInBlocks(chain, on, 64, settings);

    // A 20 ms ramp from 1 down to about 0.25, starting from the dry input: no step larger than a ramp's.
    auto largestStep = std::abs(on.left.front() - 1.0f);
    for (std::size_t i = 1; i < on.left.size(); ++i)
        largestStep = std::max(largestStep, std::abs(on.left[i] - on.left[i - 1]));
    CHECK(largestStep < 0.01f);
    CHECK(on.left.back() < 0.26f);
}

TEST_CASE("Gain reduction reads zero while bypassed or off", "[chain][comp][bypass]")
{
    auto settings = makeDefaultSettings();
    settings.compOn = true;
    settings.compThresholdDb = -40.0f;

    const auto bypass = GENERATE(true, false);
    BokehWashChain chain;
    chain.prepare(48000.0);

    StereoBuffer loud{ 512 };
    std::fill(loud.left.begin(), loud.left.end(), 0.9f);
    std::fill(loud.right.begin(), loud.right.end(), 0.9f);
    chain.process(loud.left.data(), loud.right.data(), 512, settings);
    REQUIRE(chain.getGainReductionDb() > 10.0f);

    (bypass ? settings.bypass : settings.powered) = bypass;
    for (auto block = 0; block < 10; ++block)
    {
        std::fill(loud.left.begin(), loud.left.end(), 0.9f);
        std::fill(loud.right.begin(), loud.right.end(), 0.9f);
        chain.process(loud.left.data(), loud.right.data(), 512, settings);
    }
    CHECK(chain.getGainReductionDb() == 0.0f);
}
