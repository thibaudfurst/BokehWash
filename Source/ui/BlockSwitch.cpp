#include "ui/BlockSwitch.h"

#include "ui/Fonts.h"
#include "ui/Theme.h"

namespace bokehwash::ui
{

void drawLed(juce::Graphics& g, juce::Point<float> centre, bool lit, bool green)
{
    struct Look
    {
        juce::Colour glow, litHot, litMid, litEdge, darkHot, darkMid, darkEdge;
    };
    static const Look red{ juce::Colour{ 0xffff3b2f }, juce::Colour{ 0xffffd5cd }, juce::Colour{ 0xffff3b2f },
                           juce::Colour{ 0xffb3130c }, juce::Colour{ 0xff7b3b3b }, juce::Colour{ 0xff3a0d0d },
                           juce::Colour{ 0xff240606 } };
    static const Look greenLook{ juce::Colour{ 0xff3dff7a }, juce::Colour{ 0xffddffe6 }, juce::Colour{ 0xff3dff7a },
                                 juce::Colour{ 0xff0f9b3d }, juce::Colour{ 0xff3d7b4a }, juce::Colour{ 0xff0f3a1a },
                                 juce::Colour{ 0xff062410 } };
    const auto& look = green ? greenLook : red;

    constexpr auto diameter = 9.0f;
    const auto led = juce::Rectangle<float>{ diameter, diameter }.withCentre(centre);
    const auto hotSpot = led.getRelativePoint(0.35f, 0.3f);

    if (lit)
    {
        // Glow: two soft halos.
        for (const auto& [spread, alpha] : { std::pair{ 9.0f, 0.18f }, std::pair{ 4.0f, 0.45f } })
        {
            const auto halo = led.expanded(spread);
            g.setGradientFill(juce::ColourGradient{ look.glow.withAlpha(alpha), centre, look.glow.withAlpha(0.0f),
                                                    halo.getTopRight().withY(centre.y), true });
            g.fillEllipse(halo);
        }
    }

    juce::ColourGradient body{ lit ? look.litHot : look.darkHot, hotSpot, lit ? look.litEdge : look.darkEdge,
                               hotSpot.translated(diameter * 0.75f, 0.0f), true };
    body.addColour(lit ? 0.45 : 0.6, lit ? look.litMid : look.darkMid);
    g.setGradientFill(body);
    g.fillEllipse(led);

    g.setColour(juce::Colours::black.withAlpha(lit ? 0.35f : 0.6f));
    g.drawEllipse(led.reduced(0.5f), 1.0f);
    if (!lit)
    {
        g.setColour(juce::Colours::white.withAlpha(0.1f));
        g.drawEllipse(led.expanded(0.5f), 1.0f);
    }
}

BlockSwitch::BlockSwitch(juce::AudioProcessorValueTreeState& state, const juce::String& parameterId,
                         const juce::String& blockName)
    : juce::Button(blockName + " on")
{
    setClickingTogglesState(true);
    setTitle(blockName);
    setTooltip(blockName + ": on / off");
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
    setMouseClickGrabsKeyboardFocus(false); // focus ring for keyboard focus only
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(state, parameterId, *this);
}

BlockSwitch::~BlockSwitch() = default;

void BlockSwitch::setChainActive(bool active)
{
    if (active == chainActive)
        return;
    chainActive = active;
    repaint();
}

void BlockSwitch::paintButton(juce::Graphics& g, bool isMouseOver, bool /*isButtonDown*/)
{
    const auto on = getToggleState();
    const auto bounds = getLocalBounds().toFloat();

    if (isMouseOver)
    {
        g.setColour(juce::Colours::white.withAlpha(0.06f));
        g.fillRoundedRectangle(bounds, 3.0f);
    }
    if (hasKeyboardFocus(false))
    {
        g.setColour(theme::colours::focus);
        g.drawRoundedRectangle(bounds.reduced(1.0f), 3.0f, 2.0f);
    }

    drawLed(g, { 5.0f + 4.5f, bounds.getCentreY() }, on && chainActive);

    g.setColour(on ? theme::colours::plateInk : theme::colours::plateInkDim);
    g.setFont(labelFont(11.5f, Weight::semiBold, 1.2f));
    g.drawText(on ? "ON" : "OFF", bounds.withTrimmedLeft(20.0f).withTrimmedTop(1.0f), juce::Justification::centredLeft,
               false);
}

} // namespace bokehwash::ui
