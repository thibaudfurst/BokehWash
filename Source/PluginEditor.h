#pragma once

#include "ui/BokehWashLookAndFeel.h"
#include "ui/RackComponent.h"
#include "ui/UiState.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace bokehwash
{

class BokehWashAudioProcessor;

/** Hosts the rack UI. The rack is laid out once at 100 %; the editor scales it with a transform, so the SIZE
    steps and free window resizing (fixed aspect ratio) only change that one transform. */
class BokehWashAudioProcessorEditor final : public juce::AudioProcessorEditor, private juce::ChangeListener
{
public:
    explicit BokehWashAudioProcessorEditor(BokehWashAudioProcessor& processor);
    ~BokehWashAudioProcessorEditor() override;

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    /** Sizes the window for the drawer state and scale, and limits resizing to that aspect ratio. */
    void applyLayout();
    void saveSettings();

    /** A state load restored other UI settings: show them. */
    void changeListenerCallback(juce::ChangeBroadcaster* source) override;

    juce::AudioProcessorValueTreeState& state;
    ui::UiSettingsStore& store;
    ui::UiSettings settings;
    ui::BokehWashLookAndFeel lookAndFeel;
    ui::RackComponent rack;
    juce::TooltipWindow tooltips{ this, 600 };
    bool applyingLayout = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BokehWashAudioProcessorEditor)
};

} // namespace bokehwash
