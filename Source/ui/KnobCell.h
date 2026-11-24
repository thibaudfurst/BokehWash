#pragma once

#include "ui/RackKnob.h"
#include "ui/ValueReadout.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace bokehwash::ui
{

/** One drawer control: the printed label, the knob, and its editable readout, stacked and centred. */
class KnobCell final : public juce::Component
{
public:
    KnobCell(juce::RangedAudioParameter& parameter, int knobDiameter = 48);

    /** Height for this cell's knob size: label 12, gaps 4, readout 19 (86 with a 48 px knob). */
    [[nodiscard]] int getIdealHeight() const { return labelHeight + gap + knobDiameter + gap + readoutHeight; }

    void paint(juce::Graphics& g) override;
    void resized() override;

    static constexpr int labelHeight = 12;
    static constexpr int gap = 4;
    static constexpr int readoutHeight = 19;
    static constexpr int readoutMinWidth = 58;

private:
    [[nodiscard]] juce::String editText() const;
    /** Wide enough for the longest value this parameter can show, at least 58 px. */
    [[nodiscard]] int readoutWidth() const;

    RackKnob knob;
    ValueReadout readout;
    int knobDiameter;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(KnobCell)
};

} // namespace bokehwash::ui
