#include "ui/RackKnob.h"

#include "ui/Surfaces.h"
#include "ui/Theme.h"

#include <cmath>

namespace bokehwash::ui
{

namespace
{
constexpr auto dragPixelsPerTravel = 190.0;
constexpr auto fineDragPixelsPerTravel = 700.0;
constexpr auto choiceDragFactor = 0.45; // choice knobs step faster
constexpr auto tickCount = 21;

/** Knob angle in radians, clockwise from 12 o'clock: 0 at 7:30, full travel at 4:30. */
float angleFor(double proportion)
{
    return juce::degreesToRadians(static_cast<float>(-135.0 + 270.0 * proportion));
}

juce::Point<float> onCircle(juce::Point<float> centre, float radius, float angle)
{
    return { centre.x + radius * std::sin(angle), centre.y - radius * std::cos(angle) };
}
} // namespace

// ---------------------------------------------------------------------------------------------------------
// Not AccessibilityRangedNumericValueInterface: it makes the string methods final, and the readout text is wanted.
class RackKnob::ValueInterface final : public juce::AccessibilityValueInterface
{
public:
    explicit ValueInterface(RackKnob& k) : knob(k) {}

    bool isReadOnly() const override { return false; }
    double getCurrentValue() const override { return knob.value; }
    void setValue(double newValue) override { knob.setValue(newValue); }
    juce::String getCurrentValueAsString() const override { return knob.accessibleText(); }
    void setValueAsString(const juce::String& newValue) override
    {
        if (const auto parsed = parseValue(knob.info.format, newValue.toStdString()))
            knob.setValue(*parsed);
    }
    AccessibleValueRange getRange() const override
    {
        const auto& range = knob.parameter.getNormalisableRange();
        return { { range.start, range.end }, range.interval > 0.0f ? range.interval : 0.0 };
    }

private:
    RackKnob& knob;
};

// ---------------------------------------------------------------------------------------------------------
RackKnob::RackKnob(juce::RangedAudioParameter& p, const ParameterInfo& parameterInfo)
    : parameter(p), info(parameterInfo), attachment(p, [this](float v) { valueChanged(v); })
{
    setWantsKeyboardFocus(true);
    setMouseCursor(juce::MouseCursor::UpDownResizeCursor);
    setTitle(info.fullName);
    setTooltip(knobTooltip(parameter, info));
    attachment.sendInitialUpdate();
}

RackKnob::~RackKnob()
{
    endDrag();
}

void RackKnob::setLook(Look newLook)
{
    look = newLook;
    repaint();
}

juce::String RackKnob::accessibleText() const
{
    const juce::String text{ formatValue(info.format, value, true) };
    // The dial reads 0 to 10 like the printed marks; the level follows in brackets.
    return look == Look::panelDial ? juce::String{ normalised() * 10.0, 1 } + " (" + text + ")" : text;
}

double RackKnob::normalised() const
{
    return static_cast<double>(parameter.convertTo0to1(static_cast<float>(value)));
}

double RackKnob::fromNormalised(double proportion) const
{
    const auto& range = parameter.getNormalisableRange();
    const auto raw = range.convertFrom0to1(static_cast<float>(juce::jlimit(0.0, 1.0, proportion)));
    return static_cast<double>(range.snapToLegalValue(raw));
}

double RackKnob::defaultValue() const
{
    return fromNormalised(static_cast<double>(parameter.getDefaultValue()));
}

void RackKnob::setValue(double newValue)
{
    const auto& range = parameter.getNormalisableRange();
    attachment.setValueAsCompleteGesture(range.snapToLegalValue(static_cast<float>(newValue)));
}

void RackKnob::valueChanged(float newValue)
{
    value = static_cast<double>(newValue);
    repaint();
    if (onValueChange)
        onValueChange();
}

void RackKnob::nudge(int direction, bool fine, int times)
{
    if (info.format.isChoice())
    {
        setValue(juce::jlimit(0.0, static_cast<double>(numChoices() - 1), value + direction * times));
        return;
    }

    // 1 % of travel (0.2 % fine); never stuck on a coarse step, at least one interval on a steep skew.
    const auto before = value;
    const auto proportion = normalised() + direction * (fine ? 0.002 : 0.01) * times;
    auto next = fromNormalised(proportion);
    if (juce::exactlyEqual(next, before))
        next = fromNormalised(proportion + direction * 0.004);
    if (juce::exactlyEqual(next, before))
    {
        const auto& range = parameter.getNormalisableRange();
        next = juce::jlimit(static_cast<double>(range.start), static_cast<double>(range.end),
                            before + direction * static_cast<double>(range.interval));
    }
    setValue(next);
}

// ---------------------------------------------------------------------------------------------------------
void RackKnob::paint(juce::Graphics& g)
{
    if (look == Look::panelDial)
    {
        paintPanelDial(g);
        return;
    }

    using namespace surfaces;
    const auto bounds = getLocalBounds().toFloat();
    const auto size = juce::jmin(bounds.getWidth(), bounds.getHeight());
    const auto centre = bounds.getCentre();
    const auto unit = size / 100.0f; // the knob is drawn in a 100-unit box
    const auto proportion = normalised();

    // Printed tick ring: one dot per choice, or 21 evenly spaced over the travel.
    const auto isChoice = info.format.isChoice();
    const auto dots = isChoice ? numChoices() : tickCount;
    const auto last = dots - 1;
    const auto lit = proportion * last;
    const auto dotRadius = (isChoice ? 2.7f : 2.1f) * unit;
    for (auto i = 0; i < dots; ++i)
    {
        auto on = false;
        if (isChoice)
            on = i == juce::roundToInt(value);
        else if (info.bipolar)
        {
            const auto mid = last / 2.0;
            on = lit >= mid ? (i >= mid - 0.01 && i <= lit + 0.01) : (i <= mid + 0.01 && i >= lit - 0.01);
        }
        else
            on = proportion > 0.0 && i <= lit + 0.01;

        g.setColour(on ? theme::colours::plateInk : theme::colours::plateInkDim);
        const auto p = onCircle(centre, 47.0f * unit, angleFor(static_cast<double>(i) / last));
        g.fillEllipse(juce::Rectangle<float>{ dotRadius * 2.0f, dotRadius * 2.0f }.withCentre(p));
    }

    // Body: a black ribbed cylinder (alternating 4° grip ridges) casting a short shadow.
    const auto body = juce::Rectangle<float>{ size * 0.66f, size * 0.66f }.withCentre(centre);
    juce::Path bodyPath;
    bodyPath.addEllipse(body);
    drawOuterShadow(g, bodyPath, juce::Colours::black.withAlpha(0.65f), 5, { 0, 3 });
    g.setColour(juce::Colour{ 0xff0e0f11 });
    g.fillPath(bodyPath);

    juce::Path ridges;
    for (auto a = 0; a < 360; a += 8)
        ridges.addPieSegment(body, juce::degreesToRadians(static_cast<float>(a + 4)),
                             juce::degreesToRadians(static_cast<float>(a + 8)), 0.0f);
    g.setColour(juce::Colour{ 0xff26282c });
    g.fillPath(ridges);
    g.setColour(juce::Colour{ 0xff08090a });
    g.drawEllipse(body.expanded(0.5f), 1.0f);

    // Flat top with a soft dome highlight.
    const auto top = juce::Rectangle<float>{ size * 0.54f, size * 0.54f }.withCentre(centre);
    juce::Path topPath;
    topPath.addEllipse(top);
    g.setGradientFill(juce::ColourGradient{ juce::Colour{ 0xff2c2d31 }, top.getRelativePoint(0.5f, 0.4f),
                                            juce::Colour{ 0xff1d1e21 }, top.getRelativePoint(0.5f, 1.05f), true });
    g.fillPath(topPath);
    drawInnerShadow(g, topPath, juce::Colours::white.withAlpha(0.12f), 1, { 0, 1 });
    g.setColour(juce::Colour{ 0xff0b0c0d });
    g.drawEllipse(top.expanded(0.5f), 1.0f);

    // White index line from the top's edge towards the centre.
    juce::Path pointer;
    pointer.addRoundedRectangle(centre.x - 1.1f, bounds.getY() + (bounds.getHeight() - size) * 0.5f + size * 0.24f,
                                2.2f, size * 0.26f, 1.0f);
    g.setColour(juce::Colour{ 0xffeceef0 });
    g.fillPath(pointer, juce::AffineTransform::rotation(angleFor(proportion), centre.x, centre.y));

    if (showFocusRing && hasKeyboardFocus(false))
    {
        g.setColour(theme::colours::focus);
        g.drawEllipse(juce::Rectangle<float>{ size, size }.withCentre(centre).reduced(1.0f), 2.0f);
    }
}

void RackKnob::paintPanelDial(juce::Graphics& g) const
{
    // INPUT LEVEL, in a 168 px box: fine ticks printed on the panel over the 270 degree
    // travel, a matte black disc, and a raised bar across its whole diameter with a short white line at one end.
    using namespace surfaces;
    const auto bounds = getLocalBounds().toFloat();
    const auto size = juce::jmin(bounds.getWidth(), bounds.getHeight());
    const auto centre = bounds.getCentre();
    const auto unit = size / 168.0f;
    const auto angle = angleFor(normalised());

    g.setColour(juce::Colour{ 0xffe4e6e8 });
    constexpr auto tickSteps = 54;
    for (auto i = 0; i <= tickSteps; ++i)
    {
        const auto a = angleFor(static_cast<double>(i) / tickSteps);
        const auto inner = onCircle(centre, 71.4f * unit, a), outer = onCircle(centre, 82.3f * unit, a);
        g.drawLine({ inner, outer }, 1.43f * unit);
    }

    const auto disc = juce::Rectangle<float>{ 134.0f * unit, 134.0f * unit }.withCentre(centre);
    juce::Path discPath;
    discPath.addEllipse(disc);
    drawOuterShadow(g, discPath, juce::Colours::black.withAlpha(0.55f), 8, { 0, 4 });
    g.setGradientFill(juce::ColourGradient{ juce::Colour{ 0xff2b2c2f }, disc.getRelativePoint(0.5f, 0.3f),
                                            juce::Colour{ 0xff141516 }, disc.getRelativePoint(0.5f, 1.1f), true });
    g.fillPath(discPath);
    drawInnerShadow(g, discPath, juce::Colours::white.withAlpha(0.13f), 1, { 0, 1 });
    drawInnerShadow(g, discPath, juce::Colours::black.withAlpha(0.45f), 5, { 0, -3 });
    g.setColour(juce::Colour{ 0xff0d0d0e });
    g.drawEllipse(disc.expanded(0.5f), 1.0f);

    // The bar, drawn upright and rotated into place.
    const auto rotation = juce::AffineTransform::rotation(angle, centre.x, centre.y);
    const juce::Rectangle<float> bar{ centre.x - 16.75f * unit, disc.getY() + 0.02f * disc.getHeight(), 33.5f * unit,
                                      disc.getHeight() * 0.96f };
    juce::Path barPath;
    barPath.addRoundedRectangle(bar, 6.0f * unit);
    // The shadow follows the bar round, but its offset stays downwards: the light is always above the panel.
    auto barShadow = barPath;
    barShadow.applyTransform(rotation);
    drawOuterShadow(g, barShadow, juce::Colours::black.withAlpha(0.55f), 5, { 0, 3 });
    {
        juce::Graphics::ScopedSaveState saved{ g };
        g.addTransform(rotation);
        g.setGradientFill(horizontal(bar, { { 0.0, juce::Colour{ 0xff161719 } },
                                            { 0.22, juce::Colour{ 0xff2a2b2e } },
                                            { 0.5, juce::Colour{ 0xff323337 } },
                                            { 0.78, juce::Colour{ 0xff2a2b2e } },
                                            { 1.0, juce::Colour{ 0xff161719 } } }));
        g.fillPath(barPath);
        g.setColour(juce::Colours::white.withAlpha(0.14f));
        g.fillRect(bar.reduced(6.0f * unit, 0.0f).withHeight(1.0f).translated(0.0f, 0.5f));
        g.setColour(juce::Colours::black.withAlpha(0.55f));
        g.drawRoundedRectangle(bar, 6.0f * unit, 1.0f);

        g.setColour(juce::Colour{ 0xffe9ebed });
        g.fillRoundedRectangle({ centre.x - 1.5f * unit, bar.getY() + 5.0f * unit, 3.0f * unit,
                                 bar.getHeight() * 0.14f },
                               1.0f * unit);
    }

    if (showFocusRing && hasKeyboardFocus(false))
    {
        g.setColour(theme::colours::focus);
        g.drawEllipse(juce::Rectangle<float>{ size, size }.withCentre(centre).reduced(1.0f), 2.0f);
    }
}

// ---------------------------------------------------------------------------------------------------------
void RackKnob::mouseDown(const juce::MouseEvent& e)
{
    if (!e.mods.isLeftButtonDown() || e.mods.isPopupMenu())
        return;

    grabKeyboardFocus();
    dragging = true;
    dragProportion = normalised();
    lastDragY = e.position.y;
    // The gesture begins on the first move that changes the value: a plain click sends the host nothing.
}

void RackKnob::mouseDrag(const juce::MouseEvent& e)
{
    if (!dragging)
        return;

    auto pixels = e.mods.isShiftDown() ? fineDragPixelsPerTravel : dragPixelsPerTravel;
    if (info.format.isChoice())
        pixels *= choiceDragFactor;

    dragProportion = juce::jlimit(0.0, 1.0, dragProportion + static_cast<double>(lastDragY - e.position.y) / pixels);
    lastDragY = e.position.y;

    const auto next = fromNormalised(dragProportion);
    if (juce::exactlyEqual(next, value))
        return;

    if (!gestureOpen)
    {
        attachment.beginGesture();
        gestureOpen = true;
    }
    attachment.setValueAsPartOfGesture(static_cast<float>(next));
}

void RackKnob::mouseUp(const juce::MouseEvent&)
{
    endDrag();
}

void RackKnob::endDrag()
{
    if (gestureOpen)
        attachment.endGesture();
    gestureOpen = false;
    dragging = false;
}

void RackKnob::mouseDoubleClick(const juce::MouseEvent&)
{
    setValue(defaultValue());
}

void RackKnob::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    // A drag holds the host gesture open: a complete gesture from the wheel would nest inside it.
    if (dragging)
        return;

    // One step per wheel notch; a trackpad's small deltas add up to the same. macOS turns Shift+wheel (fine)
    // into a horizontal scroll, so take whichever axis moved most, as juce::Slider does.
    const auto delta = std::abs(wheel.deltaX) > std::abs(wheel.deltaY) ? -wheel.deltaX : wheel.deltaY;
    wheelAccumulator += wheel.isReversed ? -delta : delta;
    if (std::abs(wheelAccumulator) < 0.05f)
        return;

    nudge(wheelAccumulator > 0.0f ? 1 : -1, e.mods.isShiftDown());
    wheelAccumulator = 0.0f;
}

bool RackKnob::keyPressed(const juce::KeyPress& key)
{
    if (dragging)
        return false; // same reason as the wheel: no gesture inside the drag's gesture

    const auto code = key.getKeyCode();
    const auto fine = key.getModifiers().isShiftDown();

    if (code == juce::KeyPress::upKey || code == juce::KeyPress::rightKey)
        nudge(1, fine);
    else if (code == juce::KeyPress::downKey || code == juce::KeyPress::leftKey)
        nudge(-1, fine);
    else if (code == juce::KeyPress::pageUpKey)
        nudge(1, fine, 10);
    else if (code == juce::KeyPress::pageDownKey)
        nudge(-1, fine, 10);
    else if (code == juce::KeyPress::homeKey)
        setValue(fromNormalised(0.0));
    else if (code == juce::KeyPress::endKey)
        setValue(fromNormalised(1.0));
    else if (code == juce::KeyPress::backspaceKey || code == juce::KeyPress::deleteKey)
        setValue(defaultValue());
    else
        return false;

    return true;
}

void RackKnob::focusGained(FocusChangeType cause)
{
    showFocusRing = cause != focusChangedByMouseClick;
    repaint();
}

void RackKnob::focusLost(FocusChangeType)
{
    // A drag cut short (POWER off mid-drag disables the knob and drops its focus) must not leave the host
    // gesture open, whether or not the mouseUp still arrives.
    endDrag();
    showFocusRing = false;
    repaint();
}

void RackKnob::enablementChanged()
{
    if (!isEnabled())
        endDrag();
    repaint();
}

std::unique_ptr<juce::AccessibilityHandler> RackKnob::createAccessibilityHandler()
{
    return std::make_unique<juce::AccessibilityHandler>(
        *this, juce::AccessibilityRole::slider, juce::AccessibilityActions{},
        juce::AccessibilityHandler::Interfaces{ std::make_unique<ValueInterface>(*this) });
}

} // namespace bokehwash::ui
