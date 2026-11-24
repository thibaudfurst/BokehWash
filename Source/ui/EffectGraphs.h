#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <atomic>
#include <initializer_list>
#include <vector>

namespace bokehwash::ui
{

/** A printed line-art graph in an EFFECT GRAPHICS section, drawn like the original unit's top cover. It reads its
    parameters' plain values and repaints only when one of them changed (the drawer polls it each frame). */
class EffectGraph : public juce::Component
{
public:
    /** Re-reads the parameters and repaints if any changed. */
    void poll();

protected:
    EffectGraph(juce::AudioProcessorValueTreeState& state, std::initializer_list<const char*> parameterIds);

    /** The plain value of the graph's parameter `index` (in constructor order). */
    [[nodiscard]] float value(std::size_t index) const { return values[index]; }

private:
    std::vector<std::atomic<float>*> sources;
    std::vector<float> values;
};

/** OUTPUT / INPUT axes with the static curve and THR, the RAT list, then the GR LED meter (3 dB per LED). */
class CompressorGraph final : public EffectGraph
{
public:
    explicit CompressorGraph(juce::AudioProcessorValueTreeState& state);

    /** The compressor's current gain reduction in dB (>= 0). */
    void setGainReduction(float decibels);

    void paint(juce::Graphics& g) override;

private:
    [[nodiscard]] juce::Rectangle<float> meterSlot() const;
    int litLeds = 0;
};

/** LoG / MiG / HiG with their signs, the response curve over a dotted 0 dB line, and the MiF range on the axis. */
class EqGraph final : public EffectGraph
{
public:
    explicit EqGraph(juce::AudioProcessorValueTreeState& state);

    /** The digital filters' response depends on it (bilinear warping near the top). */
    void setSampleRate(double newSampleRate);

    void paint(juce::Graphics& g) override;

private:
    double sampleRate = 48000.0;
};

/** Three LFO voices, a third of a cycle apart, scrolling at SPEED, swinging with DEPTH, inked by MIX. */
class SymphonicGraph final : public EffectGraph
{
public:
    explicit SymphonicGraph(juce::AudioProcessorValueTreeState& state);

    /** Scrolls the waves by `seconds` of time (they stand still while SYM is off). */
    void advance(double seconds);

    void paint(juce::Graphics& g) override;

private:
    double phase = 0.0; ///< in cycles
};

/** Direct line, the RV decay triangle with its HF slope, and the DLY / RVT dimensions under it. */
class ReverbGraph final : public EffectGraph
{
public:
    explicit ReverbGraph(juce::AudioProcessorValueTreeState& state);
    void paint(juce::Graphics& g) override;
};

/** Direct line, the left taps over the dimmed right ones (each repeat scaled by FB), and the L / R dimensions. */
class DelayGraph final : public EffectGraph
{
public:
    explicit DelayGraph(juce::AudioProcessorValueTreeState& state);
    void paint(juce::Graphics& g) override;
};

/** The stereo output meter beside the OUTPUT knob: L and R columns of 8 LEDs, 6 dB apart, red at 0 dBFS. */
class OutputMeter final : public juce::Component, public juce::SettableTooltipClient
{
public:
    OutputMeter();

    static constexpr int width = 27;
    static constexpr int height = 92;

    void setLevels(float leftDb, float rightDb);

    void paint(juce::Graphics& g) override;

private:
    int litLeft = 0, litRight = 0;
};

} // namespace bokehwash::ui
