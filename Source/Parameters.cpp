#include "Parameters.h"

#include "BokehWashDefaults.h"

namespace bokehwash::params
{

namespace
{
namespace d = defaults;

using Attributes = juce::AudioParameterFloatAttributes;

juce::NormalisableRange<float> skewedRange(float min, float max, float interval, float centre)
{
    juce::NormalisableRange<float> range{ min, max, interval };
    range.setSkewForCentre(centre);
    return range;
}

std::unique_ptr<juce::AudioParameterFloat> makeFloat(const char* id, const juce::String& name,
                                                     juce::NormalisableRange<float> range, float defaultValue,
                                                     const juce::String& unit)
{
    return std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ id, version }, name, range,
                                                       defaultValue, Attributes{}.withLabel(unit));
}

std::unique_ptr<juce::AudioParameterBool> makeBool(const char* id, const juce::String& name, bool defaultValue)
{
    return std::make_unique<juce::AudioParameterBool>(juce::ParameterID{ id, version }, name, defaultValue);
}

std::unique_ptr<juce::AudioParameterChoice> makeChoice(const char* id, const juce::String& name,
                                                       const juce::StringArray& choices, int defaultIndex)
{
    return std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{ id, version }, name, choices,
                                                        defaultIndex);
}
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    // Not on the original hardware unit's chart (its input level is an analogue knob marked 0-10,
    // with no published dB range): a digital gain before COMP, so the input can drive the
    // compressor and the rest of the chain. Skewed so 0 dB sits at mid-travel: a 0-10 knob
    // shows normalised value x 10, with unity gain at 5.
    layout.add(makeFloat(inputLevel, "Input Level", skewedRange(-24.0f, 12.0f, 0.1f, 0.0f), d::inputDb, "dB"));

    // Ranges follow the original hardware unit parameter chart.
    layout.add(std::make_unique<juce::AudioProcessorParameterGroup>(
        "comp", "Compressor", "|", makeBool(compOn, "Comp On", d::compOn),
        makeFloat(compThreshold, "Comp Threshold", { -60.0f, 0.0f, 0.1f }, d::compThresholdDb, "dB"),
        makeChoice(compRatio, "Comp Ratio", { "2:1", "4:1", "8:1", "INF:1" }, d::compRatioIndex),
        makeFloat(compAttack, "Comp Attack", skewedRange(1.0f, 20.0f, 0.1f, 5.0f), d::compAttackMs, "ms"),
        makeFloat(compLevel, "Comp Level", { -41.0f, 24.0f, 0.1f }, d::compLevelDb, "dB")));

    layout.add(std::make_unique<juce::AudioProcessorParameterGroup>(
        "eq", "EQ", "|", makeBool(eqOn, "EQ On", d::eqOn),
        makeFloat(eqLow, "EQ Low", { -15.0f, 15.0f, 0.1f }, d::eqLowDb, "dB"),
        makeFloat(eqMid, "EQ Mid", { -15.0f, 15.0f, 0.1f }, d::eqMidDb, "dB"),
        makeFloat(eqMidFreq, "EQ Mid Freq", skewedRange(400.0f, 6300.0f, 1.0f, 1600.0f), d::eqMidHz, "Hz"),
        makeFloat(eqHigh, "EQ High", { -15.0f, 15.0f, 0.1f }, d::eqHighDb, "dB")));

    layout.add(std::make_unique<juce::AudioProcessorParameterGroup>(
        "sym", "Symphonic", "|", makeBool(symOn, "Sym On", d::symOn),
        makeFloat(symSpeed, "Sym Speed", skewedRange(0.1f, 20.0f, 0.01f, 2.0f), d::symSpeedHz, "Hz"),
        makeFloat(symDepth, "Sym Depth", { 0.0f, 100.0f, 1.0f }, d::symDepthPercent, "%"),
        makeFloat(symMix, "Sym Mix", { 0.0f, 100.0f, 1.0f }, d::symMixPercent, "%")));

    layout.add(std::make_unique<juce::AudioProcessorParameterGroup>(
        "rev", "Delay/Reverb", "|", makeBool(revOn, "Rev On", d::revOn),
        makeFloat(delayLeft, "Delay Left", skewedRange(0.1f, 740.0f, 0.1f, 250.0f), d::delayLeftMs, "ms"),
        makeFloat(delayRight, "Delay Right", skewedRange(0.1f, 740.0f, 0.1f, 250.0f), d::delayRightMs, "ms"),
        makeFloat(delayFeedback, "Delay Feedback", { 0.0f, 100.0f, 1.0f }, d::delayFeedbackPercent, "%"),
        makeFloat(delayMix, "Delay Mix", { 0.0f, 100.0f, 1.0f }, d::delayMixPercent, "%"),
        makeFloat(reverbTime, "Reverb Time", skewedRange(0.3f, 40.0f, 0.1f, 4.0f), d::reverbTimeSeconds, "s"),
        makeFloat(reverbHf, "Reverb HF", { 1.0f, 10.0f, 1.0f }, d::reverbHf, ""),
        makeFloat(reverbPreDelay, "Reverb Pre-delay", skewedRange(0.0f, 200.0f, 0.1f, 40.0f),
                  d::reverbPreDelayMs, "ms"),
        makeFloat(reverbMix, "Reverb Mix", { 0.0f, 100.0f, 1.0f }, d::reverbMixPercent, "%")));

    layout.add(makeChoice(order, "Block Order", { "MOD > REV", "REV > MOD" }, d::orderIndex));
    layout.add(makeFloat(output, "Output", { -24.0f, 6.0f, 0.1f }, d::outputDb, "dB"));

    // POWER (the host's bypass) and the panel's BYPASS compare, added last so older states keep their order.
    layout.add(makeBool(hostBypass, "Host Bypass", d::hostBypass));
    layout.add(makeBool(panelBypass, "Panel Bypass", d::panelBypass));

    return layout;
}

} // namespace bokehwash::params
