#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <memory>
#include <vector>

namespace bokehwash
{

class BokehWashAudioProcessor;

/** Simple test UI: one row per block of the original hardware unit, with an on/off switch and rotary controls.
    The skeuomorphic rack UI will replace this later. */
class BokehWashAudioProcessorEditor final : public juce::AudioProcessorEditor
{
public:
    explicit BokehWashAudioProcessorEditor(BokehWashAudioProcessor& processor);
    ~BokehWashAudioProcessorEditor() override = default;

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using ComboAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    struct Control
    {
        std::unique_ptr<juce::Label> label;
        std::unique_ptr<juce::Slider> slider;
        std::unique_ptr<juce::ComboBox> combo;
        std::unique_ptr<SliderAttachment> sliderAttachment;
        std::unique_ptr<ComboAttachment> comboAttachment;
    };

    struct Row
    {
        juce::String title;
        std::unique_ptr<juce::ToggleButton> toggle;
        std::unique_ptr<ButtonAttachment> toggleAttachment;
        std::vector<Control> controls;
    };

    void addRow(const juce::String& title, const char* toggleId, std::initializer_list<const char*> controlIds);
    Control makeControl(const char* parameterId);

    juce::AudioProcessorValueTreeState& state;
    std::vector<Row> rows;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BokehWashAudioProcessorEditor)
};

} // namespace bokehwash
