#pragma once

#include <juce_graphics/juce_graphics.h>

namespace bokehwash::ui
{

enum class Weight
{
    medium,
    semiBold,
    bold,
    extraBold
};

/** The bundled typefaces (Barlow Condensed and Orbitron, both SIL OFL 1.1), loaded once.
    Hold it through juce::SharedResourcePointer so every open editor shares one copy. */
class Typefaces
{
public:
    Typefaces();

    [[nodiscard]] juce::Typeface::Ptr label(Weight weight) const;
    [[nodiscard]] juce::Typeface::Ptr logo() const { return orbitronBlack; }

private:
    juce::Typeface::Ptr medium, semiBold, bold, extraBold, orbitronBlack;
};

/** Barlow Condensed at a CSS pixel size, with CSS letter-spacing in pixels. */
[[nodiscard]] juce::FontOptions labelFont(float sizePx, Weight weight, float letterSpacingPx = 0.0f);

/** The Orbitron Black wordmark font. */
[[nodiscard]] juce::FontOptions logoFont(float sizePx, float letterSpacingPx = 0.0f);

} // namespace bokehwash::ui
