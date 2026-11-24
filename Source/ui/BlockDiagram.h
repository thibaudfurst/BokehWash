#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <memory>

namespace bokehwash::ui
{

/** The block diagram printed on the original unit's cover: input -> COMP -> EQ -> two rows (MOD > REV above,
    REV > MOD below) chosen by SEL -> out. The out arrow points at the OUTPUT knob placed right after it.
    Click a box to switch its block on or off (filled = on); click SEL to swap the rows. The row not in use
    is dimmed. Drawn from 384 x 72 artwork at 1.3x. */
class BlockDiagram final : public juce::Component
{
public:
    explicit BlockDiagram(juce::AudioProcessorValueTreeState& state);
    ~BlockDiagram() override;

    static constexpr float scale = 1.3f;
    /** The artwork starts this far in, so the input lead's stroke at x = 0 isn't clipped. */
    static constexpr float inset = 1.0f;
    static constexpr int width = 501;  // inset + 384 x 1.3 (499.2), rounded up so the out arrow's tip fits
    static constexpr int height = 94;  // 72 x 1.3, rounded up
    /** Height of the OUT line in this component's coordinates (for lining up the OUTPUT knob). */
    static constexpr float outLineY = 36.0f * scale;

    /** False while the whole chain is bypassed or off: every box drawn as off (they still switch their blocks). */
    void setChainActive(bool active);

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    class BlockBox;
    class SelButton;

    void setRevFirst(bool revFirst);

    // comp, eq, then the upper row (MOD, REV) and the lower row (REV, MOD).
    std::array<std::unique_ptr<BlockBox>, 6> boxes;
    std::unique_ptr<SelButton> sel;
    std::unique_ptr<juce::ParameterAttachment> orderAttachment;
    bool revFirst = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BlockDiagram)
};

} // namespace bokehwash::ui
