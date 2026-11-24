#include "ui/Drawer.h"

#include "Parameters.h"
#include "ui/Fonts.h"
#include "ui/Surfaces.h"
#include "ui/Theme.h"

namespace bokehwash::ui
{

namespace
{
constexpr float plateRadius = 6.0f;

// Drawer geometry, in drawer coordinates.
constexpr int contentX = 20;
constexpr int contentWidth = 1000;
constexpr int diagramHeadingY = 14;
constexpr int graphicsHeadingY = 153;
constexpr int headingHeight = 17;
constexpr int sectionsY = 178;
constexpr int sectionGap = 20;
// The diagram's artwork starts at x = 20; the component starts its inset earlier.
const juce::Point<int> diagramPosition{ contentX - static_cast<int>(BlockDiagram::inset), 40 };
constexpr int outputKnob = 44;
// The OUTPUT knob's centre sits on the diagram's out line, which points at it.
const juce::Point<int> outputCell{ 525, diagramPosition.y + static_cast<int>(BlockDiagram::outLineY + 0.5f)
                                            - KnobCell::labelHeight - KnobCell::gap - outputKnob / 2 };
// The slide: 460 ms, easing out (cubic-bezier(.2, .85, .25, 1)), approximated by ComponentAnimator's
// start / end speeds.
constexpr int slideMilliseconds = 460;
constexpr double slideStartSpeed = 3.0;
constexpr double slideEndSpeed = 0.0;
constexpr int outputCellWidth = 58;
constexpr int outputMeterGap = 8;
// Held output peaks fall to 2 % per second.
constexpr double peakFallPerSecond = 0.02;

float gainToDb(float gain) { return gain > 1.0e-5f ? 20.0f * std::log10(gain) : -100.0f; }

juce::RangedAudioParameter& parameter(juce::AudioProcessorValueTreeState& state, const char* id)
{
    auto* p = state.getParameter(id);
    jassert(p != nullptr);
    return *p;
}

EffectSection::Spec compSpec()
{
    return { "COMPRESSOR", {}, "Compressor", params::compOn, 205,
             { { {}, { params::compThreshold, params::compRatio, params::compAttack, params::compLevel } } } };
}

EffectSection::Spec eqSpec()
{
    return { "EQUALIZER", {}, "EQ", params::eqOn, 205,
             { { {}, { params::eqLow, params::eqHigh, params::eqMid, params::eqMidFreq } } } };
}

EffectSection::Spec symSpec()
{
    return { "SYMPHONIC", "MOD", "Symphonic", params::symOn, 205,
             { { {}, { params::symSpeed, params::symDepth, params::symMix } } } };
}

EffectSection::Spec revSpec()
{
    // One switch for both panes: the original unit treats reverb -> delay as a single block.
    return { juce::String::fromUTF8("REVERB \xe2\x86\x92 DELAY"), "REV", "Reverb and delay",
             params::revOn, 325,
             { { "REVERBERATION",
                 { params::reverbTime, params::reverbHf, params::reverbPreDelay, params::reverbMix } },
               { "DELAY", { params::delayLeft, params::delayRight, params::delayFeedback, params::delayMix } } } };
}

void drawHeading(juce::Graphics& g, const juce::String& text, int y)
{
    const juce::Rectangle<float> area{ static_cast<float>(contentX), static_cast<float>(y),
                                       static_cast<float>(contentWidth), static_cast<float>(headingHeight) };
    g.setColour(theme::colours::plateInk);
    g.setFont(labelFont(12.5f, Weight::semiBold, 1.4f));
    g.drawText(text, area.withTrimmedBottom(3.0f), juce::Justification::centredLeft, false);
    g.fillRect(area.withTop(area.getBottom() - 1.5f));
}
} // namespace

Drawer::Drawer(juce::AudioProcessorValueTreeState& state, std::function<double()> currentSampleRate)
    : sampleRate(std::move(currentSampleRate)), compGraph(state), eqGraph(state),
      symGraph(state), revGraph(state), delayGraph(state), diagram(state), comp(state, compSpec()), eq(state, eqSpec()), sym(state, symSpec()), rev(state, revSpec()),
      output(parameter(state, params::output), outputKnob)
{
    addAndMakeVisible(backdrop); // first, so it lies under everything
    for (auto* c : std::initializer_list<juce::Component*>{ &diagram, &comp, &eq, &sym, &rev, &output,
                                                            &outputMeter, &eqRule, &symRule, &revRule })
        addAndMakeVisible(c);
    addChildComponent(shade); // last, so it lies over everything

    comp.setGraph(0, compGraph);
    eq.setGraph(0, eqGraph);
    sym.setGraph(0, symGraph);
    rev.setGraph(0, revGraph);
    rev.setGraph(1, delayGraph);

    orderAttachment = std::make_unique<juce::ParameterAttachment>(parameter(state, params::order), [this](float v) {
        const auto changed = revFirst != (v >= 0.5f);
        revFirst = v >= 0.5f;
        layoutSections(changed && isShowing());
    });
    orderAttachment->sendInitialUpdate();
}

Drawer::~Drawer() = default;

void Drawer::setUnitState(bool powered, bool bypassed)
{
    if (shade.isVisible() == powered)
    {
        shade.setVisible(!powered);
        // As on the panel: disabled, the controls under the shade are out of reach of the keyboard too.
        for (auto* child : getChildren())
            if (child != &shade && child != &backdrop)
                child->setEnabled(powered);
        if (!powered && hasKeyboardFocus(true))
            unfocusAllComponents();
    }

    const auto active = powered && !bypassed;
    if (active == chainActive)
        return;
    chainActive = active;
    diagram.setChainActive(active);
    for (auto* section : { &comp, &eq, &sym, &rev })
        section->setChainActive(active);
}

void Drawer::tick(const MeterLevels::Snapshot& levels, double seconds)
{
    // Drop the held peaks while shut, so a drawer that opens shows fresh peaks rather than ones held from before
    // it closed (its first paint included).
    if (!isShowing())
    {
        outputLeft = outputRight = 0.0f;
        outputMeter.setLevels(gainToDb(0.0f), gainToDb(0.0f));
        compGraph.setGainReduction(0.0f);
        return;
    }

    const auto fall = static_cast<float>(std::pow(peakFallPerSecond, seconds));
    outputLeft = std::max(levels.outputPeakLeft, outputLeft * fall);
    outputRight = std::max(levels.outputPeakRight, outputRight * fall);
    outputMeter.setLevels(gainToDb(outputLeft), gainToDb(outputRight));
    compGraph.setGainReduction(levels.gainReductionDb);

    if (sampleRate)
        eqGraph.setSampleRate(sampleRate());
    for (auto* graph : std::initializer_list<EffectGraph*>{ &compGraph, &eqGraph, &symGraph, &revGraph, &delayGraph })
        graph->poll();
    // Under the shade or in BYPASS the waves stand still (dimmed), like a switched-off block's.
    if (chainActive)
        symGraph.advance(seconds);
}

void Drawer::paintPlate(juce::Graphics& g) const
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

    drawHeading(g, "BLOCK DIAGRAM", diagramHeadingY);
    drawHeading(g, "EFFECT GRAPHICS", graphicsHeadingY);
}

void Drawer::Rule::paint(juce::Graphics& g)
{
    // 1 px of ink centred in a 2 px wide component, so it lands half-way into the gap.
    g.setColour(theme::colours::plateInkDim);
    g.fillRect(juce::Rectangle<float>{ 0.5f, 0.0f, 1.0f, static_cast<float>(getHeight()) });
}

void Drawer::resized()
{
    backdrop.setBounds(getLocalBounds());
    shade.setBounds(getLocalBounds());
    layoutSections(false);

    diagram.setTopLeftPosition(diagramPosition);
    const auto cellHeight = output.getIdealHeight();
    output.setBounds(outputCell.x, outputCell.y, outputCellWidth, cellHeight);
    outputMeter.setBounds(outputCell.x + outputCellWidth + outputMeterGap, outputCell.y, OutputMeter::width,
                          OutputMeter::height);
}

void Drawer::layoutSections(bool animate)
{
    auto& animator = juce::Desktop::getInstance().getAnimator();

    const auto place = [&](juce::Component& c, juce::Rectangle<int> target) {
        if (animate && target != c.getBounds())
            animator.animateComponent(&c, target, 1.0f, slideMilliseconds, false, slideStartSpeed, slideEndSpeed);
        else
        {
            animator.cancelAnimation(&c, false);
            c.setBounds(target);
        }
    };

    // COMP, EQ, then MOD and REV in signal order; each block after COMP carries its rule along.
    auto x = contentX;
    for (auto* section : { &comp, &eq, revFirst ? &rev : &sym, revFirst ? &sym : &rev })
    {
        place(*section, section->getBounds().withPosition(x, sectionsY));

        auto* rule = section == &eq ? &eqRule : section == &sym ? &symRule : section == &rev ? &revRule : nullptr;
        if (rule != nullptr)
            place(*rule, { x - sectionGap / 2 - 1, sectionsY, 2, EffectSection::height });

        x += section->getWidth() + sectionGap;
    }
}

} // namespace bokehwash::ui
