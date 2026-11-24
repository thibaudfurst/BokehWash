#pragma once

#include <juce_graphics/juce_graphics.h>

namespace bokehwash::ui
{

/** The printed BOKEH WASH wordmark: two wide words in Orbitron Black, stretched 12 %, with a slight shadow above
    and below like the panel's other printing. `sizePx` 23 with a 22 px gap is the panel's; the tracking scales
    with the size. */
struct Wordmark
{
    float sizePx = 23.0f;
    float gap = 22.0f;

    /** From the first letter's left edge to the last letter's right edge. */
    [[nodiscard]] float width() const;
    /** Draws it with its left edge at `x`, centred vertically on a row from `top`, 24 px tall at 23 px. */
    void draw(juce::Graphics& g, float x, float top, juce::Colour colour) const;
};

} // namespace bokehwash::ui
