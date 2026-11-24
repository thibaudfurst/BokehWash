#include "ProgramStore.h"

#include "Parameters.h"

#include <cmath>

namespace bokehwash
{

namespace
{
const juce::Identifier storedType{ "STORED" };
constexpr float sameValueTolerance = 1.0e-5f;

void setAsGesture(juce::RangedAudioParameter& parameter, float normalised)
{
    if (std::abs(parameter.getValue() - normalised) <= sameValueTolerance)
        return;
    parameter.beginChangeGesture();
    parameter.setValueNotifyingHost(normalised);
    parameter.endChangeGesture();
}
} // namespace

ProgramStore::ProgramStore(juce::AudioProcessorValueTreeState& s) : programParameters(collectParameters(s)) {}

juce::Array<juce::RangedAudioParameter*> ProgramStore::collectParameters(juce::AudioProcessorValueTreeState& state)
{
    juce::Array<juce::RangedAudioParameter*> result;
    // INPUT LEVEL is an analogue pot on the unit, outside its programs, and POWER / BYPASS are switches, not
    // settings: STORE, RECALL, the factory reset and the edited dot skip them.
    for (auto* p : state.processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(p))
        {
            const auto id = ranged->getParameterID();
            if (id != params::inputLevel && id != params::hostBypass && id != params::panelBypass)
                result.add(ranged);
        }
    return result;
}

std::optional<ProgramStore::Values> ProgramStore::stored() const
{
    const juce::ScopedLock scope{ lock };
    return memory;
}

float ProgramStore::baselineFor(int index, const std::optional<Values>& values) const
{
    return values ? (*values)[static_cast<std::size_t>(index)] : programParameters.getUnchecked(index)->getDefaultValue();
}

void ProgramStore::store()
{
    Values values;
    values.reserve(static_cast<std::size_t>(programParameters.size()));
    for (auto* p : programParameters)
        values.push_back(p->getValue());
    const juce::ScopedLock scope{ lock };
    memory = std::move(values);
}

void ProgramStore::recall()
{
    const auto values = stored();
    for (auto i = 0; i < programParameters.size(); ++i)
        setAsGesture(*programParameters.getUnchecked(i), baselineFor(i, values));
}

void ProgramStore::resetToFactory()
{
    {
        const juce::ScopedLock scope{ lock };
        memory.reset();
    }
    for (auto* p : programParameters)
        setAsGesture(*p, p->getDefaultValue());
}

bool ProgramStore::isEdited() const
{
    // Runs every UI frame: compares in place, without copying the memory.
    const juce::ScopedLock scope{ lock };
    for (auto i = 0; i < programParameters.size(); ++i)
        if (std::abs(programParameters.getUnchecked(i)->getValue() - baselineFor(i, memory)) > sameValueTolerance)
            return true;
    return false;
}

void ProgramStore::write(juce::XmlElement& stateXml) const
{
    const auto values = stored();
    if (!values)
        return;
    // Plain values, so a saved state stays readable and survives a range change.
    auto* child = stateXml.createNewChildElement(storedType);
    for (auto i = 0; i < programParameters.size(); ++i)
    {
        const auto* p = programParameters.getUnchecked(i);
        child->setAttribute(p->getParameterID(),
                            static_cast<double>(p->convertFrom0to1((*values)[static_cast<std::size_t>(i)])));
    }
}

void ProgramStore::readAndRemove(juce::XmlElement& stateXml)
{
    std::optional<Values> values;
    if (const auto* child = stateXml.getChildByName(storedType))
    {
        // A parameter the saved state doesn't have (added in a later version) keeps its default.
        values.emplace();
        values->reserve(static_cast<std::size_t>(programParameters.size()));
        for (auto* p : programParameters)
            values->push_back(child->hasAttribute(p->getParameterID())
                                  ? p->convertTo0to1(static_cast<float>(child->getDoubleAttribute(p->getParameterID())))
                                  : p->getDefaultValue());
    }
    while (auto* child = stateXml.getChildByName(storedType))
        stateXml.removeChildElement(child, true);

    const juce::ScopedLock scope{ lock };
    memory = std::move(values);
}

} // namespace bokehwash
