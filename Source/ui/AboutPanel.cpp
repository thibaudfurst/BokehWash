#include "ui/AboutPanel.h"

#include "BokehWashDocs.h"
#include "ui/Fonts.h"
#include "ui/Surfaces.h"
#include "ui/Theme.h"
#include "ui/Wordmark.h"

#include <type_traits>
#include <vector>

namespace bokehwash::ui
{

namespace
{
// The About plate's geometry, in panel coordinates (the panel is 1040 x 214).
constexpr float plateRadius = 6.0f;
constexpr int padLeft = 22, padTop = 16, padRight = 22, padBottom = 14;
constexpr int idWidth = 270, legalWidth = 300, columnGap = 26;
constexpr int headingHeight = 17, headingGap = 8;
constexpr int moreHeight = 118; // the right column's text, scrolling past this
constexpr int pillHeight = 18;
constexpr int closeHeadingClearance = 74; // keeps the LICENSE rule clear of CLOSE

const juce::Colour ink = theme::colours::plateInk;
const juce::Colour inkDim = ink.withAlpha(0.45f);

const char* const repositoryUrl = "https://github.com/thibaudfurst/BokehWash";
const char* const makerUrl = "https://thibaudfurst.me";

// The left column's spec rows (VERSION, MADE BY) at its bottom: the term, then its value.
constexpr int specRows = 2;
constexpr float specRowHeight = 16.0f, specRowGap = 3.0f, specValueGap = 12.0f;
const char* const specTerms[specRows]{ "VERSION", "MADE BY" };

juce::Font specTermFont() { return juce::Font{ labelFont(11.0f, Weight::medium, 1.0f) }; }

/** Where row `row`'s value starts and sits, in the plate's content area. */
juce::Rectangle<float> specValueArea(juce::Rectangle<float> content, int row)
{
    auto termWidth = 0.0f;
    for (const auto* term : specTerms)
        termWidth = std::max(termWidth, juce::GlyphArrangement::getStringWidth(specTermFont(), term));
    const auto top = content.getBottom() - static_cast<float>(specRows) * specRowHeight
                     - static_cast<float>(specRows - 1) * specRowGap;
    return { content.getX() + termWidth + specValueGap, top + static_cast<float>(row) * (specRowHeight + specRowGap),
             200.0f, specRowHeight };
}

juce::String utf8(const char* text) { return juce::String::fromUTF8(text); }

struct Run
{
    juce::String text;
    bool bold = false;
    bool italic = false;
    bool dim = false;
};
using Paragraph = std::vector<Run>;

/** Paragraphs as one attributed string, with a short gap after each (6 px). */
juce::AttributedString paragraphs(const std::vector<Paragraph>& text, float sizePx)
{
    juce::AttributedString result;
    result.setWordWrap(juce::AttributedString::byWord);
    result.setLineSpacing(sizePx * 0.25f);
    for (std::size_t i = 0; i < text.size(); ++i)
    {
        for (const auto& run : text[i])
        {
            auto font = juce::Font{ labelFont(sizePx, run.bold ? Weight::bold : Weight::medium, 0.3f) };
            if (run.italic)
                font = font.italicised();
            result.append(run.text, font, run.dim ? inkDim : ink);
        }
        if (i + 1 < text.size())
            result.append("\n\n", juce::Font{ labelFont(sizePx * 0.4f, Weight::medium) }, ink);
    }
    return result;
}

/** The built-in LICENSE, re-flowed: lines inside a paragraph joined, so the text wraps to the pane. */
std::vector<Paragraph> licenseText()
{
    const auto raw = juce::String::fromUTF8(docs::LICENSE, docs::LICENSESize).replace("\r\n", "\n");
    std::vector<Paragraph> result;
    for (const auto& block : juce::StringArray::fromLines(raw))
    {
        if (block.trim().isEmpty())
        {
            if (!result.empty() && !result.back().empty())
                result.emplace_back();
            continue;
        }
        if (result.empty())
            result.emplace_back();
        auto& paragraph = result.back();
        paragraph.push_back({ (paragraph.empty() ? "" : " ") + block.trim() });
    }
    if (!result.empty() && result.back().empty())
        result.pop_back();
    return result;
}

void drawHeading(juce::Graphics& g, const juce::String& text, juce::Rectangle<float> area)
{
    g.setColour(ink);
    g.setFont(labelFont(12.5f, Weight::semiBold, 1.4f));
    g.drawText(text, area.withTrimmedBottom(3.0f), juce::Justification::centredLeft, false);
    g.fillRect(area.withTop(area.getBottom() - 1.5f));
}
} // namespace

// ---------------------------------------------------------------------------------------------------------------
/** An outlined pill ("LICENSE TEXT", "CLOSE"), filled while lit or under the mouse. */
class AboutPanel::Pill final : public juce::Button
{
public:
    explicit Pill(const juce::String& label) : juce::Button(label)
    {
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
        setMouseClickGrabsKeyboardFocus(false);
        setWantsKeyboardFocus(true);
    }

    static juce::Font font() { return juce::Font{ labelFont(10.5f, Weight::semiBold, 1.0f) }; }

    [[nodiscard]] int idealWidth() const
    {
        return juce::roundToInt(juce::GlyphArrangement::getStringWidth(font(), getButtonText()) - 1.0f) + 18 + 3;
    }

    void paintButton(juce::Graphics& g, bool isMouseOver, bool /*isButtonDown*/) override
    {
        const auto area = getLocalBounds().toFloat().reduced(0.6f);
        const auto radius = area.getHeight() * 0.5f;
        const auto filled = getToggleState() || isMouseOver;
        if (filled)
        {
            g.setColour(ink);
            g.fillRoundedRectangle(area, radius);
        }
        g.setColour(ink);
        g.drawRoundedRectangle(area, radius, 1.2f);
        if (showFocusRing && hasKeyboardFocus(false))
        {
            g.setColour(theme::colours::focus);
            g.drawRoundedRectangle(area.expanded(2.0f), radius + 2.0f, 2.0f);
        }
        g.setColour(filled ? juce::Colour{ 0xff2b2c2f } : ink);
        g.setFont(font());
        g.drawText(getButtonText(), area.translated(0.5f, 0.5f), juce::Justification::centred, false);
    }

    // The ring is for keyboard users: not after a click, nor when the panel opens and hands CLOSE the focus.
    void focusGained(FocusChangeType cause) override
    {
        showFocusRing = cause == focusChangedByTabKey;
        repaint();
    }
    void focusLost(FocusChangeType) override { repaint(); }

    /** Space presses it too, as Return does. */
    bool keyPressed(const juce::KeyPress& key) override
    {
        if (key == juce::KeyPress::spaceKey)
        {
            triggerClick();
            return true;
        }
        return juce::Button::keyPressed(key);
    }

private:
    bool showFocusRing = false;
};

// ---------------------------------------------------------------------------------------------------------------
/** Wrapped, styled text in a fixed width, scrolling when taller than its pane. */
class AboutPanel::TextPane final : public juce::Component
{
public:
    /** `title` is what accessibility clients get as its name; without one, the text itself. */
    explicit TextPane(juce::AttributedString attributed, const juce::String& title = {})
        : text(std::move(attributed))
    {
        viewport.setViewedComponent(&content, false);
        viewport.setScrollBarsShown(true, false);
        viewport.setScrollBarThickness(6);
        viewport.getVerticalScrollBar().setColour(juce::ScrollBar::thumbColourId, inkDim);
        viewport.setWantsKeyboardFocus(false);
        content.text = &layout; // takes the mouse so the wheel reaches the viewport
        addAndMakeVisible(viewport);
        setTitle(title.isNotEmpty() ? title : text.getText());
    }

    /** The text's height at this width. */
    [[nodiscard]] float heightFor(float width) const
    {
        juce::TextLayout measured;
        measured.createLayout(text, width);
        return measured.getHeight();
    }

    void resized() override
    {
        viewport.setBounds(getLocalBounds());
        // Room for the scroll bar only when the text needs one.
        auto width = static_cast<float>(getWidth());
        if (heightFor(width) > static_cast<float>(getHeight()))
            width -= 10.0f;
        layout.createLayout(text, width);
        content.setSize(juce::roundToInt(width), juce::roundToInt(std::ceil(layout.getHeight())));
        viewport.setViewPosition(0, 0);
    }

    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
    {
        return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::staticText);
    }

    void scrollToTop() { viewport.setViewPosition(0, 0); }

private:
    struct Content final : public juce::Component
    {
        void paint(juce::Graphics& g) override { text->draw(g, getLocalBounds().toFloat()); }
        const juce::TextLayout* text = nullptr;
    };

    juce::AttributedString text;
    juce::TextLayout layout;
    juce::Viewport viewport;
    Content content;
};

// ---------------------------------------------------------------------------------------------------------------
/** "Source code: " then an underlined link that opens in the browser. */
class AboutPanel::Link final : public juce::Button
{
public:
    Link(const juce::String& lead, const juce::String& label, juce::URL target)
        : juce::Button(label), prefix(lead), url(std::move(target))
    {
        setTitle(lead + label);
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
        setTooltip(url.toString(false));
        setMouseClickGrabsKeyboardFocus(false);
        onClick = [this] { url.launchInDefaultBrowser(); };
    }

    static juce::Font font() { return juce::Font{ labelFont(11.0f, Weight::medium, 0.3f) }; }

    /** The prefix and the label, plus room for the focus ring. */
    [[nodiscard]] float idealWidth() const
    {
        return juce::GlyphArrangement::getStringWidth(font(), prefix + getButtonText()) + 3.0f;
    }

    void paintButton(juce::Graphics& g, bool isMouseOver, bool /*isButtonDown*/) override
    {
        const auto area = getLocalBounds().toFloat();
        g.setFont(font());
        g.setColour(ink);
        g.drawText(prefix, area, juce::Justification::centredLeft, false);

        const auto x = juce::GlyphArrangement::getStringWidth(font(), prefix);
        const auto width = juce::GlyphArrangement::getStringWidth(font(), getButtonText());
        g.setColour(isMouseOver ? juce::Colours::white : ink);
        g.drawText(getButtonText(), area.withTrimmedLeft(x), juce::Justification::centredLeft, false);
        g.fillRect(juce::Rectangle<float>{ x, area.getCentreY() + 6.0f, width, 1.0f });
        if (showFocusRing && hasKeyboardFocus(false))
        {
            g.setColour(theme::colours::focus);
            g.drawRect(area.withX(x - 2.0f).withWidth(width + 4.0f), 1.5f);
        }
    }

    // As the pills: the ring is for keyboard users only.
    void focusGained(FocusChangeType cause) override
    {
        showFocusRing = cause == focusChangedByTabKey;
        repaint();
    }
    void focusLost(FocusChangeType) override { repaint(); }

private:
    bool showFocusRing = false;
    juce::String prefix;
    juce::URL url;
};

// ---------------------------------------------------------------------------------------------------------------
AboutPanel::AboutPanel()
{
    setTitle("About Bokeh Wash");
    setFocusContainerType(FocusContainerType::keyboardFocusContainer);
    setWantsKeyboardFocus(false);
    setOpaque(false);

    const auto arrow = utf8(" \xe2\x86\x92 ");
    about = std::make_unique<TextPane>(paragraphs(
        { { { "A tribute to " },
            { "program 40", true },
            { " of a 1989 half-rack multi-effects unit from a famous Japanese maker of motorcycles and FM "
              "synths." } },
          { { "Bokeh Wash rebuilds that patch's compressor, EQ, symphonic chorus and reverb into delay, with every "
              "parameter exposed." } },
          { { "An independent recreation, not affiliated with or endorsed by the original maker.", false, false,
              true } } },
        11.5f));

    notice = std::make_unique<TextPane>(paragraphs(
        { { { "Bokeh Wash is free software: you can redistribute and modify it under the terms of the " },
            { "GNU Affero General Public License v3", true },
            { "." } },
          { { "It comes with " }, { "NO WARRANTY", true }, { ", to the extent permitted by law." } } },
        11.0f));
    source = std::make_unique<Link>("Source code: ",
                                    juce::String{ repositoryUrl }.fromFirstOccurrenceOf("://", false, false),
                                    juce::URL{ repositoryUrl });
    maker = std::make_unique<Link>("", JucePlugin_Manufacturer, juce::URL{ makerUrl });
    maker->setTitle(juce::String{ "Made by " } + JucePlugin_Manufacturer + " (website)");

    // The license pane is built on first showing: laying out the whole AGPL is not worth it for every editor.
    const auto dot = utf8(" \xc2\xb7 ");
    credits = std::make_unique<TextPane>(paragraphs(
        { { { "JUCE 8", true }, { dot + "Raw Material Software, used under the GNU AGPL v3." } },
          { { "Orbitron", true },
            { dot + "Matt McInerney, and " },
            { "Barlow", true },
            { dot + "Jeremy Tribby, under the SIL Open Font License 1.1." } } },
        11.0f));

    licenseButton = std::make_unique<Pill>("LICENSE TEXT");
    creditsButton = std::make_unique<Pill>("CREDITS");
    closeButton = std::make_unique<Pill>(utf8("CLOSE \xc3\x97"));
    licenseButton->setTitle("License text");
    creditsButton->setTitle("Credits");
    closeButton->setTitle("Close");
    closeButton->setTooltip("Close (Esc)");
    // The lit pill shows its text; pressing it again goes back to the notice.
    licenseButton->onClick = [this] { show(licenseButton->getToggleState() ? 0 : 1); };
    creditsButton->onClick = [this] { show(creditsButton->getToggleState() ? 0 : 2); };
    closeButton->onClick = [this] {
        if (onClose)
            onClose();
    };

    for (juce::Component* c : { static_cast<juce::Component*>(about.get()), static_cast<juce::Component*>(notice.get()),
                                static_cast<juce::Component*>(source.get()), static_cast<juce::Component*>(credits.get()),
                                static_cast<juce::Component*>(maker.get()),
                                static_cast<juce::Component*>(licenseButton.get()),
                                static_cast<juce::Component*>(creditsButton.get()),
                                static_cast<juce::Component*>(closeButton.get()) })
        addAndMakeVisible(c);

    show(0);
}

AboutPanel::~AboutPanel() = default;

juce::Component& AboutPanel::getCloseButton() { return *closeButton; }

void AboutPanel::showNotice() { show(0); }

void AboutPanel::show(int pane)
{
    if (pane == 1 && license == nullptr)
    {
        license = std::make_unique<TextPane>(paragraphs(licenseText(), 11.0f), "GNU Affero General Public License v3");
        addChildComponent(*license);
        license->setBounds(moreBounds());
    }

    licenseButton->setToggleState(pane == 1, juce::dontSendNotification);
    creditsButton->setToggleState(pane == 2, juce::dontSendNotification);
    notice->setVisible(pane == 0);
    source->setVisible(pane == 0);
    credits->setVisible(pane == 2);
    if (license != nullptr)
    {
        license->setVisible(pane == 1);
        license->scrollToTop();
    }
}

juce::Rectangle<int> AboutPanel::moreBounds() const
{
    const auto content = getLocalBounds().withTrimmedLeft(padLeft).withTrimmedTop(padTop)
                             .withTrimmedRight(padRight).withTrimmedBottom(padBottom);
    return { content.getRight() - legalWidth, content.getY() + headingHeight + headingGap, legalWidth, moreHeight };
}

bool AboutPanel::keyPressed(const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey)
    {
        if (onClose)
            onClose();
        return true;
    }
    return false;
}

void AboutPanel::paint(juce::Graphics& g)
{
    using namespace surfaces;
    const auto bounds = getLocalBounds().toFloat();
    juce::Path plate;
    plate.addRoundedRectangle(bounds, plateRadius);

    g.setGradientFill(vertical(bounds, { { 0.0, juce::Colour{ 0xff3d3e42 } },
                                         { 0.55, juce::Colour{ 0xff37383b } },
                                         { 1.0, juce::Colour{ 0xff323336 } } }));
    g.fillPath(plate);
    fillGrain(g, plate);
    g.setColour(juce::Colours::white.withAlpha(0.08f));
    g.fillRect(bounds.reduced(plateRadius, 0.0f).withHeight(1.0f));
    g.setColour(juce::Colour{ 0xff1a1b1d });
    g.drawRoundedRectangle(bounds.reduced(0.5f), plateRadius, 1.0f);

    const auto content = getLocalBounds().withTrimmedLeft(padLeft).withTrimmedTop(padTop)
                             .withTrimmedRight(padRight).withTrimmedBottom(padBottom).toFloat();

    // Left column: the wordmark, the spec list at the bottom, a rule on its right.
    Wordmark{ 25.0f, 26.0f }.draw(g, content.getX(), content.getY(), ink);
    g.setColour(inkDim);
    g.fillRect(juce::Rectangle<float>{ content.getX() + static_cast<float>(idWidth) - 1.2f, content.getY(), 1.2f,
                                       content.getHeight() });

    // The terms; the values are VERSION's text and the maker link (a child component).
    for (int row = 0; row < specRows; ++row)
    {
        const auto value = specValueArea(content, row);
        g.setFont(specTermFont());
        g.setColour(inkDim);
        g.drawText(specTerms[row], value.withX(content.getX()).withRight(value.getX() - specValueGap),
                   juce::Justification::centredLeft, false);
    }
    g.setFont(Link::font());
    g.setColour(ink);
    g.drawText(JucePlugin_VersionString, specValueArea(content, 0), juce::Justification::centredLeft, false);

    const auto middleX = content.getX() + static_cast<float>(idWidth + columnGap);
    const auto rightX = content.getRight() - static_cast<float>(legalWidth);
    const auto headingRow = juce::Rectangle<float>{ 0.0f, content.getY(), 0.0f, static_cast<float>(headingHeight) };
    drawHeading(g, "ABOUT", headingRow.withX(middleX).withRight(rightX - static_cast<float>(columnGap)));
    drawHeading(g, "LICENSE", headingRow.withX(rightX).withRight(content.getRight() - closeHeadingClearance));
}

void AboutPanel::resized()
{
    const auto content = getLocalBounds().withTrimmedLeft(padLeft).withTrimmedTop(padTop)
                             .withTrimmedRight(padRight).withTrimmedBottom(padBottom);
    const auto textTop = content.getY() + headingHeight + headingGap;

    const auto middleX = content.getX() + idWidth + columnGap;
    const auto rightX = content.getRight() - legalWidth;
    about->setBounds(middleX, textTop, rightX - columnGap - middleX, content.getBottom() - textTop);

    const auto more = moreBounds();
    if (license != nullptr)
        license->setBounds(more);
    credits->setBounds(more);
    // The source link right under the notice.
    const auto noticeHeight = juce::roundToInt(std::ceil(notice->heightFor(static_cast<float>(legalWidth))));
    notice->setBounds(more.withHeight(noticeHeight));
    source->setBounds(rightX, textTop + noticeHeight + 2, legalWidth, 16);
    // The maker link as wide as the name, so only the name takes clicks.
    const auto makerArea = specValueArea(content.toFloat(), 1);
    maker->setBounds(makerArea.withWidth(maker->idealWidth()).getSmallestIntegerContainer());

    const auto pillY = more.getBottom() + 8;
    licenseButton->setBounds(rightX, pillY, licenseButton->idealWidth(), pillHeight);
    creditsButton->setBounds(licenseButton->getRight() + 8, pillY, creditsButton->idealWidth(), pillHeight);
    closeButton->setBounds(getWidth() - 12 - closeButton->idealWidth(), 10, closeButton->idealWidth(), pillHeight);
}

} // namespace bokehwash::ui
