#include "ui/LedBar.h"

namespace bokehwash::ui
{

namespace
{
constexpr float padding = 2.0f;
constexpr float gap = 2.0f;
constexpr float ledRadius = 1.5f;

struct LedLook
{
    juce::Colour unlitTop, unlitBottom;   // dark tinted lens
    juce::Colour litTop, litMid, litBottom; // bright centre
};

LedLook lookFor(LedColour colour)
{
    switch (colour)
    {
        case LedColour::green:
            return { juce::Colour{ 0xff183a22 }, juce::Colour{ 0xff0c2213 }, juce::Colour{ 0xffd9ffe4 },
                     juce::Colour{ 0xff3dff7a }, juce::Colour{ 0xff12a443 } };
        case LedColour::amber:
            return { juce::Colour{ 0xff3a2c10 }, juce::Colour{ 0xff241a07 }, juce::Colour{ 0xfffff0cd },
                     juce::Colour{ 0xffffb02e }, juce::Colour{ 0xffb36c0c } };
        case LedColour::red:
            break;
    }
    return { juce::Colour{ 0xff3a1210 }, juce::Colour{ 0xff240807 }, juce::Colour{ 0xffffd5cd },
             juce::Colour{ 0xffff3b2f }, juce::Colour{ 0xffb3130c } };
}
} // namespace

juce::Rectangle<float> ledBounds(juce::Rectangle<float> slot, int count, int index)
{
    const auto inner = slot.reduced(padding);
    const auto ledHeight = (inner.getHeight() - gap * static_cast<float>(count - 1)) / static_cast<float>(count);
    return inner.withHeight(ledHeight).translated(0.0f, static_cast<float>(index) * (ledHeight + gap));
}

void drawLedBar(juce::Graphics& g, juce::Rectangle<float> slot, std::span<const LedColour> colours, int litCount)
{
    const auto count = static_cast<int>(colours.size());

    // Recessed slot: black, a 1 px dark ring, a faint highlight under it.
    g.setColour(juce::Colours::white.withAlpha(0.08f));
    g.fillRoundedRectangle(slot.translated(0.0f, 1.0f), 2.0f);
    g.setColour(juce::Colours::black.withAlpha(0.5f));
    g.fillRoundedRectangle(slot.expanded(1.0f), 3.0f);
    g.setColour(juce::Colour{ 0xff0b0c0d });
    g.fillRoundedRectangle(slot, 2.0f);
    g.setColour(juce::Colours::black);
    g.fillRect(slot.reduced(2.0f, 0.0f).withHeight(1.0f));

    const auto isLit = [&](int i) { return i >= count - litCount; };

    // Soft glow (box-shadow 0 0 4px 1px) under every lit LED first, so no glow covers a neighbour's lens.
    for (auto i = 0; i < count; ++i)
        if (isLit(i))
        {
            const auto led = ledBounds(slot, count, i);
            const auto colour = lookFor(colours[static_cast<std::size_t>(i)]).litMid;
            g.setColour(colour.withAlpha(0.2f));
            g.fillRoundedRectangle(led.expanded(2.5f), ledRadius + 2.5f);
            g.setColour(colour.withAlpha(0.3f));
            g.fillRoundedRectangle(led.expanded(1.2f), ledRadius + 1.2f);
        }

    for (auto i = 0; i < count; ++i)
    {
        const auto led = ledBounds(slot, count, i);
        const auto look = lookFor(colours[static_cast<std::size_t>(i)]);
        const auto lit = isLit(i);

        if (lit)
        {
            juce::ColourGradient body{ look.litTop, led.getTopLeft(), look.litBottom, led.getBottomLeft(), false };
            body.addColour(0.45, look.litMid);
            g.setGradientFill(body);
        }
        else
        {
            g.setGradientFill(
                juce::ColourGradient{ look.unlitTop, led.getTopLeft(), look.unlitBottom, led.getBottomLeft(), false });
        }
        g.fillRoundedRectangle(led, ledRadius);

        g.setColour(juce::Colours::black.withAlpha(lit ? 0.35f : 0.6f));
        g.drawRoundedRectangle(led.reduced(0.25f), ledRadius, 0.5f);
    }
}

} // namespace bokehwash::ui
