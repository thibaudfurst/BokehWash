#pragma once

#include <juce_graphics/juce_graphics.h>

#include <span>

namespace bokehwash::ui
{

/** LED colours. */
enum class LedColour
{
    green,
    amber,
    red
};

/** A column of small rectangular LEDs in a recessed black slot (the output and GR meters). `colours` runs top to
    bottom; the bottom `litCount` LEDs are lit. `slot` is the whole slot, 2 px padding and 2 px gaps inside. */
void drawLedBar(juce::Graphics& g, juce::Rectangle<float> slot, std::span<const LedColour> colours, int litCount);

/** Where LED `index` (0 = top) of an `count`-LED bar sits inside `slot`. */
[[nodiscard]] juce::Rectangle<float> ledBounds(juce::Rectangle<float> slot, int count, int index);

} // namespace bokehwash::ui
