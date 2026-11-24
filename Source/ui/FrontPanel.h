#pragma once

#include "ProgramStore.h"
#include "dsp/MeterLevels.h"
#include "ui/AboutPanel.h"
#include "ui/OffShade.h"
#include "ui/PanelController.h"
#include "ui/PanelWidgets.h"
#include "ui/RackKnob.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <atomic>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace bokehwash::ui
{

/** The always-visible front panel, after the original unit: POWER and the input jack, the big INPUT LEVEL knob
    with PEAK / SIGNAL, the LCD between its grilles, and the effect and menu keys with their LEDs. The keys run
    panel::Controller; the rack's frame timer drives the LEDs and the LCD through tick(). A click on the wordmark
    lays the About panel over it. */
class FrontPanel final : public juce::Component
{
public:
    FrontPanel(juce::AudioProcessorValueTreeState& state, ProgramStore& program);
    ~FrontPanel() override;

    /** The LCD's style changed from the panel (a click on it, or UTILITY > DISPLAY). */
    std::function<void(bool green)> onDisplayStyleChanged;
    void setGreenDisplay(bool green);

    /** One frame: POWER from the host, input LEDs from the levels, readouts for controls moved elsewhere, the LCD
        and the LEDs. */
    void tick(const MeterLevels::Snapshot& levels, double seconds);

    /** POWER is on (the host's bypass is off). */
    [[nodiscard]] bool isPowered() const;
    /** The panel's BYPASS compare is on. */
    [[nodiscard]] bool isBypassed() const;

    void resized() override;

private:
    class Artwork;
    class Lights;
    class Host;
    class TouchWatcher;
    class PowerSwitch;
    class LogoButton;

    void pressed(panel::Key key, const PanelKey& button);
    void refresh();
    /** Follows POWER, wherever it was switched: the controller, the switch, the shade, the input LEDs. */
    void syncPower();
    void setAboutOpen(bool open);

    juce::AudioProcessorValueTreeState& state;
    std::unique_ptr<Host> host;
    std::unique_ptr<TouchWatcher> touches;
    panel::Controller controller;

    std::unique_ptr<Artwork> artwork;
    std::unique_ptr<Lights> lights;
    LcdDisplay lcd;
    RackKnob inputKnob;
    std::vector<std::pair<panel::Key, std::unique_ptr<PanelKey>>> keys;
    OffShade shade{ 6.0f };
    std::unique_ptr<PowerSwitch> powerSwitch;
    std::unique_ptr<LogoButton> logo;
    AboutPanel about;
    bool powered = true;

    bool greenDisplay = false;
    float inputLevel = 0.0f; ///< held input peak (linear), falling back between hits
    double peakHold = 0.0;   ///< seconds the PEAK LED stays lit
    double pulsePhase = 0.0;
    std::optional<bool> modRevKeysRevFirst; ///< the order the 4th / 5th keys' names and tooltips were set for

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(FrontPanel)
};

} // namespace bokehwash::ui
