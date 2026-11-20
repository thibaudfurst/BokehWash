#include "dsp/DelayLine.h"
#include "dsp/LinearSmoother.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using namespace bokehwash;
using Catch::Approx;

TEST_CASE("LinearSmoother ramps linearly and lands exactly on the target", "[helpers][smoother]")
{
    LinearSmoother smoother;
    smoother.reset(1000.0, 0.01); // 10-sample ramp
    smoother.setCurrentAndTarget(0.0f);
    smoother.setTarget(1.0f);

    for (int i = 1; i <= 10; ++i)
    {
        REQUIRE(smoother.isSmoothing());
        CHECK(smoother.next() == Approx(0.1f * static_cast<float>(i)).margin(1.0e-6));
    }

    CHECK_FALSE(smoother.isSmoothing());
    CHECK(smoother.next() == 1.0f);
}

TEST_CASE("LinearSmoother retargeted mid-ramp starts a new full ramp from where it is", "[helpers][smoother]")
{
    LinearSmoother smoother;
    smoother.reset(1000.0, 0.01);
    smoother.setCurrentAndTarget(0.0f);
    smoother.setTarget(1.0f);
    for (int i = 0; i < 5; ++i)
        (void) smoother.next(); // now at 0.5

    smoother.setTarget(0.0f);
    float value = 0.5f;
    for (int i = 1; i <= 10; ++i)
    {
        value = smoother.next();
        CHECK(value == Approx(0.5f - 0.05f * static_cast<float>(i)).margin(1.0e-6));
    }
    CHECK(value == 0.0f);
    CHECK_FALSE(smoother.isSmoothing());
}

TEST_CASE("LinearSmoother ignores a repeated target", "[helpers][smoother]")
{
    LinearSmoother smoother;
    smoother.reset(1000.0, 0.01);
    smoother.setCurrentAndTarget(0.0f);
    smoother.setTarget(1.0f);
    for (int i = 0; i < 5; ++i)
        (void) smoother.next();

    smoother.setTarget(1.0f); // must not restart the ramp
    for (int i = 0; i < 5; ++i)
        (void) smoother.next();
    CHECK_FALSE(smoother.isSmoothing());
}

TEST_CASE("LinearSmoother snapToTarget ends the ramp", "[helpers][smoother]")
{
    LinearSmoother smoother;
    smoother.reset(1000.0, 0.01);
    smoother.setCurrentAndTarget(0.0f);
    smoother.setTarget(1.0f);
    (void) smoother.next();

    smoother.snapToTarget();
    CHECK_FALSE(smoother.isSmoothing());
    CHECK(smoother.next() == 1.0f);
}

TEST_CASE("DelayLine read-before-push convention", "[helpers][delayline]")
{
    DelayLine line;
    line.prepare(16);

    CHECK(line.read(1) == 0.0f); // nothing pushed yet
    line.push(5.0f);
    CHECK(line.read(1) == 5.0f); // a delay of 1 returns the last push

    for (int i = 1; i <= 20; ++i)
        line.push(static_cast<float>(i));
    for (int d = 1; d <= 16; ++d)
        CHECK(line.read(d) == static_cast<float>(21 - d));
}

TEST_CASE("DelayLine Hermite read is exact at integers and on linear data", "[helpers][delayline]")
{
    DelayLine line;
    line.prepare(64);
    for (int i = 0; i < 64; ++i)
        line.push(static_cast<float>(i)); // read(d) == 64 - d

    for (int d = 2; d <= 40; ++d)
        CHECK(line.readHermite(static_cast<float>(d)) == Approx(line.read(d)).margin(1.0e-4));

    // A cubic Hermite through a straight line reproduces it exactly.
    CHECK(line.readHermite(5.5f) == Approx(58.5f).margin(1.0e-4));
    CHECK(line.readHermite(10.25f) == Approx(53.75f).margin(1.0e-4));

    // Delays below 2 are clamped to 2.
    CHECK(line.readHermite(0.5f) == Approx(line.read(2)).margin(1.0e-4));
}
