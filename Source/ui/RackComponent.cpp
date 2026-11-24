#include "ui/RackComponent.h"

#include "ui/Surfaces.h"
#include "ui/Theme.h"

namespace bokehwash::ui
{

namespace
{
constexpr float caseRadius = 10.0f;
constexpr int frameRateHz = 30;
} // namespace

RackComponent::RackComponent(juce::AudioProcessorValueTreeState& state, MeterLevels& meterLevels,
                             ProgramStore& program, std::function<double()> sampleRate)
    : meters(meterLevels), panel(state, program), drawer(state, std::move(sampleRate))
{
    panel.onDisplayStyleChanged = [this](bool green) {
        if (onDisplayStyleChanged)
            onDisplayStyleChanged(green);
    };
    addAndMakeVisible(panel);
    addAndMakeVisible(handle);
    addAndMakeVisible(sizes); // after the handle, so the pills sit on top of it
    addChildComponent(drawer);
    drawer.setUnitState(panel.isPowered(), panel.isBypassed());

    handle.onClick = [this] {
        drawer.setVisible(handle.getToggleState());
        if (onDrawerToggled)
            onDrawerToggled(handle.getToggleState());
    };
    sizes.onScaleChosen = [this](float scale) {
        if (onScaleChosen)
            onScaleChosen(scale);
    };

    setSize(theme::rackWidth, heightFor(false));

    lastTickMs = juce::Time::getMillisecondCounterHiRes();
    startTimerHz(frameRateHz);
}

RackComponent::~RackComponent()
{
    stopTimer();
}

void RackComponent::timerCallback()
{
    const auto now = juce::Time::getMillisecondCounterHiRes();
    const auto seconds = juce::jlimit(0.0, 0.1, (now - lastTickMs) / 1000.0);
    lastTickMs = now;

    // Taken every frame, even with nothing showing them, so no stale peak waits for the next reader.
    const auto levels = meters.take();
    panel.tick(levels, seconds);
    drawer.setUnitState(panel.isPowered(), panel.isBypassed());
    drawer.tick(levels, seconds);
}

int RackComponent::heightFor(bool drawerOpen)
{
    return drawerOpen ? theme::rackOpenHeight : theme::rackClosedHeight;
}

void RackComponent::setDrawerOpen(bool open)
{
    handle.setToggleState(open, juce::dontSendNotification);
    drawer.setVisible(open);
}

void RackComponent::paint(juce::Graphics& g)
{
    using namespace surfaces;
    const auto bounds = getLocalBounds().toFloat();

    // Case: a dark moulding behind everything. Closed, its rounded bottom is the drawer handle's.
    juce::Path shell;
    shell.addRoundedRectangle(bounds, caseRadius);
    g.setGradientFill(vertical(bounds.withHeight(static_cast<float>(theme::rackClosedHeight)),
                               { { 0.0, juce::Colour{ 0xff3a3c40 } },
                                 { 0.3, juce::Colour{ 0xff2b2d30 } },
                                 { 1.0, juce::Colour{ 0xff232427 } } }));
    g.fillPath(shell);
    g.setColour(juce::Colours::white.withAlpha(0.12f));
    g.fillRect(bounds.reduced(caseRadius, 0.0f).withHeight(1.0f));

    // Plates cast short shadows onto the case.
    juce::Path plate;
    plate.addRoundedRectangle(theme::panelBounds.toFloat(), 6.0f);
    drawOuterShadow(g, plate, juce::Colours::black.withAlpha(0.55f), 8, { 0, 4 });

    if (drawer.isVisible())
    {
        juce::Path drawerPlate;
        drawerPlate.addRoundedRectangle(theme::drawerBounds.toFloat(), 6.0f);
        drawOuterShadow(g, drawerPlate, juce::Colours::black.withAlpha(0.45f), 6, { 0, 3 });
    }

    g.setColour(juce::Colour{ 0xff0b0c0d });
    g.drawRoundedRectangle(bounds.reduced(0.5f), caseRadius, 1.0f);
}

void RackComponent::resized()
{
    panel.setBounds(theme::panelBounds);
    handle.setBounds(theme::handleBounds);
    // SIZE and its pills: the right end of the handle bar, 12 px in.
    sizes.setBounds(theme::handleBounds.withTrimmedRight(12).withTrimmedLeft(theme::rackWidth - 12 - 200));
    drawer.setBounds(theme::drawerBounds);
}

} // namespace bokehwash::ui
