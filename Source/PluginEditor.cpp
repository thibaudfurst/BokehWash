#include "PluginEditor.h"

#include "PluginProcessor.h"
#include "ui/Theme.h"

#include <cmath>

namespace bokehwash
{

BokehWashAudioProcessorEditor::BokehWashAudioProcessorEditor(BokehWashAudioProcessor& p)
    : AudioProcessorEditor(&p), state(p.getValueTreeState()), store(p.getUiSettings()), settings(store.get()),
      rack(state, p.getMeterLevels(), p.getProgramStore(), [&p] { return p.getSampleRate(); })
{
    setLookAndFeel(&lookAndFeel);
    tooltips.setLookAndFeel(&lookAndFeel);
    addAndMakeVisible(rack);

    rack.setDrawerOpen(settings.drawerOpen);
    rack.setGreenDisplay(settings.greenDisplay);
    rack.onDisplayStyleChanged = [this](bool green) {
        settings.greenDisplay = green;
        saveSettings();
    };
    rack.onDrawerToggled = [this](bool open) {
        settings.drawerOpen = open;
        applyLayout();
        saveSettings();
    };
    rack.onScaleChosen = [this](float scale) {
        settings.scale = scale;
        applyLayout();
        saveSettings();
    };

    // Resizing comes from the host's or the OS's window frame; no corner grip over the rack.
    setResizable(true, false);
    applyLayout();

    store.addChangeListener(this);
}

BokehWashAudioProcessorEditor::~BokehWashAudioProcessorEditor()
{
    store.removeChangeListener(this);
    tooltips.setLookAndFeel(nullptr);
    setLookAndFeel(nullptr);
}

void BokehWashAudioProcessorEditor::applyLayout()
{
    const juce::ScopedValueSetter<bool> guard{ applyingLayout, true };

    const auto width = static_cast<double>(ui::theme::rackWidth);
    const auto height = static_cast<double>(ui::RackComponent::heightFor(settings.drawerOpen));
    rack.setSize(ui::theme::rackWidth, static_cast<int>(height));

    // Limits first (they may resize the window), then the aspect ratio, then the size itself.
    setResizeLimits(juce::roundToInt(width * ui::theme::minScale), juce::roundToInt(height * ui::theme::minScale),
                    juce::roundToInt(width * ui::theme::maxScale), juce::roundToInt(height * ui::theme::maxScale));
    if (auto* sizeConstrainer = getConstrainer())
        sizeConstrainer->setFixedAspectRatio(width / height);

    // setSize lays out through resized() when the size changes; the rack's height may have changed without it.
    const auto newWidth = juce::roundToInt(width * settings.scale), newHeight = juce::roundToInt(height * settings.scale);
    if (newWidth == getWidth() && newHeight == getHeight())
        resized();
    else
        setSize(newWidth, newHeight);
}

void BokehWashAudioProcessorEditor::saveSettings()
{
    store.set(settings);
}

void BokehWashAudioProcessorEditor::changeListenerCallback(juce::ChangeBroadcaster*)
{
    settings = store.get();
    rack.setDrawerOpen(settings.drawerOpen);
    rack.setGreenDisplay(settings.greenDisplay);
    applyLayout();
}

void BokehWashAudioProcessorEditor::paint(juce::Graphics& g)
{
    // Only shows at the rack's rounded corners.
    g.fillAll(ui::theme::colours::background);
}

void BokehWashAudioProcessorEditor::resized()
{
    const auto scale = static_cast<float>(getWidth()) / static_cast<float>(ui::theme::rackWidth);
    rack.setTransform(juce::AffineTransform::scale(scale));
    rack.setCurrentScale(applyingLayout ? settings.scale : scale);

    // A drag on the window frame: remember the new free scale. The tolerance matches the SIZE pills', so a
    // host rounding the window by a pixel or two after a SIZE click does not turn the step into a free scale.
    if (!applyingLayout && std::abs(scale - settings.scale) > ui::theme::scaleTolerance)
    {
        settings.scale = juce::jlimit(ui::theme::minScale, ui::theme::maxScale, scale);
        saveSettings();
    }
}

} // namespace bokehwash
