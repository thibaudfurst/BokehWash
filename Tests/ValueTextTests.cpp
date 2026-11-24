#include "ui/ValueText.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using bokehwash::ui::decimalsForStep;
using bokehwash::ui::formatValue;
using bokehwash::ui::parseValue;
using bokehwash::ui::ValueFormat;
using Catch::Approx;

namespace
{
ValueFormat gain()
{
    return { -15.0, 15.0, 1, "dB", true, {} };
}

ValueFormat frequency()
{
    return { 400.0, 6300.0, 0, "Hz", false, {} };
}

ValueFormat seconds()
{
    return { 0.3, 40.0, 1, "s", false, {} };
}

ValueFormat ratio()
{
    return { 0.0, 3.0, 0, "", false, { "2:1", "4:1", "8:1", "INF:1" } };
}

ValueFormat order()
{
    return { 0.0, 1.0, 0, "", false, { "MOD > REV", "REV > MOD" } };
}
} // namespace

TEST_CASE("Decimals follow the parameter step", "[ui][valuetext]")
{
    CHECK(decimalsForStep(1.0) == 0);
    CHECK(decimalsForStep(0.1) == 1);
    CHECK(decimalsForStep(0.1f) == 1);
    CHECK(decimalsForStep(0.01) == 2);
}

TEST_CASE("Readouts: signs, units and kHz switching", "[ui][valuetext]")
{
    CHECK(formatValue(gain(), 1.0) == "+1.0dB");
    CHECK(formatValue(gain(), -5.0) == "-5.0dB");
    CHECK(formatValue(gain(), 0.0) == "0.0dB");
    CHECK(formatValue(gain(), -0.01) == "0.0dB");
    CHECK(formatValue(gain(), 2.5, true) == "+2.5 dB");

    CHECK(formatValue(frequency(), 999.0) == "999Hz");
    CHECK(formatValue(frequency(), 1000.0) == "1.000kHz");
    CHECK(formatValue(frequency(), 1234.0) == "1.234kHz");
    CHECK(formatValue(frequency(), 1236.0) == "1.236kHz");
    CHECK(formatValue(frequency(), 999.6) == "1.000kHz");
    CHECK(formatValue(frequency(), 6300.0, true) == "6.300 kHz");
    CHECK(formatValue({ 20.0, 20000.0, 0, "Hz", false, {} }, 999.4) == "999Hz");
    CHECK(formatValue({ 20.0, 20000.0, 1, "Hz", false, {} }, 1500.0) == "1.5000kHz");

    CHECK(formatValue({ 1.0, 10.0, 0, "", false, {} }, 6.0) == "6");
    CHECK(formatValue(ratio(), 3.0) == "INF:1");
    CHECK(formatValue(ratio(), 7.0) == "INF:1");
}

TEST_CASE("Typed numbers: units optional, k suffix, comma, clamping", "[ui][valuetext]")
{
    CHECK(parseValue(gain(), "-3") == Approx(-3.0));
    CHECK(parseValue(gain(), " -3 dB ") == Approx(-3.0));
    CHECK(parseValue(gain(), "+2.5dB") == Approx(2.5));
    CHECK(parseValue(gain(), ".5") == Approx(0.5));
    CHECK(parseValue(gain(), "1,5") == Approx(1.5));
    CHECK(parseValue(gain(), "40") == Approx(15.0));
    CHECK(parseValue(gain(), "-99") == Approx(-15.0));

    // The hand-rolled number parser rounds like the compiler does with literals.
    CHECK(parseValue(gain(), "0.1") == 0.1);
    CHECK(parseValue(gain(), "-12.345") == -12.345);
    CHECK(parseValue(gain(), "3.") == 3.0);
    CHECK(parseValue(gain(), "007.250") == 7.25);

    CHECK(parseValue(frequency(), "1.2k") == Approx(1200.0));
    CHECK(parseValue(frequency(), "1.2 kHz") == Approx(1200.0));
    CHECK(parseValue(frequency(), "800 Hz") == Approx(800.0));

    CHECK(parseValue(seconds(), "800ms") == Approx(0.8));
    CHECK(parseValue(seconds(), "3.4s") == Approx(3.4));
    CHECK(parseValue(seconds(), "100ms") == Approx(0.3));

    const ValueFormat milliseconds{ 0.1, 740.0, 1, "ms", false, {} };
    CHECK(parseValue(milliseconds, "0.5s") == Approx(500.0));
    CHECK(parseValue(milliseconds, "250ms") == Approx(250.0));
    CHECK(parseValue(milliseconds, "250") == Approx(250.0));
    CHECK(parseValue(milliseconds, "2s") == Approx(740.0));
}

TEST_CASE("Typed text with no number is rejected", "[ui][valuetext]")
{
    CHECK_FALSE(parseValue(gain(), "").has_value());
    CHECK_FALSE(parseValue(gain(), "dB").has_value());
    CHECK_FALSE(parseValue(gain(), "-").has_value());
    CHECK_FALSE(parseValue(gain(), ".").has_value());
}

TEST_CASE("Typed choices: names, heads before the colon", "[ui][valuetext]")
{
    CHECK(parseValue(ratio(), "4:1") == Approx(1.0));
    CHECK(parseValue(ratio(), "4") == Approx(1.0));
    CHECK(parseValue(ratio(), "inf") == Approx(3.0));
    CHECK(parseValue(ratio(), "INF:1") == Approx(3.0));
    CHECK_FALSE(parseValue(ratio(), "3").has_value());
    CHECK_FALSE(parseValue(ratio(), "").has_value());

    CHECK(parseValue(order(), "rev>mod") == Approx(1.0));
    CHECK(parseValue(order(), "MOD > REV") == Approx(0.0));
    CHECK_FALSE(parseValue(order(), "rev").has_value());
}
