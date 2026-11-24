#include "ui/FrontPanel.h"

#include "Parameters.h"
#include "ui/BlockSwitch.h"
#include "ui/Fonts.h"
#include "ui/ParameterInfo.h"
#include "ui/Surfaces.h"
#include "ui/Theme.h"
#include "ui/Wordmark.h"

#include <cmath>
#include <map>
#include <optional>

namespace bokehwash::ui
{

namespace
{
constexpr float plateRadius = 6.0f;

// Panel geometry, in panel coordinates. The right section's columns are 70 px apart.
constexpr float rightX = 650.0f;
constexpr float column(int i) { return rightX + 20.0f + 70.0f * static_cast<float>(i); }
const juce::Rectangle<float> lcdWindow{ 344.0f, 82.0f, 292.0f, 83.0f };
const juce::Rectangle<int> powerCollarBounds{ 21, 8, 66, 66 };
const juce::Rectangle<int> inputKnobBounds{ 106, 20, 168, 168 };
const juce::Point<float> peakLed{ 300.0f, 41.5f }, signalLed{ 300.0f, 83.5f };
constexpr float modRevRowX = 650.0f + 20.0f + 70.0f * 3.0f + 12.0f, modRevRowWidth = 128.0f;
constexpr float modRevRowY[2] = { 20.0f, 78.0f };

// Input LEDs: SIGNAL above about -26 dBFS, held peaks falling to 2 % per second; PEAK just under full
// scale, held for a moment after each hit (the falling level drops under its threshold within one frame).
constexpr float signalThreshold = 0.05f, peakThreshold = 0.98f;
constexpr double peakFallPerSecond = 0.02;
constexpr double peakHoldSeconds = 0.4;
constexpr double pulseSeconds = 1.0; // the PARAM selection outline's pulse

const juce::Colour silkscreen{ 0xffeceef0 };

juce::Path roundedRect(juce::Rectangle<float> area, float radius)
{
    juce::Path path;
    path.addRoundedRectangle(area, radius);
    return path;
}

juce::Font silkFont(float tracking) { return juce::Font{ labelFont(11.0f, Weight::semiBold, tracking) }; }

float silkWidth(const juce::String& text, float tracking)
{
    return juce::GlyphArrangement::getStringWidth(silkFont(tracking), text) - tracking;
}

/** Printed panel text with its slight shadow, centred in `area` (half the tracking added on the left so the
    trailing space does not push it off centre). */
void drawSilk(juce::Graphics& g, const juce::String& text, juce::Rectangle<float> area, float tracking = 1.3f,
              juce::Justification justification = juce::Justification::centred)
{
    g.setFont(silkFont(tracking));
    const auto shifted = area.translated(justification == juce::Justification::centred ? tracking * 0.5f : 0.0f, 0.0f);
    g.setColour(juce::Colours::black.withAlpha(0.55f));
    g.drawText(text, shifted.translated(0.0f, 1.0f), justification, false);
    g.setColour(silkscreen);
    g.drawText(text, shifted, justification, false);
}

/** A label with an LED before it ("(o) MEMORY"), centred in a 14 px row: where each part goes. */
struct LedLabel
{
    juce::Point<float> led;
    juce::Rectangle<float> text;
};

LedLabel ledLabel(const juce::String& text, float x, float y, float width)
{
    const auto textWidth = silkWidth(text, 1.2f);
    const auto left = x + (width - (9.0f + 5.0f + textWidth)) / 2.0f;
    return { { left + 4.5f, y + 7.0f }, { left + 14.0f, y, textWidth + 2.0f, 14.0f } };
}

/** The two halves of a MOD / REV order row: an LED label at each end. */
std::pair<LedLabel, LedLabel> orderRow(int row)
{
    const auto y = modRevRowY[row];
    const juce::String first = row == 0 ? "MOD" : "REV", second = row == 0 ? "REV" : "MOD";
    const auto firstWidth = 14.0f + silkWidth(first, 1.2f), secondWidth = 14.0f + silkWidth(second, 1.2f);
    return { ledLabel(first, modRevRowX, y, firstWidth),
             ledLabel(second, modRevRowX + modRevRowWidth - secondWidth, y, secondWidth) };
}

struct KeySpec
{
    panel::Key key;
    const char* name;
    PanelKey::Style style;
    juce::Rectangle<float> bounds;
    const char* legend = "";
    PanelKey::Symbol symbol = PanelKey::Symbol::none;
};

std::vector<KeySpec> keySpecs()
{
    using K = panel::Key;
    using S = PanelKey::Style;
    const auto teal = [](int i) { return juce::Rectangle<float>{ column(i) + 5.0f, 47.0f, 60.0f, 21.0f }; };
    const auto bottom = [](int i) { return juce::Rectangle<float>{ column(i) + 5.0f, 175.0f, 60.0f, 22.0f }; };
    return {
        { K::comp, "COMP", S::teal, teal(0) },
        { K::dist, "DIST", S::teal, teal(1) },
        { K::eq, "EQ", S::teal, teal(2) },
        // Named here for MOD > REV; refresh() renames them to follow the lit order row.
        { K::modRevFirst, "MOD", S::teal, teal(3) },
        { K::modRevSecond, "REV", S::teal, teal(4) },
        { K::down, "Down", S::dark, { rightX + 30.0f, 110.0f, 88.0f, 22.0f }, "", PanelKey::Symbol::down },
        { K::up, "Up", S::dark, { rightX + 139.0f, 110.0f, 85.0f, 22.0f }, "", PanelKey::Symbol::up },
        { K::sel, "SEL/ASN", S::dark, { column(3) + 5.0f, 110.0f, 60.0f, 22.0f }, "SEL/ASN" },
        { K::bypass, "BYPASS", S::dark, { column(4) + 5.0f, 110.0f, 60.0f, 22.0f }, "BYPASS" },
        { K::store, "STORE", S::dark, bottom(0) },
        { K::memory, "MEMORY", S::dark, bottom(1) },
        { K::recall, "RECALL", S::dark, bottom(2) },
        { K::param, "PARAM", S::dark, bottom(3) },
        { K::utility, "UTILITY", S::dark, bottom(4) },
    };
}

juce::String keyTooltip(panel::Key key)
{
    using K = panel::Key;
    switch (key)
    {
        case K::comp: return "COMP\nSwitches the compressor; in PARAM, edits it";
        case K::dist: return "DIST\nThe original patch leaves distortion off, so the plugin has no distortion block.";
        case K::eq: return "EQ\nSwitches the EQ; in PARAM, edits it";
        case K::modRevFirst:
        case K::modRevSecond: return {}; // see modRevTooltip()
        case K::down: return "Down\nLowers the value shown (hold to repeat)";
        case K::up: return "Up\nRaises the value shown (hold to repeat)";
        case K::sel: return "SEL/ASN\nNext parameter or utility item; on the program screen, swaps MOD and REV";
        case K::bypass: return "BYPASS\nCompare with the dry signal";
        case K::store: return "STORE\nKeeps the current settings in the memory";
        case K::memory: return "MEMORY\nThe program screen";
        case K::recall: return "RECALL\nBrings back the stored settings";
        case K::param: return "PARAM\nEdit a block: pick it with an effect key, step with SEL/ASN";
        case K::utility: return "UTILITY\nOutput, block order, display style, factory reset";
    }
    return {};
}

/** The 4th and 5th keys act on whichever of MOD / REV the lit order row prints around them. */
juce::String modRevTooltip(panel::Block block)
{
    return block == panel::Block::sym ? "MOD\nSwitches the symphonic; in PARAM, edits it"
                                      : "REV\nSwitches reverb and delay; in PARAM, edits them";
}

double nowSeconds() { return juce::Time::getMillisecondCounterHiRes() / 1000.0; }
} // namespace

// ---------------------------------------------------------------------------------------------------------------
/** Everything printed or moulded on the panel that never changes: rendered once per scale. */
class FrontPanel::Artwork final : public juce::Component
{
public:
    Artwork()
    {
        setInterceptsMouseClicks(false, false);
        setBufferedToImage(true);
        setAccessible(false);
    }

    void paint(juce::Graphics& g) override
    {
        paintPlate(g); // the wordmark is the LogoButton's
        paintLcdWell(g);
        paintLeftSection(g);
        paintRightSection(g);
    }

private:
    void paintPlate(juce::Graphics& g) const
    {
        using namespace surfaces;
        const auto bounds = getLocalBounds().toFloat();
        const auto plate = roundedRect(bounds, plateRadius);

        g.setGradientFill(vertical(bounds, { { 0.0, juce::Colour{ 0xff5f6165 } },
                                             { 0.1, juce::Colour{ 0xff55575b } },
                                             { 0.55, juce::Colour{ 0xff505256 } },
                                             { 1.0, juce::Colour{ 0xff48494d } } }));
        g.fillPath(plate);
        fillGrain(g, plate);

        {
            juce::Graphics::ScopedSaveState saved{ g };
            g.reduceClipRegion(plate);
            // The display section is a separate, slightly darker moulding.
            const auto mid = theme::midSection.toFloat();
            g.setGradientFill(vertical(mid, { { 0.0, juce::Colours::black.withAlpha(0.06f) },
                                              { 1.0, juce::Colours::black.withAlpha(0.12f) } }));
            g.fillRect(mid);

            // Seams between sections: a dark groove with a faint lit edge.
            for (const auto x : { theme::midSection.getX(), theme::rightSection.getX() })
            {
                g.setColour(juce::Colour{ 0xff1c1d1f });
                g.fillRect(juce::Rectangle<float>{ static_cast<float>(x), 0.0f, 2.0f, bounds.getHeight() });
                g.setColour(juce::Colours::white.withAlpha(0.07f));
                g.fillRect(juce::Rectangle<float>{ static_cast<float>(x) + 2.0f, 0.0f, 1.0f, bounds.getHeight() });
            }

            // Moulded edges: lit top, shaded bottom.
            g.setColour(juce::Colours::white.withAlpha(0.16f));
            g.fillRect(bounds.withHeight(1.0f));
            g.setColour(juce::Colours::black.withAlpha(0.4f));
            g.fillRect(bounds.withTop(bounds.getBottom() - 1.0f));
        }

        g.setColour(juce::Colour{ 0xff1a1b1d });
        g.drawRoundedRectangle(bounds.reduced(0.5f), plateRadius, 1.0f);
    }

    void paintLcdWell(juce::Graphics& g) const
    {
        using namespace surfaces;
        const auto mid = theme::midSection.toFloat();

        // Recessed well holding the grilles and the display window (the window is the LcdDisplay's).
        const auto wellArea = juce::Rectangle<float>{ mid.getX() + 10.0f, 50.0f, mid.getWidth() - 20.0f, 148.0f };
        const auto well = roundedRect(wellArea, 4.0f);
        g.setColour(juce::Colours::white.withAlpha(0.2f));
        g.fillRoundedRectangle(wellArea.translated(0.0f, 1.0f), 4.0f);
        g.setColour(juce::Colour{ 0xff0d0e0f });
        g.fillPath(well);
        drawInnerShadow(g, well, juce::Colours::black, 5, { 0, 2 });

        const auto grilleX = mid.getX() + 14.0f;
        const auto grilleWidth = mid.getWidth() - 28.0f;
        drawGrille(g, { grilleX, 53.0f, grilleWidth, 28.0f }, true);
        drawGrille(g, { grilleX, 167.0f, grilleWidth, 28.0f }, false);
    }

    static void paintCollar(juce::Graphics& g, juce::Rectangle<float> area, float darkPortion)
    {
        using namespace surfaces;
        const auto collar = roundedRect(area, area.getWidth() / 2.0f);
        juce::ColourGradient fill{ juce::Colour{ 0xff141517 }, area.getCentre(), juce::Colour{ 0xff3a3c40 },
                                   area.getCentre().translated(area.getWidth() / 2.0f, 0.0f), true };
        fill.addColour(darkPortion, juce::Colour{ 0xff141517 });
        fill.addColour(darkPortion + 0.08, juce::Colour{ 0xff26282b });
        g.setGradientFill(fill);
        g.fillPath(collar);
        drawInnerShadow(g, collar, juce::Colours::black.withAlpha(0.85f), 3, { 0, 2 });
        g.setColour(juce::Colours::white.withAlpha(0.12f));
        g.drawEllipse(area.expanded(0.5f).translated(0.0f, 0.5f), 1.0f);
    }

    void paintLeftSection(juce::Graphics& g) const
    {
        using namespace surfaces;

        // POWER's recessed collar; the cap in it is the PowerSwitch.
        paintCollar(g, powerCollarBounds.toFloat(), 0.62f);
        drawSilk(g, "POWER", { 26.0f, 80.0f, 56.0f, 11.0f });

        // INPUT: a 1/4" jack, a nickel ring nut around a dark bore with a thin brass sleeve edge.
        const juce::Rectangle<float> jackCollar{ 21.0f, 96.0f, 66.0f, 66.0f };
        paintCollar(g, jackCollar, 0.70f);
        const auto nut = jackCollar.reduced(8.0f);
        const auto nutPath = roundedRect(nut, nut.getWidth() / 2.0f);
        drawOuterShadow(g, nutPath, juce::Colours::black.withAlpha(0.75f), 4, { 0, 2 });
        juce::ColourGradient metal{ juce::Colour{ 0xffe9ecef }, nut.getTopLeft(), juce::Colour{ 0xff5f6368 },
                                    nut.getBottomRight(), false };
        metal.addColour(0.3, juce::Colour{ 0xffa6aaaf });
        metal.addColour(0.5, juce::Colour{ 0xfff4f6f7 });
        metal.addColour(0.7, juce::Colour{ 0xff9a9ea3 });
        g.setGradientFill(metal);
        g.fillPath(nutPath);
        g.setColour(juce::Colours::black.withAlpha(0.06f));
        for (auto r = 3.0f; r < nut.getWidth() / 2.0f; r += 2.3f)
            g.drawEllipse(nut.withSizeKeepingCentre(r * 2.0f, r * 2.0f), 0.6f);
        drawInnerShadow(g, nutPath, juce::Colours::white.withAlpha(0.75f), 0, { 0, 1 });
        drawInnerShadow(g, nutPath, juce::Colours::black.withAlpha(0.5f), 1, { 0, -1 });

        const auto bore = jackCollar.reduced(20.0f);
        g.setColour(juce::Colour{ 0xff3b3022 });
        g.fillEllipse(bore.expanded(2.4f));
        g.setColour(juce::Colour{ 0xff8c7448 });
        g.fillEllipse(bore.expanded(1.6f));
        const auto borePath = roundedRect(bore, bore.getWidth() / 2.0f);
        g.setGradientFill(juce::ColourGradient{ juce::Colour{ 0xff1d1b17 }, bore.getRelativePoint(0.5f, 0.62f),
                                                juce::Colours::black, bore.getRelativePoint(0.5f, 1.3f), true });
        g.fillPath(borePath);
        drawInnerShadow(g, borePath, juce::Colours::black, 4, { 0, 3 });
        drawSilk(g, "INPUT", { 26.0f, 170.0f, 56.0f, 11.0f });

        // INPUT LEVEL's printed scale; the knob draws its own tick ring.
        drawSilk(g, "0", { 100.0f, 176.0f, 20.0f, 11.0f });
        drawSilk(g, "10", { 261.0f, 176.0f, 24.0f, 11.0f });
        drawSilk(g, "INPUT LEVEL", { 120.0f, 194.0f, 140.0f, 11.0f });
        drawSilk(g, "PEAK", { 274.0f, 20.0f, 52.0f, 11.0f });
        drawSilk(g, "SIGNAL", { 274.0f, 62.0f, 52.0f, 11.0f });
    }

    void paintRightSection(juce::Graphics& g) const
    {
        // Effect labels over the teal keys, each with its LED (drawn by the lights).
        const char* effects[] = { "COMP", "DIST", "EQ" };
        for (auto i = 0; i < 3; ++i)
            drawSilk(g, effects[i], ledLabel(effects[i], column(i), 20.0f, 70.0f).text, 1.2f,
                     juce::Justification::centredLeft);
        for (auto row = 0; row < 2; ++row)
        {
            const auto [first, second] = orderRow(row);
            drawSilk(g, row == 0 ? "MOD" : "REV", first.text, 1.2f, juce::Justification::centredLeft);
            drawSilk(g, row == 0 ? "REV" : "MOD", second.text, 1.2f, juce::Justification::centredLeft);
        }

        // The bracket joining the two order rows.
        g.setColour(juce::Colour{ 0xffcfd2d6 }.withAlpha(0.6f));
        const juce::Rectangle<float> bracket{ column(3) + 3.0f, 27.0f, 6.0f, 58.0f };
        g.fillRect(bracket.withWidth(1.5f));
        g.fillRect(bracket.withHeight(1.5f));
        g.fillRect(bracket.withTop(bracket.getBottom() - 1.5f));

        // The menu keys' labels.
        drawSilk(g, "STORE", { column(0), 152.0f, 70.0f, 11.0f });
        drawSilk(g, "RECALL", { column(2), 152.0f, 70.0f, 11.0f });
        for (const auto& [i, text] : { std::pair{ 1, "MEMORY" }, std::pair{ 3, "PARAM" }, std::pair{ 4, "UTILITY" } })
            drawSilk(g, text, ledLabel(text, column(i), 152.0f, 70.0f).text, 1.2f, juce::Justification::centredLeft);
    }
};

// ---------------------------------------------------------------------------------------------------------------
/** The panel's LEDs and the lit order line: repainted only when one of them changes. */
class FrontPanel::Lights final : public juce::Component
{
public:
    struct State
    {
        bool comp = false, eq = false, modFirst = false, revSecond = false, revFirst = false, modSecond = false;
        bool memory = false, param = false, utility = false, peak = false, signal = false;
        int activeRow = 0; ///< the order row in use (0: MOD > REV)
        bool powered = true;

        bool operator==(const State&) const = default;
    };

    Lights()
    {
        setInterceptsMouseClicks(false, false);
        setAccessible(false);
    }

    void setState(const State& newState)
    {
        if (newState == current)
            return;
        current = newState;
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        drawLed(g, peakLed, current.peak);
        drawLed(g, signalLed, current.signal, true);

        drawLed(g, ledLabel("COMP", column(0), 20.0f, 70.0f).led, current.comp);
        drawLed(g, ledLabel("DIST", column(1), 20.0f, 70.0f).led, false);
        drawLed(g, ledLabel("EQ", column(2), 20.0f, 70.0f).led, current.eq);

        for (auto row = 0; row < 2; ++row)
        {
            const auto [first, second] = orderRow(row);
            drawLed(g, first.led, row == 0 ? current.modFirst : current.revFirst);
            drawLed(g, second.led, row == 0 ? current.revSecond : current.modSecond);

            // The line between them: amber and glowing for the order in use.
            const juce::Rectangle<float> line{ first.text.getRight() + 4.0f, modRevRowY[row] + 6.5f,
                                               second.led.x - 4.5f - 6.0f - (first.text.getRight() + 4.0f), 1.0f };
            const auto active = current.powered && row == current.activeRow;
            if (active)
            {
                const juce::Colour amber{ 0xffffb02e };
                g.setColour(amber.withAlpha(0.25f));
                g.fillRoundedRectangle(line.expanded(0.0f, 3.0f), 3.0f);
                g.setColour(amber.withAlpha(0.45f));
                g.fillRoundedRectangle(line.expanded(0.0f, 1.2f), 1.2f);
                g.setColour(amber);
            }
            else
                g.setColour(juce::Colour{ 0xffcfd2d6 }.withAlpha(0.35f));
            g.fillRect(line);
        }

        drawLed(g, ledLabel("MEMORY", column(1), 152.0f, 70.0f).led, current.memory);
        drawLed(g, ledLabel("PARAM", column(3), 152.0f, 70.0f).led, current.param);
        drawLed(g, ledLabel("UTILITY", column(4), 152.0f, 70.0f).led, current.utility);
    }

private:
    State current;
};

// ---------------------------------------------------------------------------------------------------------------
/** Records which parameter a user gesture outside the panel last moved (a drawer knob, INPUT LEVEL, a block
    switch), so the LCD can show it. Listener callbacks may come from any thread: atomics only. */
class FrontPanel::TouchWatcher final : private juce::AudioProcessorParameter::Listener
{
public:
    explicit TouchWatcher(juce::AudioProcessor& processor) : parameters(processor.getParameters())
    {
        inGesture = std::make_unique<std::atomic<bool>[]>(static_cast<std::size_t>(parameters.size()));
        for (auto* p : parameters)
            p->addListener(this);
    }

    ~TouchWatcher() override
    {
        for (auto* p : parameters)
            p->removeListener(this);
    }

    /** While set, changes are the panel's own (a key press, STORE / RECALL): no readout. Message thread. */
    std::atomic<bool> ignoring{ false };

    /** The parameter touched since the last call, if any. */
    [[nodiscard]] juce::AudioProcessorParameter* takeTouched()
    {
        const auto count = touchCount.load();
        if (count == lastSeen)
            return nullptr;
        lastSeen = count;
        const auto index = touchedIndex.load();
        return juce::isPositiveAndBelow(index, parameters.size()) ? parameters[index] : nullptr;
    }

private:
    void parameterValueChanged(int index, float) override
    {
        if (!ignoring.load() && juce::isPositiveAndBelow(index, parameters.size())
            && inGesture[static_cast<std::size_t>(index)].load())
        {
            touchedIndex.store(index);
            touchCount.fetch_add(1);
        }
    }

    void parameterGestureChanged(int index, bool starting) override
    {
        if (juce::isPositiveAndBelow(index, parameters.size()))
            inGesture[static_cast<std::size_t>(index)].store(starting);
    }

    juce::Array<juce::AudioProcessorParameter*> parameters;
    std::unique_ptr<std::atomic<bool>[]> inGesture;
    std::atomic<int> touchedIndex{ -1 };
    std::atomic<unsigned> touchCount{ 0 };
    unsigned lastSeen = 0;
};

// ---------------------------------------------------------------------------------------------------------------
/** The controller's view of the plugin: the APVTS parameters, the program memory and the display style. */
class FrontPanel::Host final : public panel::Host
{
public:
    Host(FrontPanel& p, juce::AudioProcessorValueTreeState& s, ProgramStore& store)
        : owner(p), state(s), program(store)
    {
    }

    float value(std::string_view id) const override
    {
        const auto& p = parameter(id);
        return p.convertFrom0to1(p.getValue());
    }

    void setValue(std::string_view id, float plainValue) override
    {
        auto& p = parameter(id);
        const auto normalised = p.convertTo0to1(p.getNormalisableRange().snapToLegalValue(plainValue));
        if (juce::exactlyEqual(normalised, p.getValue()))
            return;
        const auto scope = ignoreTouches();
        p.beginChangeGesture();
        p.setValueNotifyingHost(normalised);
        p.endChangeGesture();
    }

    float normalised(std::string_view id) const override { return parameter(id).getValue(); }

    float fromNormalised(std::string_view id, float proportion) const override
    {
        const auto& range = parameter(id).getNormalisableRange();
        return range.snapToLegalValue(range.convertFrom0to1(juce::jlimit(0.0f, 1.0f, proportion)));
    }

    float interval(std::string_view id) const override { return parameter(id).getNormalisableRange().interval; }

    int choiceCount(std::string_view id) const override
    {
        auto& p = parameter(id);
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(&p))
            return choice->choices.size();
        return dynamic_cast<juce::AudioParameterBool*>(&p) != nullptr ? 2 : 0;
    }

    std::string text(std::string_view id) const override
    {
        return formatValue(info(id).format, static_cast<double>(value(id)));
    }

    bool isEdited() const override { return program.isEdited(); }

    void store() override { program.store(); }

    void recall() override
    {
        const auto scope = ignoreTouches();
        program.recall();
    }

    void resetToFactory() override
    {
        const auto scope = ignoreTouches();
        program.resetToFactory();
    }

    bool isGreenDisplay() const override { return owner.greenDisplay; }

    void setGreenDisplay(bool green) override
    {
        owner.setGreenDisplay(green);
        if (owner.onDisplayStyleChanged)
            owner.onDisplayStyleChanged(green);
    }

    bool isPowered() const override { return value(params::hostBypass) < 0.5f; }
    bool isBypassed() const override { return value(params::panelBypass) >= 0.5f; }
    void setBypassed(bool bypassed) override { setValue(params::panelBypass, bypassed ? 1.0f : 0.0f); }
    void setPowered(bool on) { setValue(params::hostBypass, on ? 0.0f : 1.0f); }

    TouchWatcher* touches = nullptr;

private:
    struct IgnoreScope
    {
        explicit IgnoreScope(TouchWatcher* w) : watcher(w)
        {
            if (watcher != nullptr)
                previous = watcher->ignoring.exchange(true);
        }
        ~IgnoreScope()
        {
            if (watcher != nullptr)
                watcher->ignoring.store(previous);
        }
        IgnoreScope(const IgnoreScope&) = delete;
        IgnoreScope& operator=(const IgnoreScope&) = delete;

        TouchWatcher* watcher;
        bool previous = false;
    };

    [[nodiscard]] IgnoreScope ignoreTouches() const { return IgnoreScope{ touches }; }

    /** Each ID's parameter and printed info, looked up once: the LCD asks for 20 to 30 values every frame. */
    struct Entry
    {
        juce::RangedAudioParameter* parameter = nullptr;
        std::optional<ParameterInfo> info;
    };

    Entry& entry(std::string_view id) const
    {
        auto it = entries.find(id);
        if (it == entries.end())
        {
            auto* p = state.getParameter(juce::String{ id.data(), id.size() });
            jassert(p != nullptr);
            it = entries.emplace(std::string{ id }, Entry{ p, std::nullopt }).first;
        }
        return it->second;
    }

    juce::RangedAudioParameter& parameter(std::string_view id) const { return *entry(id).parameter; }

    const ParameterInfo& info(std::string_view id) const
    {
        auto& e = entry(id);
        if (!e.info)
            e.info = makeParameterInfo(*e.parameter);
        return *e.info;
    }

    FrontPanel& owner;
    juce::AudioProcessorValueTreeState& state;
    ProgramStore& program;
    mutable std::map<std::string, Entry, std::less<>> entries; ///< std::less<>: found by string_view, no copy
};

// ---------------------------------------------------------------------------------------------------------------
/** The printed BOKEH WASH wordmark over the LCD, which opens the About panel. It lights up under the mouse. */
class FrontPanel::LogoButton final : public juce::Button
{
public:
    LogoButton() : juce::Button("About Bokeh Wash")
    {
        setTitle("About Bokeh Wash");
        setTooltip("About Bokeh Wash\nVersion, credits and license");
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
        setMouseClickGrabsKeyboardFocus(false);
    }

    static constexpr Wordmark mark{};
    static constexpr float top = 14.0f;

    /** Its bounds in panel coordinates: the words with a little room around them. */
    static juce::Rectangle<int> panelBounds()
    {
        const auto mid = theme::midSection.toFloat();
        const auto width = mark.width();
        return juce::Rectangle<float>{ mid.getCentreX() - width * 0.5f, top, width, 24.0f }
            .expanded(6.0f, 3.0f)
            .getSmallestIntegerContainer();
    }

    /** While off it sits above the shade (so it stays clickable), so it darkens itself as the shade would. */
    void setDimmed(bool shouldBeDimmed)
    {
        if (dimmed == shouldBeDimmed)
            return;
        dimmed = shouldBeDimmed;
        repaint();
    }

    void paintButton(juce::Graphics& g, bool isMouseOver, bool /*isButtonDown*/) override
    {
        const auto origin = getPosition().toFloat();
        const auto mid = theme::midSection.toFloat();
        auto colour = isMouseOver ? juce::Colours::white : theme::colours::wordmark;
        if (dimmed)
            colour = colour.interpolatedWith(juce::Colours::black, OffShade::darkening);
        mark.draw(g, mid.getCentreX() - mark.width() * 0.5f - origin.x, top - origin.y, colour);
        if (showFocusRing && hasKeyboardFocus(false))
        {
            g.setColour(theme::colours::focus);
            g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(1.0f), 3.0f, 2.0f);
        }
    }

    // The ring is only for tabbing here, not when closing the About panel hands the focus back.
    void focusGained(FocusChangeType cause) override
    {
        showFocusRing = cause == focusChangedByTabKey;
        repaint();
    }
    void focusLost(FocusChangeType) override { repaint(); }

private:
    bool dimmed = false;
    bool showFocusRing = false;
};

// ---------------------------------------------------------------------------------------------------------------
/** POWER: a plain round black cap in its collar, a latching switch as on the unit: on, it stays pushed in
    (smaller, darker, its rim in shadow); off, it stands proud. It drives the host's bypass (inverted). */
class FrontPanel::PowerSwitch final : public juce::Button
{
public:
    PowerSwitch() : juce::Button("POWER")
    {
        setToggleable(true);
        setTitle("Power");
        setTooltip("POWER\nSwitches the unit off (the host's bypass): the dry signal passes through");
        setMouseClickGrabsKeyboardFocus(false);
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
    }

    void paintButton(juce::Graphics& g, bool /*isMouseOver*/, bool isButtonDown) override
    {
        using namespace surfaces;
        const auto on = getToggleState();
        const auto pushed = on || isButtonDown;
        const auto centre = getLocalBounds().toFloat().getCentre();
        const auto diameter = isButtonDown ? 46.0f : (on ? 47.0f : 50.0f);
        const auto cap = juce::Rectangle<float>{ diameter, diameter }.withCentre(centre);
        const auto capPath = roundedRect(cap, diameter / 2.0f);

        if (!pushed)
            drawOuterShadow(g, capPath, juce::Colours::black.withAlpha(0.8f), 3, { 0, 2 });

        // Pushed in, the cap sits darker in the collar's shade.
        const auto brightness = pushed ? 0.82f : 1.0f;
        const auto tone = [brightness](juce::uint32 argb) {
            return juce::Colour{ argb }.withMultipliedBrightness(brightness);
        };
        juce::ColourGradient fill{ tone(0xff4a4c50), cap.getRelativePoint(0.42f, 0.3f), tone(0xff0b0b0c),
                                   cap.getRelativePoint(0.42f, 1.15f), true };
        fill.addColour(0.38, tone(0xff26282b));
        fill.addColour(0.72, tone(0xff141517));
        g.setGradientFill(fill);
        g.fillPath(capPath);

        if (pushed)
        {
            drawInnerShadow(g, capPath, juce::Colours::black.withAlpha(0.65f), 3, { 0, 2 });
            g.setColour(juce::Colours::black.withAlpha(0.75f));
            g.drawEllipse(cap.expanded(0.75f), 1.5f);
        }
        else
        {
            drawInnerShadow(g, capPath, juce::Colours::white.withAlpha(0.22f), 1, { 0, 1 });
            drawInnerShadow(g, capPath, juce::Colours::black.withAlpha(0.6f), 3, { 0, -2 });
        }

        if (showFocusRing && hasKeyboardFocus(false))
        {
            g.setColour(theme::colours::focus);
            g.drawEllipse(cap.expanded(4.0f), 2.0f);
        }
    }

    // A host may hand the editor's first focusable component the focus as it opens: the ring is only for
    // tabbing here.
    void focusGained(FocusChangeType cause) override
    {
        showFocusRing = cause == focusChangedByTabKey;
        repaint();
    }
    void focusLost(FocusChangeType) override { repaint(); }

private:
    bool showFocusRing = false;
};

// ---------------------------------------------------------------------------------------------------------------

namespace
{
juce::RangedAudioParameter& inputParameter(juce::AudioProcessorValueTreeState& state)
{
    auto* p = state.getParameter(params::inputLevel);
    jassert(p != nullptr);
    return *p;
}
} // namespace

FrontPanel::FrontPanel(juce::AudioProcessorValueTreeState& s, ProgramStore& program)
    : state(s), host(std::make_unique<Host>(*this, s, program)),
      touches(std::make_unique<TouchWatcher>(s.processor)), controller(*host),
      artwork(std::make_unique<Artwork>()), lights(std::make_unique<Lights>()),
      inputKnob(inputParameter(s), makeParameterInfo(inputParameter(s))),
      powerSwitch(std::make_unique<PowerSwitch>()), logo(std::make_unique<LogoButton>())
{
    host->touches = touches.get();
    setOpaque(false);

    addAndMakeVisible(*artwork);
    addAndMakeVisible(*lights);
    addAndMakeVisible(lcd);
    lcd.onClick = [this] { host->setGreenDisplay(!greenDisplay); };

    inputKnob.setLook(RackKnob::Look::panelDial);
    inputKnob.setTitle("Input level");
    addAndMakeVisible(inputKnob);

    for (const auto& spec : keySpecs())
    {
        auto key = std::make_unique<PanelKey>(spec.name, spec.style, spec.legend, spec.symbol);
        key->setTooltip(keyTooltip(spec.key));
        if (spec.key == panel::Key::dist)
            key->setMouseCursor(juce::MouseCursor::NormalCursor);
        if (spec.key == panel::Key::up || spec.key == panel::Key::down)
            key->setRepeatSpeed(380, 75, 40);
        key->onClick = [this, k = spec.key, button = key.get()] { pressed(k, *button); };
        addAndMakeVisible(*key);
        keys.emplace_back(spec.key, std::move(key));
    }

    // Over everything but POWER, which stays clickable while off.
    addChildComponent(shade);
    powerSwitch->onClick = [this] {
        host->setPowered(!host->isPowered());
        syncPower();
        refresh();
    };
    addAndMakeVisible(*powerSwitch);

    // The wordmark stays clickable while off, and the About panel lies over everything.
    logo->onClick = [this] { setAboutOpen(true); };
    addAndMakeVisible(*logo);
    about.onClose = [this] { setAboutOpen(false); };
    addChildComponent(about);

    // Opening the panel powered runs the lamp test, as switching on does.
    powered = !host->isPowered();
    syncPower();
    refresh();
}

FrontPanel::~FrontPanel() = default;

void FrontPanel::resized()
{
    artwork->setBounds(getLocalBounds());
    lights->setBounds(getLocalBounds());
    shade.setBounds(getLocalBounds());
    powerSwitch->setBounds(powerCollarBounds);
    logo->setBounds(LogoButton::panelBounds());
    about.setBounds(getLocalBounds());
    lcd.setBounds(lcdWindow.expanded(static_cast<float>(LcdDisplay::margin)).toNearestInt());
    inputKnob.setBounds(inputKnobBounds);

    const auto specs = keySpecs();
    for (std::size_t i = 0; i < keys.size(); ++i)
        keys[i].second->setBounds(specs[i].bounds.expanded(static_cast<float>(PanelKey::margin)).toNearestInt());
}

void FrontPanel::setGreenDisplay(bool green)
{
    greenDisplay = green;
    lcd.setGreen(green);
}

void FrontPanel::pressed(panel::Key key, const PanelKey& button)
{
    // A held up / down key repeats only where it changes a value.
    if (button.isDown() && button.getMillisecondsSinceButtonDown() > 300 && !controller.repeats(key))
        return;

    controller.press(key, nowSeconds());
    refresh();
}

bool FrontPanel::isPowered() const { return powered; }

void FrontPanel::setAboutOpen(bool open)
{
    if (open == about.isVisible())
        return;
    auto& animator = juce::Desktop::getInstance().getAnimator();
    if (open)
    {
        about.showNotice();
        about.setAlpha(0.0f);
        about.setVisible(true);
        animator.fadeIn(&about, 150);
        about.getCloseButton().grabKeyboardFocus();
    }
    else
    {
        const auto hadFocus = about.hasKeyboardFocus(true);
        about.setVisible(false);
        if (hadFocus)
            logo->grabKeyboardFocus();
    }
}

bool FrontPanel::isBypassed() const { return host->isBypassed(); }

void FrontPanel::syncPower()
{
    const auto now = host->isPowered();
    if (now == powered)
        return;
    powered = now;
    controller.powerChanged(powered, nowSeconds());
    powerSwitch->setToggleState(powered, juce::dontSendNotification);
    shade.setVisible(!powered);
    // The shade only takes clicks: disabled, the controls under it are also out of reach of the keyboard and
    // accessibility clients. POWER, the wordmark and the About panel (both above the shade) stay usable.
    const auto staysUsable = [this](const juce::Component* c) {
        return c == powerSwitch.get() || c == &shade || c == logo.get() || c == &about;
    };
    for (auto* child : getChildren())
        if (!staysUsable(child))
            child->setEnabled(powered);
    logo->setDimmed(!powered);
    if (!powered && hasKeyboardFocus(true) && !powerSwitch->hasKeyboardFocus(false)
        && !logo->hasKeyboardFocus(false) && !about.hasKeyboardFocus(true))
        unfocusAllComponents();
    inputLevel = 0.0f;
    peakHold = 0.0;
}

void FrontPanel::tick(const MeterLevels::Snapshot& levels, double seconds)
{
    syncPower();

    inputLevel = std::max(levels.inputPeak, inputLevel * static_cast<float>(std::pow(peakFallPerSecond, seconds)));
    peakHold = levels.inputPeak > peakThreshold ? peakHoldSeconds : std::max(0.0, peakHold - seconds);
    pulsePhase = std::fmod(pulsePhase + seconds / pulseSeconds, 1.0);

    if (auto* touched = touches->takeTouched())
        if (auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*>(touched))
            controller.touched(withId->getParameterID().toStdString(), nowSeconds());

    refresh();
}

void FrontPanel::refresh()
{
    lcd.setContent(controller.display(nowSeconds()));

    const auto on = [this](const char* id) { return host->value(id) >= 0.5f; };
    const auto active = host->isPowered() && !host->isBypassed();
    const auto revFirst = on(params::order);
    const auto mode = controller.mode();

    Lights::State s;
    s.powered = host->isPowered();
    s.comp = active && on(params::compOn);
    s.eq = active && on(params::eqOn);
    s.modFirst = active && on(params::symOn) && !revFirst;
    s.revSecond = active && on(params::revOn) && !revFirst;
    s.revFirst = active && on(params::revOn) && revFirst;
    s.modSecond = active && on(params::symOn) && revFirst;
    s.activeRow = revFirst ? 1 : 0;
    s.memory = s.powered && mode == panel::Mode::memory;
    s.param = s.powered && mode == panel::Mode::param;
    s.utility = s.powered && mode == panel::Mode::utility;
    s.signal = s.powered && inputLevel > signalThreshold;
    s.peak = s.powered && peakHold > 0.0;
    lights->setState(s);

    // The block PARAM mode edits: its teal key's outline pulses.
    const auto pulse = static_cast<float>(pulsePhase);
    for (auto& [key, button] : keys)
    {
        const auto selected = mode == panel::Mode::param && controller.blockOf(key) == controller.block();
        button->setSelected(selected, pulse);
    }

    // The 4th and 5th keys take the names of the effects printed around them in the lit row.
    if (revFirst != modRevKeysRevFirst)
    {
        modRevKeysRevFirst = revFirst;
        for (auto& [key, button] : keys)
            if (key == panel::Key::modRevFirst || key == panel::Key::modRevSecond)
            {
                const auto block = *controller.blockOf(key);
                const juce::String name = block == panel::Block::sym ? "MOD" : "REV";
                button->setName(name);
                button->setTitle(name);
                button->setTooltip(modRevTooltip(block));
            }
    }
}

} // namespace bokehwash::ui
