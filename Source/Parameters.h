#pragma once

#include "ParameterIds.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace bokehwash::params
{

/** The ParameterID version hint. Every parameter so far was added before the first release, so all share 1.
    A parameter added after a release gets the next number, so hosts (AU especially) see that the list grew. */
inline constexpr int version = 1;

[[nodiscard]] juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

} // namespace bokehwash::params
