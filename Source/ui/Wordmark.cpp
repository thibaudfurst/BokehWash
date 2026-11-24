#include "ui/Wordmark.h"

#include "ui/Fonts.h"

namespace bokehwash::ui
{

namespace
{
constexpr float horizontalScale = 1.12f;
constexpr float trackingPerPx = 2.5f / 23.0f; // the panel's 2.5 px at 23 px

const juce::String words[]{ "BOKEH", "WASH" };

juce::Font fontFor(float sizePx)
{
    return juce::Font{ logoFont(sizePx, sizePx * trackingPerPx).withHorizontalScale(horizontalScale) };
}

/** A word's visible width: the trailing tracking is not part of it. */
float wordWidth(const juce::Font& font, const juce::String& word, float sizePx)
{
    return juce::GlyphArrangement::getStringWidth(font, word) - sizePx * trackingPerPx * horizontalScale;
}
} // namespace

float Wordmark::width() const
{
    const auto font = fontFor(sizePx);
    return wordWidth(font, words[0], sizePx) + gap + wordWidth(font, words[1], sizePx);
}

void Wordmark::draw(juce::Graphics& g, float x, float top, juce::Colour colour) const
{
    const auto font = fontFor(sizePx);
    const juce::Rectangle<float> row{ 0.0f, top, 0.0f, sizePx * 24.0f / 23.0f };

    g.setFont(font);
    for (const auto& word : words)
    {
        const auto w = wordWidth(font, word, sizePx);
        const auto area = row.withX(x).withWidth(w + 8.0f);
        g.setColour(juce::Colours::black.withAlpha(0.6f));
        g.drawText(word, area.translated(0.0f, 1.0f), juce::Justification::centredLeft, false);
        g.setColour(juce::Colours::white.withAlpha(0.08f));
        g.drawText(word, area.translated(0.0f, -1.0f), juce::Justification::centredLeft, false);
        g.setColour(colour);
        g.drawText(word, area, juce::Justification::centredLeft, false);
        x += w + gap;
    }
}

} // namespace bokehwash::ui
