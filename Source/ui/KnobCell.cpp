#include "ui/KnobCell.h"

#include "ui/Fonts.h"
#include "ui/Theme.h"

#include <cmath>

namespace bokehwash::ui
{

namespace
{
constexpr float labelTracking = 1.0f;

juce::Font cellLabelFont()
{
    return juce::Font{ labelFont(11.5f, Weight::semiBold, labelTracking) };
}

juce::Font readoutMeasureFont()
{
    return juce::Font{ labelFont(11.5f, Weight::semiBold, 0.5f) };
}
} // namespace

KnobCell::KnobCell(juce::RangedAudioParameter& parameter, int diameter)
    : knob(parameter, makeParameterInfo(parameter)), knobDiameter(diameter)
{
    readout.getDisplayText = [this] { return juce::String{ formatValue(knob.getInfo().format, knob.getValue()) }; };
    readout.getEditText = [this] { return editText(); };
    readout.onTextEntered = [this](const juce::String& typed) {
        if (const auto parsed = parseValue(knob.getInfo().format, typed.toStdString()))
            knob.setValue(*parsed);
        else
            readout.repaint();
    };
    readout.setTitle("Type a value for " + knob.getInfo().fullName);
    readout.setTooltip(readoutTooltip(knob.getInfo()));
    knob.onValueChange = [this] { readout.repaint(); };

    addAndMakeVisible(knob);
    addAndMakeVisible(readout);
}

juce::String KnobCell::editText() const
{
    const auto& format = knob.getInfo().format;
    if (format.isChoice())
        return juce::String{ formatValue(format, knob.getValue()) };

    // The bare number without trailing zeros: "-40", "1.6", "250".
    auto text = juce::String{ knob.getValue(), format.decimals };
    if (text.containsChar('.'))
        text = text.trimCharactersAtEnd("0").trimCharactersAtEnd(".");
    return text == "-0" ? juce::String{ "0" } : text;
}

int KnobCell::readoutWidth() const
{
    const auto& format = knob.getInfo().format;
    auto widest = 0.0f;
    if (format.isChoice())
        for (const auto& choice : format.choices)
            widest = juce::jmax(widest, juce::GlyphArrangement::getStringWidth(readoutMeasureFont(), juce::String{ choice }));
    else
        for (const auto v : { format.min, format.max })
            widest = juce::jmax(widest, juce::GlyphArrangement::getStringWidth(readoutMeasureFont(),
                                                                               juce::String{ formatValue(format, v) }));
    return juce::jlimit(readoutMinWidth, juce::jmax(readoutMinWidth, getWidth()), juce::roundToInt(std::ceil(widest)) + 10);
}

void KnobCell::paint(juce::Graphics& g)
{
    g.setColour(theme::colours::plateInk);
    g.setFont(cellLabelFont());
    g.drawText(knob.getInfo().shortLabel,
               getLocalBounds().removeFromTop(labelHeight).toFloat().translated(labelTracking * 0.5f, 0.0f),
               juce::Justification::centred, false);
}

void KnobCell::resized()
{
    auto area = getLocalBounds();
    area.removeFromTop(labelHeight + gap);
    knob.setBounds(area.removeFromTop(knobDiameter).withSizeKeepingCentre(knobDiameter, knobDiameter));
    area.removeFromTop(gap);

    readout.setBounds(area.removeFromTop(readoutHeight).withSizeKeepingCentre(readoutWidth(), readoutHeight));
}

} // namespace bokehwash::ui
