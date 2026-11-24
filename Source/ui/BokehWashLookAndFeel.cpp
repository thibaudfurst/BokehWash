#include "ui/BokehWashLookAndFeel.h"

#include "ui/Theme.h"

namespace bokehwash::ui
{

BokehWashLookAndFeel::BokehWashLookAndFeel()
{
    namespace c = theme::colours;
    const juce::Colour plate{ 0xff37383b };
    const juce::Colour well{ 0xff1e1f22 };

    setColour(juce::ResizableWindow::backgroundColourId, c::background);
    setColour(juce::Label::textColourId, c::plateInk);
    setColour(juce::ToggleButton::textColourId, c::plateInk);
    setColour(juce::ToggleButton::tickColourId, c::plateInk);
    setColour(juce::ToggleButton::tickDisabledColourId, c::plateInkDim);
    setColour(juce::Slider::rotarySliderFillColourId, c::plateInk);
    setColour(juce::Slider::rotarySliderOutlineColourId, well);
    setColour(juce::Slider::thumbColourId, c::ink);
    setColour(juce::Slider::textBoxTextColourId, c::plateInk);
    setColour(juce::Slider::textBoxBackgroundColourId, well);
    setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour(juce::ComboBox::backgroundColourId, well);
    setColour(juce::ComboBox::textColourId, c::plateInk);
    setColour(juce::ComboBox::outlineColourId, juce::Colours::black.withAlpha(0.6f));
    setColour(juce::ComboBox::arrowColourId, c::plateInk);
    setColour(juce::PopupMenu::backgroundColourId, plate);
    setColour(juce::PopupMenu::textColourId, c::plateInk);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, c::plateInk);
    setColour(juce::PopupMenu::highlightedTextColourId, c::pillOnText);
    setColour(juce::TooltipWindow::backgroundColourId, well);
    setColour(juce::TooltipWindow::textColourId, c::plateInk);
    setColour(juce::TooltipWindow::outlineColourId, c::plateInkDim);
}

juce::Font BokehWashLookAndFeel::withBarlow(const juce::Font& font) const
{
    // Fonts that already carry a typeface (labelFont(), logoFont()) report its real name and are left alone.
    if (font.getTypefaceName() != juce::Font::getDefaultSansSerifFontName())
        return font;

    return juce::Font{ juce::FontOptions{ typefaces->label(font.isBold() ? Weight::bold : Weight::semiBold) }
                           .withMetricsKind(font.getMetricsKind())
                           .withHeight(font.getHeight())
                           .withHorizontalScale(font.getHorizontalScale())
                           .withKerningFactor(font.getExtraKerningFactor()) };
}

juce::Font BokehWashLookAndFeel::getLabelFont(juce::Label& label)
{
    return withBarlow(LookAndFeel_V4::getLabelFont(label));
}

juce::Font BokehWashLookAndFeel::getComboBoxFont(juce::ComboBox& box)
{
    return withBarlow(LookAndFeel_V4::getComboBoxFont(box));
}

juce::Font BokehWashLookAndFeel::getPopupMenuFont()
{
    return withBarlow(LookAndFeel_V4::getPopupMenuFont());
}

juce::Font BokehWashLookAndFeel::getSliderPopupFont(juce::Slider& slider)
{
    return withBarlow(LookAndFeel_V4::getSliderPopupFont(slider));
}

juce::Font BokehWashLookAndFeel::getTextButtonFont(juce::TextButton& button, int buttonHeight)
{
    return withBarlow(LookAndFeel_V4::getTextButtonFont(button, buttonHeight));
}

// Same as LookAndFeel_V4::drawToggleButton, which sets a bare font size; only the font differs.
void BokehWashLookAndFeel::drawToggleButton(juce::Graphics& g, juce::ToggleButton& button,
                                            bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown)
{
    const auto fontSize = juce::jmin(15.0f, static_cast<float>(button.getHeight()) * 0.75f);
    const auto tickWidth = fontSize * 1.1f;

    drawTickBox(g, button, 4.0f, (static_cast<float>(button.getHeight()) - tickWidth) * 0.5f, tickWidth, tickWidth,
                button.getToggleState(), button.isEnabled(), shouldDrawButtonAsHighlighted, shouldDrawButtonAsDown);

    g.setColour(button.findColour(juce::ToggleButton::textColourId));
    g.setFont(withBarlow(withDefaultMetrics(juce::FontOptions{ fontSize })));

    if (!button.isEnabled())
        g.setOpacity(0.5f);

    g.drawFittedText(button.getButtonText(),
                     button.getLocalBounds().withTrimmedLeft(juce::roundToInt(tickWidth) + 10).withTrimmedRight(2),
                     juce::Justification::centredLeft, 10);
}

void BokehWashLookAndFeel::changeToggleButtonWidthToFitText(juce::ToggleButton& button)
{
    const auto fontSize = juce::jmin(15.0f, static_cast<float>(button.getHeight()) * 0.75f);
    const auto tickWidth = fontSize * 1.1f;
    const auto font = withBarlow(withDefaultMetrics(juce::FontOptions{ fontSize }));

    button.setSize(juce::GlyphArrangement::getStringWidthInt(font, button.getButtonText())
                       + juce::roundToInt(tickWidth) + 14,
                   button.getHeight());
}

// The stock tooltip lays its text out with a hard-coded default font; these mirror LookAndFeel_V2/V4 with Barlow.
juce::TextLayout BokehWashLookAndFeel::layoutTooltip(const juce::String& text, juce::Colour colour) const
{
    constexpr auto fontSize = 13.0f;
    constexpr auto maxWidth = 400.0f;

    juce::AttributedString string;
    string.setWordWrap(juce::AttributedString::WordWrap::byChar);
    string.setJustification(juce::Justification::centred);
    string.append(text, withBarlow(withDefaultMetrics(juce::FontOptions{ fontSize, juce::Font::bold })), colour);

    juce::TextLayout layout;
    layout.createLayoutWithBalancedLineLengths(string, maxWidth);
    return layout;
}

juce::Rectangle<int> BokehWashLookAndFeel::getTooltipBounds(const juce::String& tipText, juce::Point<int> screenPos,
                                                            juce::Rectangle<int> parentArea)
{
    const auto layout = layoutTooltip(tipText, juce::Colours::black);
    const auto w = static_cast<int>(layout.getWidth() + 14.0f);
    const auto h = static_cast<int>(layout.getHeight() + 6.0f);

    return juce::Rectangle<int>{ screenPos.x > parentArea.getCentreX() ? screenPos.x - (w + 12) : screenPos.x + 24,
                                 screenPos.y > parentArea.getCentreY() ? screenPos.y - (h + 6) : screenPos.y + 6, w,
                                 h }
        .constrainedWithin(parentArea);
}

void BokehWashLookAndFeel::drawTooltip(juce::Graphics& g, const juce::String& text, int width, int height)
{
    const juce::Rectangle<float> bounds{ static_cast<float>(width), static_cast<float>(height) };
    constexpr auto cornerSize = 5.0f;

    g.setColour(findColour(juce::TooltipWindow::backgroundColourId));
    g.fillRoundedRectangle(bounds, cornerSize);
    g.setColour(findColour(juce::TooltipWindow::outlineColourId));
    g.drawRoundedRectangle(bounds.reduced(0.5f), cornerSize, 1.0f);

    layoutTooltip(text, findColour(juce::TooltipWindow::textColourId)).draw(g, bounds);
}

} // namespace bokehwash::ui
