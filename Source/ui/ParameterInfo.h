#pragma once

#include "ui/ValueText.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace bokehwash::ui
{

/** What the drawer prints for one parameter, plus how its readout formats and parses values. */
struct ParameterInfo
{
    juce::String shortLabel; ///< printed over the knob: "THRESHOLD", "MID FREQ"
    juce::String fullName;   ///< tooltip heading: the parameter's own name, "Comp Threshold"
    bool bipolar = false;    ///< tick ring lights from the centre (EQ gains)
    ValueFormat format;
};

/** Builds the info for a parameter of this plugin from its ID and the parameter itself (range, unit, choices). */
[[nodiscard]] ParameterInfo makeParameterInfo(const juce::RangedAudioParameter& parameter);

/** The tooltip for a knob: full name, range and default, then how to use it. */
[[nodiscard]] juce::String knobTooltip(const juce::RangedAudioParameter& parameter, const ParameterInfo& info);

/** The tooltip for a value readout. */
[[nodiscard]] juce::String readoutTooltip(const ParameterInfo& info);

} // namespace bokehwash::ui
