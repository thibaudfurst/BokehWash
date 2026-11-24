#include "ui/BlockDiagram.h"

#include "Parameters.h"
#include "ui/Fonts.h"
#include "ui/Theme.h"

namespace bokehwash::ui
{

namespace
{
// Artwork coordinates, in a 384 x 72 box.
constexpr float topRowY = 18.0f;
constexpr float bottomRowY = 54.0f;
constexpr float midY = 36.0f;
constexpr float boxHeight = 16.0f;
constexpr float idleRowAlpha = 0.28f;
const juce::Colour inkOnFill{ 0xff2b2c2f };

juce::Font diagramFont()
{
    // 9 px semibold, 0.6 px tracking in the artwork, scaled with it.
    return juce::Font{ labelFont(9.0f * BlockDiagram::scale, Weight::semiBold, 0.6f * BlockDiagram::scale) };
}

/** Artwork to component coordinates: scaled, then shifted by the inset that keeps edge strokes unclipped. */
const juce::AffineTransform artworkTransform =
    juce::AffineTransform::scale(BlockDiagram::scale).translated(BlockDiagram::inset, 0.0f);

juce::Rectangle<float> toLocal(juce::Rectangle<float> artwork)
{
    return artwork.transformedBy(artworkTransform);
}

juce::Rectangle<int> scaled(juce::Rectangle<float> artwork, float margin)
{
    return toLocal(artwork).expanded(margin).getSmallestIntegerContainer();
}

/** The artwork rectangle in a child's own coordinates, unsnapped, so it lines up with the leads. */
juce::Rectangle<float> inChild(const juce::Component& child, juce::Rectangle<float> artwork)
{
    return toLocal(artwork) - child.getPosition().toFloat();
}

struct BoxSpec
{
    const char* onParameterId;
    const char* label;
    const char* blockName;
    float x;
    float width;
    float y;
};

// comp, eq, upper row (MOD > REV), lower row (REV > MOD).
constexpr BoxSpec boxSpecs[]{
    { params::compOn, "COMP", "Compressor", 32.0f, 58.0f, topRowY },
    { params::eqOn, "EQ", "Equalizer", 106.0f, 46.0f, topRowY },
    { params::symOn, "MOD", "Symphonic", 190.0f, 52.0f, topRowY },
    { params::revOn, "REV", "Reverb and delay", 258.0f, 52.0f, topRowY },
    { params::revOn, "REV", "Reverb and delay", 190.0f, 52.0f, bottomRowY },
    { params::symOn, "MOD", "Symphonic", 258.0f, 52.0f, bottomRowY },
};

constexpr float boxMargin = 3.0f; // room around each box for the thicker hover / focus stroke
} // namespace

// ---------------------------------------------------------------------------------------------------------
/** One block's box: outlined when off, filled when on. Toggles its block's on parameter. */
class BlockDiagram::BlockBox final : public juce::Button
{
public:
    BlockBox(juce::AudioProcessorValueTreeState& state, const BoxSpec& s) : juce::Button(s.label), spec(s)
    {
        setClickingTogglesState(true);
        setMouseClickGrabsKeyboardFocus(false);
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
        setTitle(spec.blockName); // the toggle state says on or off
        setTooltip(juce::String{ spec.blockName } + "\nClick to switch the block on or off");
        attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
            state, spec.onParameterId, *this);
    }

    void setChainActive(bool active)
    {
        if (active == chainActive)
            return;
        chainActive = active;
        repaint();
    }

    [[nodiscard]] juce::Rectangle<float> artwork() const
    {
        return { spec.x, spec.y - boxHeight * 0.5f, spec.width, boxHeight };
    }

    void paintButton(juce::Graphics& g, bool isMouseOver, bool /*isButtonDown*/) override
    {
        const auto box = inChild(*this, artwork());
        const auto radius = 2.0f * scale;
        const auto on = getToggleState() && chainActive;

        if (on)
        {
            g.setColour(theme::colours::plateInk);
            g.fillRoundedRectangle(box, radius);
        }

        const auto focused = hasKeyboardFocus(false);
        g.setColour(focused ? theme::colours::focus : theme::colours::plateInk);
        g.drawRoundedRectangle(box, radius, (focused ? 2.0f : (isMouseOver ? 1.6f : 1.0f)) * scale);

        constexpr auto tracking = 0.6f * scale;
        g.setColour(on ? inkOnFill : theme::colours::plateInk);
        g.setFont(diagramFont());
        g.drawText(getName(), box.translated(tracking * 0.5f, 0.5f * scale), juce::Justification::centred, false);
    }

private:
    BoxSpec spec;
    bool chainActive = true;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
};

// ---------------------------------------------------------------------------------------------------------
/** SEL: a filled pill that swaps the MOD / REV order. */
class BlockDiagram::SelButton final : public juce::Button
{
public:
    SelButton() : juce::Button("SEL")
    {
        setMouseClickGrabsKeyboardFocus(false);
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
        setTitle("Swap MOD and REV order");
        setTooltip(juce::String::fromUTF8("Order\nSwap MOD \xe2\x86\x92 REV and REV \xe2\x86\x92 MOD"));
    }

    static juce::Rectangle<float> artwork() { return { 116.0f, midY - 7.0f, 34.0f, 14.0f }; }

    void paintButton(juce::Graphics& g, bool isMouseOver, bool /*isButtonDown*/) override
    {
        const auto pill = inChild(*this, artwork());
        g.setColour(isMouseOver ? juce::Colours::white : theme::colours::plateInk);
        g.fillRoundedRectangle(pill, pill.getHeight() * 0.5f);

        if (hasKeyboardFocus(false))
        {
            g.setColour(theme::colours::focus);
            g.drawRoundedRectangle(pill, pill.getHeight() * 0.5f, 2.0f * scale);
        }

        constexpr auto tracking = 0.6f * scale;
        g.setColour(inkOnFill);
        g.setFont(diagramFont());
        g.drawText(getName(), pill.translated(tracking * 0.5f, 0.5f * scale), juce::Justification::centred, false);
    }
};

// ---------------------------------------------------------------------------------------------------------
BlockDiagram::BlockDiagram(juce::AudioProcessorValueTreeState& state)
{
    setTitle("Signal path");
    setFocusContainerType(FocusContainerType::focusContainer);

    for (std::size_t i = 0; i < boxes.size(); ++i)
    {
        boxes[i] = std::make_unique<BlockBox>(state, boxSpecs[i]);
        addAndMakeVisible(*boxes[i]);
    }

    auto* orderParameter = state.getParameter(params::order);
    jassert(orderParameter != nullptr);
    orderAttachment = std::make_unique<juce::ParameterAttachment>(*orderParameter,
                                                                  [this](float v) { setRevFirst(v >= 0.5f); });

    sel = std::make_unique<SelButton>();
    sel->onClick = [this] { orderAttachment->setValueAsCompleteGesture(revFirst ? 0.0f : 1.0f); };
    addAndMakeVisible(*sel);

    orderAttachment->sendInitialUpdate();
    setSize(width, height);
}

BlockDiagram::~BlockDiagram() = default;

void BlockDiagram::setChainActive(bool active)
{
    for (auto& box : boxes)
        box->setChainActive(active);
}

void BlockDiagram::setRevFirst(bool shouldBeRevFirst)
{
    revFirst = shouldBeRevFirst;

    // The upper row is MOD > REV (order 0), the lower row REV > MOD (order 1). The idle row stays clickable,
    // but only the row in use takes keyboard focus and shows to screen readers, so each block appears once.
    for (std::size_t i = 2; i < boxes.size(); ++i)
    {
        auto& box = *boxes[i];
        const auto idle = (i < 4) == revFirst;
        box.setAlpha(idle ? idleRowAlpha : 1.0f);
        if (idle && box.hasKeyboardFocus(false))
            box.giveAwayKeyboardFocus();
        box.setWantsKeyboardFocus(!idle);
        box.setAccessible(!idle);
    }
    repaint();
}

void BlockDiagram::paint(juce::Graphics& g)
{
    const auto ink = theme::colours::plateInk;
    const auto stroke = 1.0f * scale;
    const auto& t = artworkTransform;

    const auto line = [&](float x1, float y1, float x2, float y2) {
        juce::Path p;
        p.startNewSubPath(x1, y1);
        p.lineTo(x2, y2);
        g.strokePath(p, juce::PathStrokeType{ stroke }, t);
    };
    const auto fillTriangle = [&](juce::Point<float> a, juce::Point<float> b, juce::Point<float> c) {
        juce::Path p;
        p.addTriangle(a, b, c);
        g.fillPath(p, t);
    };

    g.setColour(ink);

    // Input: a short lead into a circle crossed by a diagonal arrow (the printed variable-level sign).
    line(0.0f, topRowY, 7.0f, topRowY);
    {
        juce::Path circle;
        circle.addEllipse(7.0f, topRowY - 5.0f, 10.0f, 10.0f);
        g.strokePath(circle, juce::PathStrokeType{ stroke }, t);
    }
    line(4.2f, topRowY + 7.8f, 16.6f, topRowY - 4.6f);
    fillTriangle({ 19.8f, topRowY - 7.8f }, { 18.0f, topRowY - 3.2f }, { 15.2f, topRowY - 6.0f });
    line(17.0f, topRowY, 32.0f, topRowY);

    // COMP -> EQ -> the split.
    line(90.0f, topRowY, 106.0f, topRowY);
    line(152.0f, topRowY, 170.0f, topRowY);
    line(170.0f, topRowY, 170.0f, bottomRowY);

    // The two rows' leads; the idle row is dimmed with its boxes.
    const auto rowLeads = [&](float rowY, bool idle) {
        g.setColour(ink.withMultipliedAlpha(idle ? idleRowAlpha : 1.0f));
        line(170.0f, rowY, 190.0f, rowY);
        line(242.0f, rowY, 258.0f, rowY);
        line(310.0f, rowY, 330.0f, rowY);
    };
    rowLeads(topRowY, revFirst);
    rowLeads(bottomRowY, !revFirst);
    g.setColour(ink);

    // Join, then out towards the OUTPUT knob.
    line(330.0f, topRowY, 330.0f, bottomRowY);
    line(330.0f, midY, 378.0f, midY);
    fillTriangle({ 384.0f, midY }, { 378.0f, midY - 3.2f }, { 378.0f, midY + 3.2f });

    // SEL's up / down arrows.
    fillTriangle({ 158.0f, midY - 9.0f }, { 154.8f, midY - 3.4f }, { 161.2f, midY - 3.4f });
    fillTriangle({ 158.0f, midY + 9.0f }, { 154.8f, midY + 3.4f }, { 161.2f, midY + 3.4f });
}

void BlockDiagram::resized()
{
    for (auto& box : boxes)
        box->setBounds(scaled(box->artwork(), boxMargin));
    sel->setBounds(scaled(SelButton::artwork(), boxMargin));
}

} // namespace bokehwash::ui
