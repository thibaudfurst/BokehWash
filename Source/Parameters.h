#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace bokehwash::params
{

// Parameter IDs. Never rename these once released: hosts store automation by ID.
inline constexpr auto inputLevel = "input_level";

inline constexpr auto compOn = "comp_on";
inline constexpr auto compThreshold = "comp_threshold";
inline constexpr auto compRatio = "comp_ratio";
inline constexpr auto compAttack = "comp_attack";
inline constexpr auto compLevel = "comp_level";

inline constexpr auto eqOn = "eq_on";
inline constexpr auto eqLow = "eq_low";
inline constexpr auto eqMid = "eq_mid";
inline constexpr auto eqMidFreq = "eq_mid_freq";
inline constexpr auto eqHigh = "eq_high";

inline constexpr auto symOn = "sym_on";
inline constexpr auto symSpeed = "sym_speed";
inline constexpr auto symDepth = "sym_depth";
inline constexpr auto symMix = "sym_mix";

inline constexpr auto revOn = "rev_on";
inline constexpr auto delayLeft = "dly_left";
inline constexpr auto delayRight = "dly_right";
inline constexpr auto delayFeedback = "dly_feedback";
inline constexpr auto delayMix = "dly_mix";
inline constexpr auto reverbTime = "rev_time";
inline constexpr auto reverbHf = "rev_hf";
inline constexpr auto reverbPreDelay = "rev_predelay";
inline constexpr auto reverbMix = "rev_mix";

inline constexpr auto order = "order";
inline constexpr auto output = "output";

inline constexpr int version = 1;

[[nodiscard]] juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

} // namespace bokehwash::params
