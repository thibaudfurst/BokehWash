#include "ui/DrawerHandle.h"

#include "ui/Fonts.h"
#include "ui/Surfaces.h"
#include "ui/Theme.h"

#include <cmath>

namespace bokehwash::ui
{

namespace
{
constexpr float labelTracking = 2.4f;
constexpr float sizeTracking = 1.6f;
constexpr float pillTracking = 0.8f;

/** Width of text as drawn, without the tracking JUCE adds after the last glyph. */
float textWidth(const juce::Font& font, const juce::String& text, float trackingPx)
{
    return juce::GlyphArrangement::getStringWidth(font, text) - trackingPx;
}

/** A small filled chevron, pointing down (or up when `up`). Drawn, since Barlow has no triangle glyphs. */
void drawChevron(juce::Graphics& g, juce::Point<float> centre, bool up)
{
    constexpr auto halfWidth = 3.5f;
    constexpr auto height = 4.0f;
    const auto tip = up ? -height * 0.5f : height * 0.5f;
    juce::Path chevron;
    chevron.addTriangle(centre.x - halfWidth, centre.y - tip, centre.x + halfWidth, centre.y - tip, centre.x,
                        centre.y + tip);
    g.fillPath(chevron);
}

/** Ribbed finger grip: 2 px dark rib, 1 px lit edge, 3 px gap. */
void drawGrip(juce::Graphics& g, juce::Rectangle<float> area, bool hover)
{
    if (area.getWidth() <= 0.0f)
        return;

    const auto alpha = hover ? 1.0f : 0.9f;
    const auto dark = juce::Colour{ 0xff141517 }.withMultipliedAlpha(alpha);
    const auto lit = juce::Colour{ 0xff3d3f44 }.withMultipliedBrightness(hover ? 1.25f : 1.0f).withMultipliedAlpha(alpha);

    juce::Graphics::ScopedSaveState state{ g };
    g.reduceClipRegion(area.toNearestIntEdges());
    for (auto x = area.getX(); x < area.getRight(); x += 6.0f)
    {
        g.setColour(dark);
        g.fillRect(juce::Rectangle<float>{ x, area.getY(), 2.0f, area.getHeight() });
        g.setColour(lit);
        g.fillRect(juce::Rectangle<float>{ x + 2.0f, area.getY(), 1.0f, area.getHeight() });
    }
}
} // namespace

// ---------------------------------------------------------------------------------------------------------
DrawerHandle::DrawerHandle() : juce::Button("Drawer")
{
    setClickingTogglesState(true);
    setTitle("All controls");
    setTooltip("Show or hide every parameter");
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
    setMouseClickGrabsKeyboardFocus(false); // focus ring for keyboard focus only
}

void DrawerHandle::paintButton(juce::Graphics& g, bool isMouseOver, bool isButtonDown)
{
    using namespace surfaces;
    const auto open = getToggleState();
    const auto bounds = getLocalBounds().toFloat();

    juce::Path bar;
    if (open)
        bar.addRectangle(bounds);
    else
        bar.addRoundedRectangle(bounds.getX(), bounds.getY(), bounds.getWidth(), bounds.getHeight(), 10.0f, 10.0f,
                                false, false, true, true);

    g.setGradientFill(vertical(bounds, { { 0.0, juce::Colour{ 0xff1d1e21 } },
                                         { 0.3, juce::Colour{ 0xff2a2c30 } },
                                         { 1.0, juce::Colour{ 0xff212225 } } }));
    g.fillPath(bar);

    // Inset lip: a dark line under the panel, a faint lit one below it (and a dark seam above the drawer).
    g.setColour(juce::Colours::black.withAlpha(0.65f));
    g.fillRect(bounds.withHeight(1.0f));
    g.setColour(juce::Colours::white.withAlpha(0.05f));
    g.fillRect(bounds.withY(1.0f).withHeight(1.0f));
    if (open)
    {
        g.setColour(juce::Colours::black.withAlpha(0.65f));
        g.fillRect(bounds.withTop(bounds.getBottom() - 1.0f));
    }

    // "▼ ALL CONTROLS ▼", between two grips.
    const juce::Font font{ labelFont(11.0f, Weight::bold, labelTracking) };
    const juce::String caption = open ? "HIDE CONTROLS" : "ALL CONTROLS";
    constexpr auto chevronGap = 8.0f;
    constexpr auto chevronWidth = 7.0f;
    const auto wordWidth = textWidth(font, caption, labelTracking);
    const auto labelWidth = wordWidth + 2.0f * (chevronGap + chevronWidth);
    const auto centreY = bounds.getCentreY() + (isButtonDown ? 1.0f : 0.0f);
    const auto labelLeft = bounds.getCentreX() - labelWidth * 0.5f;
    const auto labelRight = labelLeft + labelWidth;

    constexpr auto gripInset = 232.0f;
    constexpr auto gripGap = 14.0f;
    constexpr auto gripMaxWidth = 330.0f;
    const auto leftGripWidth = juce::jmin(gripMaxWidth, labelLeft - gripGap - gripInset);
    const auto rightGripWidth = juce::jmin(gripMaxWidth, bounds.getRight() - gripInset - labelRight - gripGap);
    drawGrip(g, { labelLeft - gripGap - leftGripWidth, centreY - 4.0f, leftGripWidth, 8.0f }, isMouseOver);
    drawGrip(g, { labelRight + gripGap, centreY - 4.0f, rightGripWidth, 8.0f }, isMouseOver);

    g.setColour(isMouseOver ? juce::Colours::white : theme::colours::handleText);
    drawChevron(g, { labelLeft + chevronWidth * 0.5f, centreY }, open);
    drawChevron(g, { labelRight - chevronWidth * 0.5f, centreY }, open);
    g.setFont(font);
    g.drawText(caption, juce::Rectangle<float>{ labelLeft + chevronWidth + chevronGap, 0.0f, wordWidth + 10.0f, 0.0f }
                         .withY(centreY - 7.0f)
                         .withHeight(14.0f),
               juce::Justification::centredLeft, false);

    if (hasKeyboardFocus(false))
    {
        g.setColour(theme::colours::focus);
        g.drawRect(bounds, 2.0f);
    }
}

// ---------------------------------------------------------------------------------------------------------
class SizeSelector::Pill final : public juce::Button
{
public:
    explicit Pill(float stepScale)
        : juce::Button(juce::String{ juce::roundToInt(stepScale * 100.0f) }), scale(stepScale)
    {
        setTitle("UI size " + getName() + " %");
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
        setMouseClickGrabsKeyboardFocus(false); // focus ring for keyboard focus only
    }

    [[nodiscard]] float getScale() const noexcept { return scale; }

    [[nodiscard]] static juce::Font font() { return juce::Font{ labelFont(10.0f, Weight::bold, pillTracking) }; }

    [[nodiscard]] int getIdealWidth() const
    {
        return juce::roundToInt(std::ceil(textWidth(font(), getName(), pillTracking))) + 12;
    }

    void paintButton(juce::Graphics& g, bool isMouseOver, bool /*isButtonDown*/) override
    {
        const auto on = getToggleState();
        const auto bounds = getLocalBounds().toFloat();
        g.setColour(on ? theme::colours::pillOn : theme::colours::pill);
        g.fillRoundedRectangle(bounds, bounds.getHeight() * 0.5f);

        g.setColour(on ? theme::colours::pillOnText : (isMouseOver ? juce::Colours::white : theme::colours::pillText));
        g.setFont(font());
        // Shift right by half the trailing tracking so the digits sit centred.
        g.drawText(getName(), bounds.translated(pillTracking * 0.5f, 0.0f), juce::Justification::centred, false);

        if (hasKeyboardFocus(false))
        {
            g.setColour(theme::colours::focus);
            g.drawRoundedRectangle(bounds.expanded(2.0f), bounds.getHeight() * 0.5f + 2.0f, 2.0f);
        }
    }

private:
    float scale;
};

SizeSelector::SizeSelector()
{
    for (std::size_t i = 0; i < pills.size(); ++i)
    {
        auto& pill = pills[i];
        pill = std::make_unique<Pill>(theme::scaleSteps[i]);
        pill->onClick = [this, raw = pill.get()] {
            if (onScaleChosen)
                onScaleChosen(raw->getScale());
        };
        addAndMakeVisible(*pill);
    }
}

SizeSelector::~SizeSelector() = default;

void SizeSelector::setCurrentScale(float scale)
{
    for (auto& pill : pills)
        pill->setToggleState(std::abs(pill->getScale() - scale) < theme::scaleTolerance, juce::dontSendNotification);
}

void SizeSelector::paint(juce::Graphics& g)
{
    const juce::Font font{ labelFont(10.0f, Weight::bold, sizeTracking) };
    const auto right = static_cast<float>(pills.front()->getX()) - 4.0f;
    const auto width = textWidth(font, "SIZE", sizeTracking);
    g.setColour(theme::colours::sizeLabel);
    g.setFont(font);
    g.drawText("SIZE", juce::Rectangle<float>{ right - width, 0.0f, width + 4.0f, static_cast<float>(getHeight()) },
               juce::Justification::centredLeft, false);
}

void SizeSelector::resized()
{
    // Right-aligned, 4 px apart, vertically centred in the bar.
    auto x = getWidth();
    for (auto it = pills.rbegin(); it != pills.rend(); ++it)
    {
        const auto width = (*it)->getIdealWidth();
        x -= width;
        (*it)->setBounds(x, (getHeight() - 16) / 2, width, 16);
        x -= 4;
    }
}

} // namespace bokehwash::ui
