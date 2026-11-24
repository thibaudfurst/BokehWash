#include "ui/ParameterInfo.h"

#include "Parameters.h"

#include <string_view>

namespace bokehwash::ui
{

namespace
{
struct Printed
{
    std::string_view id;
    const char* label;
    bool plusSign;
    bool bipolar;
};

// Labels as printed in the drawer. Gains that can go either way carry a "+".
constexpr Printed printed[]{
    { params::compThreshold, "THRESHOLD", false, false },
    { params::compRatio, "RATIO", false, false },
    { params::compAttack, "ATTACK", false, false },
    { params::compLevel, "LEVEL", true, false },
    { params::eqLow, "LOW", true, true },
    { params::eqMid, "MID", true, true },
    { params::eqMidFreq, "MID FREQ", false, false },
    { params::eqHigh, "HIGH", true, true },
    { params::symSpeed, "SPEED", false, false },
    { params::symDepth, "DEPTH", false, false },
    { params::symMix, "MIX", false, false },
    { params::delayLeft, "LEFT", false, false },
    { params::delayRight, "RIGHT", false, false },
    { params::delayFeedback, "FEEDBACK", false, false },
    { params::delayMix, "MIX", false, false },
    { params::reverbTime, "TIME", false, false },
    { params::reverbHf, "HF", false, false },
    { params::reverbPreDelay, "PRE-DELAY", false, false },
    { params::reverbMix, "MIX", false, false },
    { params::inputLevel, "INPUT", true, false },
    { params::order, "ORDER", false, false },
    { params::output, "OUTPUT", true, false },
};

const Printed* findPrinted(const juce::String& id)
{
    for (const auto& p : printed)
        if (id == juce::String{ p.id.data(), p.id.size() })
            return &p;
    return nullptr;
}

juce::String text(const ValueFormat& format, double value, bool longForm)
{
    return juce::String{ formatValue(format, value, longForm) };
}

juce::String choiceList(const ValueFormat& format)
{
    juce::StringArray names;
    for (const auto& c : format.choices)
        names.add(juce::String{ c });
    return names.joinIntoString(" / ");
}

/** The typing hint for a numeric readout, with an example that fits its unit. */
juce::String unitHint(const ValueFormat& format)
{
    if (format.unit == "Hz")
        return "Units optional, e.g. 1.2k for 1200 Hz";
    if (format.unit == "ms")
        return "Units optional, e.g. 0.5s for 500 ms";
    if (format.unit == "s")
        return "Units optional, e.g. 800ms for 0.8 s";
    if (format.unit.empty())
        return "A number from " + text(format, format.min, false) + " to " + text(format, format.max, false);

    // Any other unit: a number inside the range, with and without the unit.
    auto unitless = format;
    unitless.unit.clear();
    const auto bare = text(unitless, format.min + (format.max - format.min) * 0.25, false);
    return "Units optional, e.g. " + bare + " or " + bare + " " + juce::String{ format.unit };
}
} // namespace

ParameterInfo makeParameterInfo(const juce::RangedAudioParameter& parameter)
{
    ParameterInfo info;
    info.fullName = parameter.getName(64);

    const auto* p = findPrinted(parameter.getParameterID());
    jassert(p != nullptr); // every drawer parameter needs a printed label
    info.shortLabel = p != nullptr ? juce::String{ p->label } : info.fullName.toUpperCase();
    info.bipolar = p != nullptr && p->bipolar;

    const auto& range = parameter.getNormalisableRange();
    auto& format = info.format;
    format.min = range.start;
    format.max = range.end;

    if (const auto* choice = dynamic_cast<const juce::AudioParameterChoice*>(&parameter))
    {
        for (const auto& name : choice->choices)
            format.choices.push_back(name.toStdString());
        format.decimals = 0;
    }
    else
    {
        format.decimals = decimalsForStep(range.interval > 0.0f ? range.interval : 0.01);
        format.unit = parameter.getLabel().toStdString();
        format.showPlusSign = p != nullptr && p->plusSign;
    }

    return info;
}

juce::String knobTooltip(const juce::RangedAudioParameter& parameter, const ParameterInfo& info)
{
    const auto& f = info.format;
    const auto defaultValue = static_cast<double>(parameter.convertFrom0to1(parameter.getDefaultValue()));

    const auto range = f.isChoice() ? choiceList(f) : text(f, f.min, true) + " to " + text(f, f.max, true);

    return info.fullName + "\n" + range + ", default " + text(f, defaultValue, true)
           + "\nDrag (Shift = fine), wheel, arrows; double-click resets";
}

juce::String readoutTooltip(const ParameterInfo& info)
{
    const auto hint = info.format.isChoice() ? choiceList(info.format) : unitHint(info.format);
    return "Type a value\n" + hint + "\nEnter sets it, Esc cancels";
}

} // namespace bokehwash::ui
