#pragma once

#include "ui/Drawer.h"
#include "ui/DrawerHandle.h"
#include "ui/FrontPanel.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <functional>

namespace bokehwash::ui
{

/** The whole rack at its logical 100 % size (1060 wide; 260 tall closed, 811 open).
    The editor scales it with a transform, so nothing in here deals with the UI size.
    A 30 Hz frame timer is the single reader of MeterLevels: it takes the levels once per frame and hands the
    snapshot to everything that shows them, so no reader steals peaks from another. */
class RackComponent final : public juce::Component, private juce::Timer
{
public:
    RackComponent(juce::AudioProcessorValueTreeState& state, MeterLevels& meters, ProgramStore& program,
                  std::function<double()> sampleRate);
    ~RackComponent() override;

    std::function<void(bool)> onDrawerToggled;
    std::function<void(float)> onScaleChosen;
    /** The LCD's style changed from the panel. */
    std::function<void(bool green)> onDisplayStyleChanged;

    void setGreenDisplay(bool green) { panel.setGreenDisplay(green); }

    void setDrawerOpen(bool open);
    [[nodiscard]] bool isDrawerOpen() const { return handle.getToggleState(); }

    /** Lights the SIZE pill matching `scale`. */
    void setCurrentScale(float scale) { sizes.setCurrentScale(scale); }

    [[nodiscard]] static int heightFor(bool drawerOpen);

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    void timerCallback() override;

    MeterLevels& meters;
    double lastTickMs = 0.0;

    FrontPanel panel;
    DrawerHandle handle;
    SizeSelector sizes;
    Drawer drawer;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RackComponent)
};

} // namespace bokehwash::ui
