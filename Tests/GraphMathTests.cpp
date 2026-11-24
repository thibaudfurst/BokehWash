#include "dsp/Compressor.h"
#include "dsp/MeterLevels.h"
#include "dsp/SvfEq.h"
#include "ui/GraphMath.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <numbers>
#include <vector>

namespace graph = bokehwash::ui::graph;
using Catch::Approx;

namespace
{
/** Steady-state gain in dB of the real EQ for a sine at `hz` (48 kHz). */
double measuredEqDb(double hz, float lowDb, float midDb, float midHz, float highDb)
{
    constexpr double sampleRate = 48000.0;
    constexpr int length = 48000;
    constexpr int settle = 24000;

    bokehwash::ThreeBandEq eq;
    eq.prepare(sampleRate);
    eq.setParameters(lowDb, midDb, midHz, highDb);

    std::vector<float> left(length), right(length);
    for (int i = 0; i < length; ++i)
        left[i] = right[i] = static_cast<float>(std::sin(2.0 * std::numbers::pi * hz * i / sampleRate));

    const auto input = left;
    eq.process(left.data(), right.data(), length);

    double in = 0.0, out = 0.0;
    for (int i = settle; i < length; ++i)
    {
        in += static_cast<double>(input[i]) * input[i];
        out += static_cast<double>(left[i]) * left[i];
    }
    return 10.0 * std::log10(out / in);
}
} // namespace

TEST_CASE("EQ graph: flat settings draw a flat line", "[ui][graph]")
{
    for (const auto hz : { 20.0, 280.0, 1000.0, 6300.0, 20000.0 })
        CHECK(graph::eqResponseDb(hz, 0.0, 0.0, 1000.0, 0.0) == Approx(0.0).margin(1e-9));
}

TEST_CASE("EQ graph: each band reaches its gain where it should", "[ui][graph]")
{
    CHECK(graph::eqResponseDb(20.0, 12.0, 0.0, 1000.0, 0.0) == Approx(12.0).margin(0.6));
    CHECK(graph::eqResponseDb(20000.0, 12.0, 0.0, 1000.0, 0.0) == Approx(0.0).margin(0.1));
    CHECK(graph::eqResponseDb(1600.0, 0.0, -9.0, 1600.0, 0.0) == Approx(-9.0).margin(1e-6));
    CHECK(graph::eqResponseDb(20000.0, 0.0, 0.0, 1000.0, 10.0) == Approx(10.0).margin(0.6));
    CHECK(graph::eqResponseDb(20.0, 0.0, 0.0, 1000.0, 10.0) == Approx(0.0).margin(0.1));
}

TEST_CASE("EQ graph: shelves sit at the manual's corners (half gain)", "[ui][graph]")
{
    CHECK(graph::eqResponseDb(280.0, 12.0, 0.0, 1000.0, 0.0) == Approx(6.0).margin(0.05));
    CHECK(graph::eqResponseDb(6300.0, 0.0, 0.0, 1000.0, 10.0) == Approx(5.0).margin(0.05));
}

TEST_CASE("EQ graph matches the real filters", "[ui][graph]")
{
    struct Setting
    {
        float low, mid, midHz, high;
    };
    for (const auto s : { Setting{ 1.0f, -5.0f, 1000.0f, 0.0f }, Setting{ 15.0f, 15.0f, 400.0f, -15.0f },
                          Setting{ -15.0f, -12.0f, 6300.0f, 15.0f } })
        for (const auto hz : { 60.0, 250.0, 1000.0, 3000.0, 8000.0 })
        {
            INFO("low " << s.low << " mid " << s.mid << " @ " << s.midHz << " high " << s.high << ", " << hz << " Hz");
            CHECK(graph::eqResponseDb(hz, s.low, s.mid, s.midHz, s.high)
                  == Approx(measuredEqDb(hz, s.low, s.mid, s.midHz, s.high)).margin(0.25));
        }
}

TEST_CASE("Compressor graph uses the DSP's curve", "[ui][graph]")
{
    // Far below the knee: no reduction. Far above: slope x overshoot. LEVEL adds on top.
    CHECK(graph::compressorGainReductionDb(-60.0, -20.0, 1) == Approx(0.0));
    CHECK(graph::compressorGainReductionDb(-8.0, -20.0, 1) == Approx(0.75 * 12.0));
    CHECK(graph::compressorGainReductionDb(0.0, -40.0, 3) == Approx(40.0));
    CHECK(graph::compressorOutputDb(-8.0, -20.0, 0, 6.0) == Approx(-8.0 - 6.0 + 6.0));

    // Same numbers as the compressor itself, through the knee.
    for (auto in = -30.0f; in <= -10.0f; in += 0.5f)
        CHECK(graph::compressorGainReductionDb(in, -20.0, 2)
              == Approx(bokehwash::Compressor::staticGainReductionDb(
                  in, -20.0f, bokehwash::Compressor::slopeFor(bokehwash::CompressorRatio::EightToOne))));

    // The knee is continuous at both edges.
    const auto k = bokehwash::Compressor::kneeDb / 2.0;
    CHECK(graph::compressorGainReductionDb(-20.0 - k, -20.0, 0) == Approx(0.0).margin(1e-6));
    CHECK(graph::compressorGainReductionDb(-20.0 + k, -20.0, 0) == Approx(0.5 * k).margin(1e-5));
}

TEST_CASE("Graph helpers: HF decay, wave rate, LED counts", "[ui][graph]")
{
    CHECK(graph::reverbHfDecaySeconds(4.0, 10.0) == Approx(4.0));
    CHECK(graph::reverbHfDecaySeconds(4.0, 5.0) == Approx(2.0));
    CHECK(graph::symphonicDisplayRateHz(1.6) == Approx(1.6));
    CHECK(graph::symphonicDisplayRateHz(12.0) == Approx(5.0));

    // Generic LED count: LED i lights above firstDb + i x stepDb.
    CHECK(graph::litLeds(-60.0, -45.0, 6.0, 8) == 0);
    CHECK(graph::litLeds(-44.0, -45.0, 6.0, 8) == 1);
    CHECK(graph::litLeds(-4.0, -45.0, 6.0, 8) == 7);
}

TEST_CASE("Output meter: the red LED means 0 dBFS or more", "[ui][meters]")
{
    CHECK(graph::outputMeterLitLeds(-100.0) == 0);
    CHECK(graph::outputMeterLitLeds(-42.5) == 0);
    CHECK(graph::outputMeterLitLeds(-42.0) == 1);
    CHECK(graph::outputMeterLitLeds(-6.0) == 7);
    CHECK(graph::outputMeterLitLeds(-2.0) == 7);
    CHECK(graph::outputMeterLitLeds(-0.01) == 7);
    CHECK(graph::outputMeterLitLeds(0.0) == 8); // a full-scale sample (gain 1.0)
    CHECK(graph::outputMeterLitLeds(3.0) == 8);
}

TEST_CASE("Meter levels keep the largest value until taken", "[ui][meters]")
{
    bokehwash::MeterLevels meters;
    meters.push(0.2f, 0.5f, 0.4f, 3.0f);
    meters.push(0.1f, 0.9f, 0.3f, 1.0f);

    const auto first = meters.take();
    CHECK(first.inputPeak == Approx(0.2f));
    CHECK(first.outputPeakLeft == Approx(0.9f));
    CHECK(first.outputPeakRight == Approx(0.4f));
    CHECK(first.gainReductionDb == Approx(3.0f));

    const auto second = meters.take();
    CHECK(second.inputPeak == 0.0f);
    CHECK(second.outputPeakLeft == 0.0f);
    CHECK(second.gainReductionDb == 0.0f);
}
