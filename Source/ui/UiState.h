#pragma once

#include <juce_data_structures/juce_data_structures.h>

#include <optional>

namespace bokehwash::ui
{

/** Per-instance UI settings. They are not parameters: the processor saves them as a "UI" child of its state
    XML, so the host stores them with the project but never automates them. */
struct UiSettings
{
    bool drawerOpen = false;
    float scale = 1.0f;
    bool greenDisplay = false; ///< the LCD's style: backlit yellow-green (false) or green on black
};

/** Reads the "UI" child of a saved state, if there is one. */
[[nodiscard]] std::optional<UiSettings> readUiSettings(const juce::XmlElement& stateXml);

/** Removes any "UI" child from a saved state (so it does not end up in the APVTS tree). */
void removeUiSettings(juce::XmlElement& stateXml);

/** Adds the "UI" child to a state about to be saved. */
void writeUiSettings(juce::XmlElement& stateXml, const UiSettings& settings);

/** The processor's copy of the UI settings, safe to read and write from any thread.
    The editor writes it as the user changes the UI; a state load restores it and tells the open editor
    (asynchronously, on the message thread) through the ChangeBroadcaster. */
class UiSettingsStore final : public juce::ChangeBroadcaster
{
public:
    [[nodiscard]] UiSettings get() const;

    /** Stores the editor's own change; nobody is notified. */
    void set(const UiSettings& newSettings);

    /** Replaces the settings from a loaded state and notifies the open editor. */
    void restore(const UiSettings& newSettings);

private:
    mutable juce::CriticalSection lock;
    UiSettings settings;
};

} // namespace bokehwash::ui
