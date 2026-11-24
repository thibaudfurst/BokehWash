#include "ui/PanelWidgets.h"

#include "ui/Fonts.h"
#include "ui/LcdFont.h"
#include "ui/Surfaces.h"
#include "ui/Theme.h"

#include <cmath>

namespace bokehwash::ui
{

namespace
{
// LCD geometry, in display pixels from the top left of the dot area. The dots are
// taller than wide, like the unit's.
constexpr float dotPitchX = 2.45f, dotPitchY = 3.3f, dotWidth = 2.05f, dotHeight = 2.85f, dotRadius = 0.35f;
constexpr float matrixX = 44.0f;                  // the 7-segment number sits left of the matrix
constexpr float lineHeight = 8.0f * dotPitchY;    // 8 dot rows per character
constexpr float lineGap = 5.2f;
constexpr float displayHeight = 2.0f * lineHeight + lineGap;
constexpr float glassPaddingX = 9.0f, glassPaddingY = 7.0f; // window -> glass
constexpr float contentInset = 6.0f;                         // glass -> dots

struct LcdColours
{
    juce::Colour on, off, shadow;
};

LcdColours coloursFor(bool green, bool powered)
{
    if (green)
        return { juce::Colour{ 0xff7affa8 }, juce::Colour::fromFloatRGBA(86 / 255.0f, 1.0f, 140 / 255.0f, powered ? 0.06f : 0.02f),
                 juce::Colour::fromFloatRGBA(70 / 255.0f, 1.0f, 130 / 255.0f, 0.5f) };
    return { juce::Colour::fromFloatRGBA(20 / 255.0f, 32 / 255.0f, 4 / 255.0f, 0.9f),
             powered ? juce::Colour::fromFloatRGBA(40 / 255.0f, 70 / 255.0f, 0.0f, 0.075f) : juce::Colours::transparentBlack,
             juce::Colour::fromFloatRGBA(50 / 255.0f, 80 / 255.0f, 0.0f, 0.25f) };
}

/** A 7-segment bar from (x1, y1) to (x2, y2), `thickness` wide, with pointed ends. */
juce::Path segmentBar(float x1, float y1, float x2, float y2, float thickness)
{
    const auto dx = x2 - x1, dy = y2 - y1, length = std::hypot(dx, dy);
    const auto ux = dx / length, uy = dy / length, nx = -uy, ny = ux, h = thickness / 2.0f;
    juce::Path p;
    p.startNewSubPath(x1, y1);
    p.lineTo(x1 + ux * h + nx * h, y1 + uy * h + ny * h);
    p.lineTo(x2 - ux * h + nx * h, y2 - uy * h + ny * h);
    p.lineTo(x2, y2);
    p.lineTo(x2 - ux * h - nx * h, y2 - uy * h - ny * h);
    p.lineTo(x1 + ux * h - nx * h, y1 + uy * h - ny * h);
    p.closeSubPath();
    return p;
}

/** Segments a-g lit for a digit (empty for a blank). */
juce::String segmentsFor(char digit)
{
    switch (digit)
    {
        case '0': return "abcdef";
        case '1': return "bc";
        case '2': return "abged";
        case '3': return "abgcd";
        case '4': return "fgbc";
        case '5': return "afgcd";
        case '6': return "afgedc";
        case '7': return "abc";
        case '8': return "abcdefg";
        case '9': return "abcdfg";
        default: return {};
    }
}

void drawFocusOutline(juce::Graphics& g, juce::Rectangle<float> area, float radius, juce::Colour colour)
{
    g.setColour(colour);
    g.drawRoundedRectangle(area, radius, 2.0f);
}
} // namespace

// ---------------------------------------------------------------------------------------------------------------
// LCD

namespace
{
/** What a screen reader says for the LCD: the program number, the two lines (bar graph cells and the block
    characters of the lamp test left out), and BYPASS. */
juce::String spokenText(const panel::Display& display)
{
    if (display.number.empty())
        return "Off";

    juce::StringArray parts;
    parts.add("Program " + juce::String{ display.number } + (display.dot ? ", edited" : ""));
    for (const auto& line : display.lines)
    {
        juce::String text;
        for (const auto c : line)
        {
            if (c == 0x2192)
                text << " to ";
            else if (c < 0x2000)
                text << juce::String::charToString(static_cast<juce::juce_wchar>(c));
        }
        if (text.trim().isNotEmpty())
            parts.add(text.trim());
    }
    if (display.bypass)
        parts.add("Bypass");
    return parts.joinIntoString(". ");
}

/** The LCD for accessibility clients: a button (it switches the display style) whose read-only value is the text
    on the screen, so a change can be announced as a value change. */
class LcdAccessibilityHandler final : public juce::AccessibilityHandler
{
public:
    LcdAccessibilityHandler(juce::Button& button, const juce::String& spoken)
        : juce::AccessibilityHandler(button, juce::AccessibilityRole::button,
                                     juce::AccessibilityActions{}.addAction(juce::AccessibilityActionType::press,
                                                                            [&button] { button.triggerClick(); }),
                                     Interfaces{ std::make_unique<Value>(spoken) }),
          lcd(button)
    {
    }

    juce::String getHelp() const override { return lcd.getTooltip(); }

private:
    class Value final : public juce::AccessibilityTextValueInterface
    {
    public:
        explicit Value(const juce::String& spokenText) : text(spokenText) {}
        bool isReadOnly() const override { return true; }
        juce::String getCurrentValueAsString() const override { return text; }
        void setValueAsString(const juce::String&) override {}

    private:
        const juce::String& text;
    };

    juce::Button& lcd;
};
} // namespace

LcdDisplay::LcdDisplay() : juce::Button("Display")
{
    setTitle("Display style");
    setTooltip("Display\nClick to switch between the backlit LCD and green on black");
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
    setMouseClickGrabsKeyboardFocus(false);
    content.lines = { panel::Line(panel::columns, U' '), panel::Line(panel::columns, U' ') };
    spoken = spokenText(content);
}

void LcdDisplay::setContent(const panel::Display& display)
{
    if (display == content)
        return;
    content = display;
    if (auto newText = spokenText(content); newText != spoken)
    {
        spoken = newText;
        if (auto* handler = getAccessibilityHandler())
            handler->notifyAccessibilityEvent(juce::AccessibilityEvent::valueChanged);
    }
    repaint();
}

std::unique_ptr<juce::AccessibilityHandler> LcdDisplay::createAccessibilityHandler()
{
    return std::make_unique<LcdAccessibilityHandler>(*this, spoken);
}

void LcdDisplay::setGreen(bool shouldBeGreen)
{
    if (green == shouldBeGreen)
        return;
    green = shouldBeGreen;
    repaint();
}

void LcdDisplay::focusGained(FocusChangeType cause)
{
    showFocusRing = cause != focusChangedByMouseClick;
    repaint();
}

void LcdDisplay::focusLost(FocusChangeType)
{
    showFocusRing = false;
    repaint();
}

void LcdDisplay::paintButton(juce::Graphics& g, bool isMouseOver, bool /*isButtonDown*/)
{
    using namespace surfaces;
    const auto window = getLocalBounds().toFloat().reduced(static_cast<float>(margin));

    // Rings outside the window: hover glow, keyboard focus.
    if (showFocusRing && hasKeyboardFocus(false))
        drawFocusOutline(g, window.expanded(2.5f), 7.5f, theme::colours::focus);
    else if (isMouseOver)
        drawFocusOutline(g, window.expanded(2.5f), 7.5f, theme::colours::focus.withAlpha(0.28f));

    juce::Path windowPath;
    windowPath.addRoundedRectangle(window, 5.0f);
    g.setColour(juce::Colour{ 0xff070808 });
    g.fillPath(windowPath);
    drawInnerShadow(g, windowPath, juce::Colours::black, 7, { 0, 2 });
    g.setColour(juce::Colours::black);
    g.drawRoundedRectangle(window.expanded(0.5f), 5.5f, 1.0f);

    const auto glass = window.reduced(glassPaddingX, glassPaddingY);
    paintGlass(g, glass);
    paintContent(g, glass.getTopLeft().translated(contentInset, contentInset));

    // Sheen and rim over everything.
    juce::Path glassPath;
    glassPath.addRoundedRectangle(glass, 2.0f);
    g.setGradientFill(juce::ColourGradient{ juce::Colours::white.withAlpha(0.16f), glass.getTopLeft(),
                                            juce::Colours::transparentWhite, glass.getRelativePoint(0.12f, 0.6f),
                                            false });
    g.fillPath(glassPath);
    g.setColour(juce::Colours::black.withAlpha(0.35f));
    g.drawRoundedRectangle(glass.reduced(0.5f), 2.0f, 1.0f);
}

void LcdDisplay::paintGlass(juce::Graphics& g, juce::Rectangle<float> glass) const
{
    using namespace surfaces;
    const auto powered = !content.number.empty();
    juce::Path glassPath;
    glassPath.addRoundedRectangle(glass, 2.0f);

    if (green)
    {
        g.setGradientFill(juce::ColourGradient{ juce::Colour{ 0xff0a1a10 }, glass.getRelativePoint(0.5f, 0.4f),
                                                juce::Colour{ 0xff040a06 }, glass.getRelativePoint(1.1f, 1.1f), true });
        g.fillPath(glassPath);
        drawInnerShadow(g, glassPath, juce::Colours::black.withAlpha(0.6f), 12, { 0, 0 });
        return;
    }

    if (!powered)
    {
        g.setGradientFill(juce::ColourGradient{ juce::Colour{ 0xff68733c }, glass.getTopLeft(),
                                                juce::Colour{ 0xff5a6532 }, glass.getBottomLeft(), false });
        g.fillPath(glassPath);
        drawInnerShadow(g, glassPath, juce::Colours::black.withAlpha(0.4f), 12, { 0, 0 });
        return;
    }

    // Yellow-green backlight, brightest a little right of centre.
    juce::ColourGradient backlight{ juce::Colour{ 0xffd9f25a }, glass.getRelativePoint(0.56f, 0.42f),
                                    juce::Colour{ 0xff86ad18 },
                                    glass.getRelativePoint(0.56f + 0.85f * 0.5f, 0.42f + 1.3f * 0.5f), true };
    backlight.addColour(0.45, juce::Colour{ 0xffc2e335 });
    backlight.addColour(0.85, juce::Colour{ 0xff9cc420 });
    g.setGradientFill(backlight);
    g.fillPath(glassPath);
    drawInnerShadow(g, glassPath, juce::Colour{ 0x8c3c5f00 }, 12, { 0, 0 });
}

void LcdDisplay::paintContent(juce::Graphics& g, juce::Point<float> origin) const
{
    const auto powered = !content.number.empty();
    const auto colours = coloursFor(green, powered);

    // Shapes: unlit first, then each lit one with its STN offset shadow (LCD) or glow (green).
    const auto drawLit = [&](const juce::Path& shape) {
        if (green)
        {
            g.setColour(colours.shadow.withMultipliedAlpha(0.35f));
            g.strokePath(shape, juce::PathStrokeType{ 2.4f, juce::PathStrokeType::curved });
        }
        else
        {
            g.setColour(colours.shadow);
            g.fillPath(shape, juce::AffineTransform::translation(0.6f, 0.9f));
        }
        g.setColour(colours.on);
        g.fillPath(shape);
    };

    // Dot matrix: 2 lines of 15 characters of 5 x 8 dots.
    juce::Path unlit, lit;
    for (auto row = 0; row < 2; ++row)
        for (auto column = 0; column < panel::columns; ++column)
        {
            const auto& line = content.lines[static_cast<std::size_t>(row)];
            const auto character = static_cast<std::size_t>(column) < line.size() ? line[static_cast<std::size_t>(column)]
                                                                                   : U' ';
            const auto glyph = lcd::glyphFor(character).value_or(*lcd::glyphFor(U'?'));
            for (auto y = 0; y < 8; ++y)
                for (auto x = 0; x < 5; ++x)
                {
                    const auto on = ((glyph[static_cast<std::size_t>(x)] >> y) & 1) != 0;
                    (on ? lit : unlit)
                        .addRoundedRectangle(origin.x + matrixX + static_cast<float>(column * 6 + x) * dotPitchX,
                                             origin.y + static_cast<float>(row) * (lineHeight + lineGap)
                                                 + static_cast<float>(y) * dotPitchY,
                                             dotWidth, dotHeight, dotRadius);
                }
        }

    // 7-segment program number, slanted like the unit's (translate(3, 0) skewX(-4deg)).
    juce::Path segmentsOff, segmentsOn;
    const auto slant = juce::AffineTransform::shear(std::tan(juce::degreesToRadians(-4.0f)), 0.0f)
                           .translated(origin.x + 3.0f, origin.y);
    const auto number = juce::String{ content.number }.paddedLeft(' ', 2);
    for (auto digit = 0; digit < 2; ++digit)
    {
        const auto x0 = digit == 0 ? 2.0f : 20.0f, y0 = 3.0f;
        constexpr float w = 14.0f, hh = 18.0f, t = 2.8f, gap = 0.9f;
        const auto litSegments = segmentsFor(static_cast<char>(number[digit]));
        const struct
        {
            char name;
            float x1, y1, x2, y2;
        } segments[] = {
            { 'a', x0 + gap, y0, x0 + w - gap, y0 },
            { 'b', x0 + w, y0 + gap, x0 + w, y0 + hh - gap },
            { 'c', x0 + w, y0 + hh + gap, x0 + w, y0 + 2 * hh - gap },
            { 'd', x0 + gap, y0 + 2 * hh, x0 + w - gap, y0 + 2 * hh },
            { 'e', x0, y0 + hh + gap, x0, y0 + 2 * hh - gap },
            { 'f', x0, y0 + gap, x0, y0 + hh - gap },
            { 'g', x0 + gap, y0 + hh, x0 + w - gap, y0 + hh },
        };
        for (const auto& s : segments)
        {
            auto bar = segmentBar(s.x1, s.y1, s.x2, s.y2, t);
            bar.applyTransform(slant);
            (litSegments.containsChar(s.name) ? segmentsOn : segmentsOff).addPath(bar);
        }
    }
    juce::Path dot;
    dot.addEllipse(origin.x + 38.0f - 1.5f, origin.y + 39.0f - 1.5f, 3.0f, 3.0f);

    g.setColour(colours.off);
    g.fillPath(unlit);
    g.fillPath(segmentsOff);
    if (!content.dot)
        g.fillPath(dot);

    drawLit(lit);
    drawLit(segmentsOn);
    if (content.dot)
        drawLit(dot);

    // BYPASS annunciator under the number.
    const juce::Font font{ labelFont(6.2f, Weight::bold, 0.6f) };
    juce::GlyphArrangement annunciator;
    annunciator.addLineOfText(font, "BYPASS", 0.0f, 0.0f);
    const auto width = annunciator.getBoundingBox(0, -1, true).getWidth();
    juce::Path textPath;
    annunciator.createPath(textPath);
    textPath.applyTransform(
        juce::AffineTransform::translation(origin.x + 19.0f - width / 2.0f, origin.y + displayHeight - 1.0f));
    if (content.bypass)
        drawLit(textPath);
    else
    {
        g.setColour(colours.off);
        g.fillPath(textPath);
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Keys

PanelKey::PanelKey(const juce::String& name, Style keyStyle, const juce::String& keyLabel, Symbol keySymbol)
    : juce::Button(name), style(keyStyle), label(keyLabel), symbol(keySymbol)
{
    setTitle(name);
    setMouseClickGrabsKeyboardFocus(false);
    // Like the hardware, a key acts when it goes down.
    setTriggeredOnMouseDown(true);
}

void PanelKey::setSelected(bool shouldBeSelected, float newPulse)
{
    if (selected == shouldBeSelected && (!selected || std::abs(pulse - newPulse) < 0.02f))
        return;
    selected = shouldBeSelected;
    pulse = newPulse;
    repaint();
}

void PanelKey::focusGained(FocusChangeType cause)
{
    showFocusRing = cause != focusChangedByMouseClick;
    repaint();
}

void PanelKey::focusLost(FocusChangeType)
{
    showFocusRing = false;
    repaint();
}

void PanelKey::paintButton(juce::Graphics& g, bool isMouseOver, bool isButtonDown)
{
    using namespace surfaces;
    const auto cap = getLocalBounds().toFloat().reduced(static_cast<float>(margin));
    const auto radius = juce::jmin(10.0f, cap.getHeight() / 2.0f);
    const auto teal = style == Style::teal;

    // Outline: keyboard focus, or the pulsing PARAM selection (clear of the recessed ring).
    if (showFocusRing && hasKeyboardFocus(false))
        drawFocusOutline(g, cap.expanded(6.0f), radius + 6.0f, theme::colours::focus);
    else if (selected)
        drawFocusOutline(g, cap.expanded(6.0f), radius + 6.0f,
                         juce::Colours::white.withAlpha(0.85f - 0.6f * std::sin(pulse * juce::MathConstants<float>::pi)));

    // Recessed ring the key sits in: a soft shadow, a dark lower lip, a faint lit edge, then the dark ring.
    const auto ring = cap.expanded(2.0f);
    juce::Path ringPath;
    ringPath.addRoundedRectangle(ring, radius + 2.0f);
    if (!isButtonDown)
    {
        drawOuterShadow(g, ringPath, juce::Colours::black.withAlpha(0.35f), 4, { 0, 3 });
        g.setColour(juce::Colour{ 0xff121315 });
        g.fillRoundedRectangle(ring.translated(0.0f, 1.5f), radius + 2.0f);
    }
    g.setColour(juce::Colours::white.withAlpha(isButtonDown ? 0.06f : 0.08f));
    g.fillRoundedRectangle(cap.expanded(3.0f), radius + 3.0f);
    g.setColour(juce::Colour{ 0xff1c1e21 });
    g.fillPath(ringPath);

    // The keycap: pushed in 1 px and a little darker while down.
    const auto face = isButtonDown ? cap.translated(0.0f, 1.0f) : cap;
    juce::Path facePath;
    facePath.addRoundedRectangle(face, radius);
    const auto shade = [&](juce::Colour c) { return isButtonDown ? c.darker(teal ? 0.1f : 0.12f) : c; };
    if (teal)
        g.setGradientFill(vertical(face, { { 0.0, shade(juce::Colour{ 0xff8be9de }) },
                                           { 0.16, shade(juce::Colour{ 0xff55d7ca }) },
                                           { 0.52, shade(juce::Colour{ 0xff3dcbbd }) },
                                           { 0.84, shade(juce::Colour{ 0xff2db8ab }) },
                                           { 1.0, shade(juce::Colour{ 0xff229b90 }) } }));
    else
        g.setGradientFill(vertical(face, { { 0.0, shade(juce::Colour{ 0xff6b6e73 }) },
                                           { 0.16, shade(juce::Colour{ 0xff4c4f54 }) },
                                           { 0.52, shade(juce::Colour{ 0xff3e4145 }) },
                                           { 0.84, shade(juce::Colour{ 0xff35373b }) },
                                           { 1.0, shade(juce::Colour{ 0xff2b2d31 }) } }));
    g.fillPath(facePath);

    if (isButtonDown)
        drawInnerShadow(g, facePath, teal ? juce::Colour{ 0x73003c37 } : juce::Colours::black.withAlpha(0.5f), 3,
                        { 0, 2 });
    else
    {
        drawInnerShadow(g, facePath, juce::Colours::white.withAlpha(teal ? 0.6f : 0.28f), 0, { 0, 1 });
        drawInnerShadow(g, facePath, teal ? juce::Colour{ 0x66004640 } : juce::Colours::black.withAlpha(0.35f), 2,
                        { 0, -2 });
    }
    if (isMouseOver && !isButtonDown)
    {
        g.setColour(juce::Colours::white.withAlpha(0.04f));
        g.fillPath(facePath);
    }

    // Legend: printed text, or a small triangle for the up / down keys.
    const auto ink = juce::Colour{ 0xffdde0e3 };
    if (symbol != Symbol::none)
    {
        const auto c = face.getCentre();
        juce::Path triangle;
        if (symbol == Symbol::up)
            triangle.addTriangle(c.x - 4.2f, c.y + 3.0f, c.x + 4.2f, c.y + 3.0f, c.x, c.y - 3.6f);
        else
            triangle.addTriangle(c.x - 4.2f, c.y - 3.0f, c.x + 4.2f, c.y - 3.0f, c.x, c.y + 3.6f);
        g.setColour(ink);
        g.fillPath(triangle);
    }
    else if (label.isNotEmpty())
    {
        g.setColour(ink);
        g.setFont(labelFont(11.0f, Weight::bold, 1.2f));
        g.drawText(label, face.translated(0.6f, 0.5f), juce::Justification::centred, false);
    }
}

} // namespace bokehwash::ui
