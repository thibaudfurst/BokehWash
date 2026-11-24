#pragma once

#include <array>

namespace bokehwash
{

/** Topology-preserving-transform state variable filter (Andrew Simper / Cytomic,
    "SvfLinearTrapOptimised2"). Stable when its coefficients change every sample,
    which makes it safe to modulate. Two independent channel states. */
class SvfFilter
{
public:
    enum class Type
    {
        Bell,
        LowShelf,
        HighShelf
    };

    void setup(Type type, double sampleRate, float frequencyHz, float q, float gainDb) noexcept;
    void reset() noexcept;

    [[nodiscard]] float process(float input, int channel) noexcept
    {
        auto& s = state[static_cast<std::size_t>(channel)];
        const auto v3 = input - s.ic2eq;
        const auto v1 = a1 * s.ic1eq + a2 * v3;
        const auto v2 = s.ic2eq + a2 * s.ic1eq + a3 * v3;
        s.ic1eq = 2.0f * v1 - s.ic1eq;
        s.ic2eq = 2.0f * v2 - s.ic2eq;
        return m0 * input + m1 * v1 + m2 * v2;
    }

private:
    struct State
    {
        float ic1eq = 0.0f;
        float ic2eq = 0.0f;
    };

    std::array<State, 2> state{};
    float a1 = 0.0f, a2 = 0.0f, a3 = 0.0f;
    float m0 = 1.0f, m1 = 0.0f, m2 = 0.0f;
};

/** The original hardware unit's EQ block: low shelf, sweepable mid bell, high shelf (each +/-15 dB). */
class ThreeBandEq
{
public:
    static constexpr float lowShelfHz = 280.0f;
    static constexpr float highShelfHz = 6300.0f;
    static constexpr float shelfQ = 0.707f;
    static constexpr float midQ = 0.9f;

    void prepare(double sampleRate) noexcept;
    void reset() noexcept;

    /** Call at control rate (once per sub-block). Coefficients are only recomputed
        when a value changes. */
    void setParameters(float lowDb, float midDb, float midHz, float highDb) noexcept;
    void process(float* left, float* right, int numSamples) noexcept;

private:
    double sampleRate = 44100.0;
    std::array<float, 4> lastValues{}; // lowDb, midDb, midHz, highDb
    bool hasValues = false;
    SvfFilter low, mid, high;
};

} // namespace bokehwash
