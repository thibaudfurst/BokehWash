#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <memory>

namespace bokehwash::ui
{

/** A block's on/off switch in the drawer: the panel's red LED with a printed ON / OFF beside it. */
class BlockSwitch final : public juce::Button
{
public:
    BlockSwitch(juce::AudioProcessorValueTreeState& state, const juce::String& parameterId,
                const juce::String& blockName);
    ~BlockSwitch() override;

    static constexpr int width = 49;
    static constexpr int height = 16;

    void paintButton(juce::Graphics& g, bool isMouseOver, bool isButtonDown) override;

    /** False while the whole chain is bypassed or off: the LED stays dark, the printed ON / OFF still shows the
        block's own state. */
    void setChainActive(bool active);

private:
    bool chainActive = true;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BlockSwitch)
};

/** The panel's round LED, 9 px, lit with a glow or dark: red (block switches, panel keys) or green (SIGNAL).
    Shared by the drawer and the panel. */
void drawLed(juce::Graphics& g, juce::Point<float> centre, bool lit, bool green = false);

} // namespace bokehwash::ui
