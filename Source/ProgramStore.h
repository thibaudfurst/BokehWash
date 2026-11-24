#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <optional>
#include <vector>

namespace bokehwash
{

/** The panel's single memory: STORE keeps the current values of every parameter but INPUT LEVEL (an analogue pot
    on the unit, outside its programs) and POWER / BYPASS, RECALL brings them back, and
    the LCD's decimal point shows when the current values differ from them (from the factory values while
    nothing is stored). Saved with the plugin state as a "STORED" child of the state XML, outside the APVTS tree,
    so hosts never see it as parameters.

    Message thread for everything that touches parameters; the saved copy is locked, so getStateInformation may
    read it from any thread. */
class ProgramStore
{
public:
    explicit ProgramStore(juce::AudioProcessorValueTreeState& state);

    void store();
    /** Sets every parameter to the stored value (the factory value while nothing is stored), as host gestures. */
    void recall();
    /** Every parameter back to its factory value, and the memory cleared. */
    void resetToFactory();
    [[nodiscard]] bool isEdited() const;

    /** Adds the "STORED" child to a state about to be saved (nothing when the memory is empty). */
    void write(juce::XmlElement& stateXml) const;
    /** Reads the "STORED" child of a loaded state (an empty memory without one) and removes it from the XML. */
    void readAndRemove(juce::XmlElement& stateXml);

private:
    /** Normalised values, one per entry of programParameters and in the same order (the IDs only matter in the
        saved XML). */
    using Values = std::vector<float>;

    [[nodiscard]] std::optional<Values> stored() const;
    /** What parameter `index` is compared with and recalled to: its stored value, or its default. */
    [[nodiscard]] float baselineFor(int index, const std::optional<Values>& values) const;
    /** The parameters the memory covers; the layout is fixed once the APVTS exists, so this is built once. */
    [[nodiscard]] static juce::Array<juce::RangedAudioParameter*> collectParameters(
        juce::AudioProcessorValueTreeState& state);

    const juce::Array<juce::RangedAudioParameter*> programParameters;
    mutable juce::CriticalSection lock;
    std::optional<Values> memory;
};

} // namespace bokehwash
