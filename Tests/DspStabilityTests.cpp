#include "TestHelpers.h"

#include "dsp/Compressor.h"
#include "dsp/FdnReverb.h"
#include "dsp/StereoDelay.h"
#include "dsp/SvfEq.h"
#include "dsp/Symphonic.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

using namespace bokehwash;
using namespace bokehwash::test;

namespace
{
constexpr int controlBlock = 32;

/** Runs `seconds` of noise through `process`, calling `randomise` every control block. */
template <typename Randomise, typename Process>
StereoBuffer runRandomised(double sampleRate, double seconds, Randomise&& randomise, Process&& process)
{
    std::mt19937 rng{ 1234u };
    StereoBuffer buffer{ static_cast<std::size_t>(sampleRate * seconds) };
    fillNoise(buffer, rng);

    const auto total = static_cast<int>(buffer.left.size());
    for (int offset = 0; offset < total; offset += controlBlock)
    {
        const auto n = std::min(controlBlock, total - offset);
        randomise(rng);
        process(buffer.left.data() + offset, buffer.right.data() + offset, n);
    }
    return buffer;
}

float uniform(std::mt19937& rng, float min, float max)
{
    return std::uniform_real_distribution<float>(min, max)(rng);
}
} // namespace

TEST_CASE("SVF EQ stays stable under per-block random modulation", "[dsp][eq]")
{
    const auto sampleRate = GENERATE(44100.0, 96000.0);
    ThreeBandEq eq;
    eq.prepare(sampleRate);

    const auto out = runRandomised(
        sampleRate, 3.0,
        [&](std::mt19937& rng)
        {
            eq.setParameters(uniform(rng, -15.0f, 15.0f), uniform(rng, -15.0f, 15.0f),
                             uniform(rng, 400.0f, 6300.0f), uniform(rng, -15.0f, 15.0f));
        },
        [&](float* l, float* r, int n) { eq.process(l, r, n); });

    CHECK(allFinite(out.left));
    CHECK(allFinite(out.right));
    CHECK(peak(out.left) < 12.0f);
    CHECK(peak(out.right) < 12.0f);
}

TEST_CASE("SVF bell at 0 dB is transparent", "[dsp][eq]")
{
    ThreeBandEq eq;
    eq.prepare(48000.0);
    eq.setParameters(0.0f, 0.0f, 1000.0f, 0.0f);

    std::mt19937 rng{ 7u };
    StereoBuffer buffer{ 4096 };
    fillNoise(buffer, rng);
    const auto reference = buffer.left;

    eq.process(buffer.left.data(), buffer.right.data(), static_cast<int>(buffer.left.size()));

    for (std::size_t i = 0; i < reference.size(); ++i)
        REQUIRE(std::abs(buffer.left[i] - reference[i]) < 1.0e-4f);
}

TEST_CASE("Compressor output is finite and gain-limited", "[dsp][comp]")
{
    Compressor comp;
    comp.prepare(48000.0);

    const auto out = runRandomised(
        48000.0, 3.0,
        [&](std::mt19937& rng)
        {
            const auto ratio = static_cast<CompressorRatio>(std::uniform_int_distribution<int>(0, 3)(rng));
            comp.setParameters(uniform(rng, -60.0f, 0.0f), ratio, uniform(rng, 1.0f, 20.0f),
                               uniform(rng, -41.0f, 24.0f));
        },
        [&](float* l, float* r, int n) { comp.process(l, r, n); });

    CHECK(allFinite(out.left));
    CHECK(allFinite(out.right));
    CHECK(peak(out.left) < 2.0f); // measured ~0.46 (bound 7.9 = 0.5 input at +24 dB, no reduction)
}

TEST_CASE("Compressor reduces gain above threshold", "[dsp][comp]")
{
    Compressor comp;
    comp.prepare(48000.0);
    comp.setParameters(-20.0f, CompressorRatio::Infinite, 1.0f, 0.0f);

    StereoBuffer buffer{ 48000 };
    std::fill(buffer.left.begin(), buffer.left.end(), 0.5f); // about -6 dBFS
    std::fill(buffer.right.begin(), buffer.right.end(), 0.5f);
    comp.process(buffer.left.data(), buffer.right.data(), 48000);

    // Settled output should sit near the -20 dB threshold (0.1), well below 0.5.
    CHECK(buffer.left.back() < 0.15f);
    CHECK(buffer.left.back() > 0.05f);
}

TEST_CASE("Symphonic stays bounded across its full speed and depth range", "[dsp][sym]")
{
    const auto sampleRate = GENERATE(44100.0, 96000.0);
    Symphonic sym;
    sym.prepare(sampleRate);

    const auto out = runRandomised(
        sampleRate, 3.0,
        [&](std::mt19937& rng)
        { sym.setParameters(uniform(rng, 0.1f, 20.0f), uniform(rng, 0.0f, 1.0f), uniform(rng, 0.0f, 1.0f)); },
        [&](float* l, float* r, int n) { sym.process(l, r, n); });

    CHECK(allFinite(out.left));
    CHECK(allFinite(out.right));
    CHECK(peak(out.left) <= 1.0f);
    CHECK(peak(out.right) <= 1.0f);
}

TEST_CASE("Stereo delay does not run away at 100% feedback", "[dsp][delay]")
{
    StereoDelay delay;
    delay.prepare(48000.0);

    const auto out = runRandomised(
        48000.0, 10.0,
        [&](std::mt19937& rng)
        { delay.setParameters(uniform(rng, 0.1f, 740.0f), uniform(rng, 0.1f, 740.0f), 1.0f, 1.0f); },
        [&](float* l, float* r, int n) { delay.process(l, r, n); });

    CHECK(allFinite(out.left));
    CHECK(allFinite(out.right));
    CHECK(peak(out.left) < 5.0f);
    CHECK(peak(out.right) < 5.0f);
}

TEST_CASE("Delay produces the echo at the requested time", "[dsp][delay]")
{
    constexpr double sampleRate = 48000.0;
    StereoDelay delay;
    delay.prepare(sampleRate);
    delay.setParameters(100.0f, 200.0f, 0.0f, 1.0f);

    StereoBuffer buffer{ 24000 };
    buffer.left[0] = 1.0f;
    buffer.right[0] = 1.0f;
    delay.process(buffer.left.data(), buffer.right.data(), 24000);

    const auto argmax = [](const std::vector<float>& v)
    { return std::distance(v.begin(), std::max_element(v.begin(), v.end())); };

    CHECK(std::abs(argmax(buffer.left) - 4800) <= 1);
    CHECK(std::abs(argmax(buffer.right) - 9600) <= 1);
}

TEST_CASE("FDN reverb stays bounded up to a 40 s decay", "[dsp][reverb]")
{
    const auto sampleRate = GENERATE(44100.0, 96000.0);
    FdnReverb reverb;
    reverb.prepare(sampleRate);

    const auto out = runRandomised(
        sampleRate, 5.0,
        [&](std::mt19937& rng)
        {
            reverb.setParameters(uniform(rng, 0.3f, 40.0f), uniform(rng, 1.0f, 10.0f), uniform(rng, 0.0f, 200.0f),
                                 1.0f);
        },
        [&](float* l, float* r, int n) { reverb.process(l, r, n); });

    CHECK(allFinite(out.left));
    CHECK(allFinite(out.right));
    // Input noise peaks at 0.5; the wet output sits near the input's level (noise crest factor ~3.5).
    CHECK(peak(out.left) < 2.0f);
    CHECK(peak(out.right) < 2.0f);
}

TEST_CASE("FDN reverb decays at roughly the requested RT60", "[dsp][reverb]")
{
    constexpr double sampleRate = 48000.0;
    constexpr float rt60 = 1.0f;
    FdnReverb reverb;
    reverb.prepare(sampleRate);
    reverb.setParameters(rt60, 10.0f, 0.0f, 1.0f);

    StereoBuffer buffer{ static_cast<std::size_t>(sampleRate * 3.0) };
    buffer.left[0] = 1.0f;
    buffer.right[0] = 1.0f;
    reverb.process(buffer.left.data(), buffer.right.data(), static_cast<int>(buffer.left.size()));

    const auto rmsWindow = [&](double startSeconds)
    {
        const auto begin = static_cast<std::size_t>(startSeconds * sampleRate);
        const auto length = static_cast<std::size_t>(0.1 * sampleRate);
        double sum = 0.0;
        for (std::size_t i = begin; i < begin + length; ++i)
            sum += static_cast<double>(buffer.left[i]) * buffer.left[i];
        return std::sqrt(sum / static_cast<double>(length));
    };

    // Between 0.5 s and 1.5 s the level should fall by about 60 dB.
    const auto dropDb = 20.0 * std::log10(rmsWindow(0.5) / rmsWindow(1.5));
    CHECK(dropDb > 45.0);
    CHECK(dropDb < 75.0);
}

namespace
{
double rms(const std::vector<float>& samples, std::size_t begin, std::size_t end)
{
    double sum = 0.0;
    for (std::size_t i = begin; i < end; ++i)
        sum += static_cast<double>(samples[i]) * samples[i];
    return std::sqrt(sum / static_cast<double>(end - begin));
}
} // namespace

TEST_CASE("FDN reverb level stays within a few dB across the Reverb Time range", "[dsp][reverb]")
{
    constexpr double sampleRate = 48000.0;
    constexpr double seconds = 15.0;
    constexpr float inputAmplitude = 0.25f;

    std::mt19937 rng{ 321u };
    StereoBuffer input{ static_cast<std::size_t>(sampleRate * seconds) };
    fillNoise(input, rng, inputAmplitude);

    const auto measureFrom = static_cast<std::size_t>(sampleRate * (seconds - 3.0));
    const auto inputRms = rms(input.left, measureFrom, input.left.size());

    double minDb = 1.0e9;
    double maxDb = -1.0e9;
    for (const auto rt : { 0.3f, 1.0f, 3.4f, 10.0f, 40.0f })
    {
        FdnReverb reverb;
        reverb.prepare(sampleRate);
        reverb.setParameters(rt, 10.0f, 0.0f, 1.0f);

        auto buffer = input;
        reverb.process(buffer.left.data(), buffer.right.data(), static_cast<int>(buffer.left.size()));

        const auto levelDb = 20.0 * std::log10(rms(buffer.left, measureFrom, buffer.left.size()) / inputRms);
        INFO("RT60 " << rt << " s -> " << levelDb << " dB re input");
        CHECK(levelDb < 3.0); // never much louder than the input
        if (rt == 3.4f)
            CHECK(std::abs(levelDb) < 1.5); // factory RVT: the wet level matches the dry input
        minDb = std::min(minDb, levelDb);
        maxDb = std::max(maxDb, levelDb);
    }

    INFO("swing " << (maxDb - minDb) << " dB");
    CHECK(maxDb - minDb <= 8.0);
}

TEST_CASE("FDN reverb HF control damps high frequencies faster", "[dsp][reverb]")
{
    constexpr double sampleRate = 48000.0;

    // Share of the tail's energy in its first difference: a crude high-band measure.
    const auto highShare = [&](float hf)
    {
        FdnReverb reverb;
        reverb.prepare(sampleRate);
        reverb.setParameters(2.0f, hf, 0.0f, 1.0f);

        StereoBuffer buffer{ static_cast<std::size_t>(sampleRate * 1.5) };
        buffer.left[0] = 1.0f;
        buffer.right[0] = 1.0f;
        reverb.process(buffer.left.data(), buffer.right.data(), static_cast<int>(buffer.left.size()));

        double total = 0.0;
        double high = 0.0;
        for (auto i = static_cast<std::size_t>(sampleRate * 1.0); i < buffer.left.size(); ++i)
        {
            const double x = buffer.left[i];
            const double d = x - buffer.left[i - 1];
            total += x * x;
            high += d * d;
        }
        return high / total;
    };

    const auto bright = highShare(10.0f);
    const auto dark = highShare(1.0f);
    INFO("high-band share: HF 10 = " << bright << ", HF 1 = " << dark);
    CHECK(dark < 0.5 * bright);
}
