#pragma once

#include "ui/Fonts.h"
#include "ui/Surfaces.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace bokehwash::ui
{

/** The rack's look: Barlow Condensed everywhere, dark plate colours for the stock widgets.
    The custom knobs, keys and readouts are drawn here as they arrive (phase 2 onwards).

    JUCE only asks the *default* LookAndFeel for typefaces (getTypefaceForFont), so overriding that here would do
    nothing. Instead every hook that picks a stock widget's font swaps the default face for Barlow. */
class BokehWashLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    BokehWashLookAndFeel();

    juce::Font getLabelFont(juce::Label& label) override;
    juce::Font getComboBoxFont(juce::ComboBox& box) override;
    juce::Font getPopupMenuFont() override;
    juce::Font getSliderPopupFont(juce::Slider& slider) override;
    juce::Font getTextButtonFont(juce::TextButton& button, int buttonHeight) override;

    void drawToggleButton(juce::Graphics& g, juce::ToggleButton& button, bool shouldDrawButtonAsHighlighted,
                          bool shouldDrawButtonAsDown) override;
    void changeToggleButtonWidthToFitText(juce::ToggleButton& button) override;

    juce::Rectangle<int> getTooltipBounds(const juce::String& tipText, juce::Point<int> screenPos,
                                          juce::Rectangle<int> parentArea) override;
    void drawTooltip(juce::Graphics& g, const juce::String& text, int width, int height) override;

private:
    /** `font` in Barlow Condensed (same height and style) if it is on the default sans-serif face. */
    [[nodiscard]] juce::Font withBarlow(const juce::Font& font) const;
    [[nodiscard]] juce::TextLayout layoutTooltip(const juce::String& text, juce::Colour colour) const;

    juce::SharedResourcePointer<Typefaces> typefaces;
    /** Keeps the painting helpers' grain and shadow masks alive while an editor is open. */
    juce::SharedResourcePointer<surfaces::PaintCache> paintCache;
};

} // namespace bokehwash::ui
