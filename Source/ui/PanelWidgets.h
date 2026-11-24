#pragma once

#include "ui/PanelController.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace bokehwash::ui
{

/** The panel's display window: a 15 x 2 dot-matrix LCD with the 7-segment program number, its decimal point and
    the BYPASS annunciator, in the unit's backlit yellow-green or as green on black. A click switches the style.
    Its bounds are the dark window plus a 4 px margin for the hover and focus rings. */
class LcdDisplay final : public juce::Button
{
public:
    LcdDisplay();

    static constexpr int margin = 4;

    void setContent(const panel::Display& display);
    void setGreen(bool green);

    void paintButton(juce::Graphics& g, bool isMouseOver, bool isButtonDown) override;
    void focusGained(FocusChangeType cause) override;
    void focusLost(FocusChangeType cause) override;
    /** A button whose value is the screen's text, announced as it changes. */
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

private:
    void paintGlass(juce::Graphics& g, juce::Rectangle<float> glass) const;
    void paintContent(juce::Graphics& g, juce::Point<float> origin) const;

    panel::Display content;
    juce::String spoken; ///< what a screen reader says for `content`
    bool green = false;
    bool showFocusRing = false;
};

/** A hardware key: a flat, well-rounded keycap set in a dark recessed ring. Its bounds are the keycap plus a
    `margin` for the ring and its shadow. */
class PanelKey final : public juce::Button
{
public:
    enum class Style
    {
        teal, ///< the effect keys
        dark, ///< everything else
    };
    enum class Symbol
    {
        none,
        down,
        up
    };

    PanelKey(const juce::String& name, Style style, const juce::String& label = {}, Symbol symbol = Symbol::none);

    static constexpr int margin = 8;

    /** The pulsing outline that marks the block PARAM mode is editing; `pulse` runs 0..1. */
    void setSelected(bool selected, float pulse);

    void paintButton(juce::Graphics& g, bool isMouseOver, bool isButtonDown) override;
    void focusGained(FocusChangeType cause) override;
    void focusLost(FocusChangeType cause) override;

private:
    Style style;
    juce::String label;
    Symbol symbol;
    bool selected = false;
    float pulse = 0.0f;
    bool showFocusRing = false;
};

} // namespace bokehwash::ui
