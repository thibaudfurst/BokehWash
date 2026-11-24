#include "ui/EffectSection.h"

#include "ui/Fonts.h"
#include "ui/Theme.h"

namespace bokehwash::ui
{

namespace
{
// Section geometry, in section coordinates.
constexpr int headerHeight = 20;
constexpr int graphTop = 28;
constexpr int graphHeight = 116;
constexpr int paneHeadingHeight = 12;
constexpr int paneGraphTop = 48;
constexpr int paneGraphHeight = 96;
constexpr int paneGap = 16;
constexpr int gridTop = 156;
constexpr int rowGap = 12;
constexpr int columnGap = 4;
constexpr int columns = 2;
constexpr float offAlpha = 0.4f;

constexpr float titleTracking = 1.1f;
constexpr float tagTracking = 0.9f;
} // namespace

EffectSection::EffectSection(juce::AudioProcessorValueTreeState& state, Spec s)
    : spec(std::move(s)), blockSwitch(state, spec.onParameterId, spec.blockName)
{
    // One group per block for screen readers and keyboard focus: its switch, then its knobs.
    setTitle(spec.blockName);
    setFocusContainerType(FocusContainerType::focusContainer);
    addAndMakeVisible(content);
    content.setInterceptsMouseClicks(false, true);
    addAndMakeVisible(blockSwitch);

    for (const auto& pane : spec.panes)
    {
        auto& paneCells = cells.emplace_back();
        for (const auto* id : pane.parameterIds)
        {
            auto* parameter = state.getParameter(id);
            jassert(parameter != nullptr);
            content.addAndMakeVisible(*paneCells.emplace_back(std::make_unique<KnobCell>(*parameter)));
        }
    }

    auto* onParameter = state.getParameter(spec.onParameterId);
    jassert(onParameter != nullptr);
    onAttachment = std::make_unique<juce::ParameterAttachment>(*onParameter,
                                                               [this](float v) { setBlockOn(v >= 0.5f); });
    onAttachment->sendInitialUpdate();

    setSize(spec.width, height);
}

EffectSection::~EffectSection() = default;

void EffectSection::setBlockOn(bool on)
{
    blockOn = on;
    updateDimming();
}

void EffectSection::setChainActive(bool active)
{
    chainActive = active;
    blockSwitch.setChainActive(active);
    updateDimming();
}

void EffectSection::updateDimming()
{
    content.setAlpha(blockOn && chainActive ? 1.0f : offAlpha);
}

juce::Rectangle<int> EffectSection::paneArea(std::size_t index) const
{
    const auto count = static_cast<int>(spec.panes.size());
    const auto width = (getWidth() - paneGap * (count - 1)) / count;
    return { static_cast<int>(index) * (width + paneGap), 0, width, getHeight() };
}

juce::Rectangle<int> EffectSection::getGraphArea(std::size_t index) const
{
    const auto pane = paneArea(index);
    return spec.panes.size() > 1 ? pane.withY(paneGraphTop).withHeight(paneGraphHeight)
                                 : pane.withY(graphTop).withHeight(graphHeight);
}

void EffectSection::setGraph(std::size_t index, juce::Component& graph)
{
    jassert(index < spec.panes.size());
    graphs.resize(spec.panes.size(), nullptr);
    graphs[index] = &graph;
    content.addAndMakeVisible(graph);
    graph.setBounds(getGraphArea(index));
}

void EffectSection::paint(juce::Graphics& g)
{
    const auto ink = theme::colours::plateInk;
    auto header = getLocalBounds().removeFromTop(headerHeight).toFloat();

    // Optional boxed plate tag ("MOD", "REV"), then the block's name.
    if (spec.tag.isNotEmpty())
    {
        const juce::Font tagFont{ labelFont(11.0f, Weight::semiBold, tagTracking) };
        const auto textWidth = juce::GlyphArrangement::getStringWidth(tagFont, spec.tag) - tagTracking;
        const juce::Rectangle<float> box{ header.getX() + 0.6f, header.getCentreY() - 7.4f, textWidth + 10.0f + 1.2f,
                                          14.8f };
        g.setColour(ink);
        g.drawRoundedRectangle(box, 2.0f, 1.2f);
        g.setFont(tagFont);
        g.drawText(spec.tag, box.withTrimmedTop(1.0f).translated(tagTracking * 0.5f, 0.0f),
                   juce::Justification::centred, false);
        header.removeFromLeft(box.getRight() + 6.0f);
    }

    g.setColour(ink);
    g.setFont(labelFont(12.0f, Weight::semiBold, titleTracking));
    g.drawText(spec.title, header, juce::Justification::centredLeft, false);

    // Pane headings ("REVERBERATION", "DELAY") over their graphs.
    if (spec.panes.size() > 1)
    {
        g.setFont(labelFont(11.5f, Weight::semiBold, 1.0f));
        for (std::size_t i = 0; i < spec.panes.size(); ++i)
            g.drawText(spec.panes[i].heading, paneArea(i).withY(graphTop).withHeight(paneHeadingHeight).toFloat(),
                       juce::Justification::centredLeft, false);
    }
}

void EffectSection::resized()
{
    content.setBounds(getLocalBounds());
    // The switch hangs 5 px past the right edge, so its LED lines up with the column's edge.
    blockSwitch.setBounds(getWidth() + 5 - BlockSwitch::width, (headerHeight - BlockSwitch::height) / 2,
                          BlockSwitch::width, BlockSwitch::height);

    for (std::size_t p = 0; p < graphs.size(); ++p)
        if (graphs[p] != nullptr)
            graphs[p]->setBounds(getGraphArea(p));

    for (std::size_t p = 0; p < cells.size(); ++p)
    {
        const auto pane = paneArea(p);
        const auto columnWidth = (pane.getWidth() - columnGap * (columns - 1)) / columns;
        const auto& paneCells = cells[p];

        for (std::size_t i = 0; i < paneCells.size(); ++i)
        {
            auto& cell = *paneCells[i];
            const auto row = static_cast<int>(i) / columns;
            const auto column = static_cast<int>(i) % columns;
            const auto cellHeight = cell.getIdealHeight();
            const auto y = gridTop + row * (cellHeight + rowGap);
            const auto spansRow = i + 1 == paneCells.size() && column == 0; // a lone last knob sits centred

            const auto x = spansRow ? pane.getX() : pane.getX() + column * (columnWidth + columnGap);
            cell.setBounds(x, y, spansRow ? pane.getWidth() : columnWidth, cellHeight);
        }
    }
}

} // namespace bokehwash::ui
