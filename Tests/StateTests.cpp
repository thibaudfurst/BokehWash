// The plugin state that lives outside the APVTS tree: the panel's STORE / RECALL memory and the UI settings.
// These link JUCE (unlike the other tests), so they build into their own executable.

#include "Parameters.h"
#include "ProgramStore.h"
#include "ui/Theme.h"
#include "ui/UiState.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <juce_audio_processors/juce_audio_processors.h>

#include <limits>
#include <memory>

using bokehwash::ProgramStore;
namespace params = bokehwash::params;
namespace ui = bokehwash::ui;

namespace
{
/** Just enough of a processor to own the real parameter layout. */
class StateProcessor final : public juce::AudioProcessor
{
public:
    StateProcessor() : state(*this, nullptr, "PARAMETERS", params::createParameterLayout()) {}

    const juce::String getName() const override { return "StateProcessor"; }
    void prepareToPlay(double, int) override {}
    void releaseResources() override {}
    using juce::AudioProcessor::processBlock;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}
    double getTailLengthSeconds() const override { return 0.0; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    bool hasEditor() const override { return false; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override {}
    void setStateInformation(const void*, int) override {}

    juce::AudioProcessorValueTreeState state;
};

/** The APVTS starts a timer, which wants a message manager. */
struct Fixture
{
    juce::ScopedJuceInitialiser_GUI juce;
    std::unique_ptr<StateProcessor> processor = std::make_unique<StateProcessor>();
    ProgramStore store{ processor->state };

    juce::RangedAudioParameter& parameter(const char* id) const { return *processor->state.getParameter(id); }
    float plain(const char* id) const { return processor->state.getRawParameterValue(id)->load(); }
    void set(const char* id, float plainValue) const
    {
        auto& p = parameter(id);
        p.setValueNotifyingHost(p.convertTo0to1(plainValue));
    }
};
} // namespace

TEST_CASE("ProgramStore: edited against the factory values, then against the stored program", "[state][program]")
{
    Fixture f;
    CHECK_FALSE(f.store.isEdited());

    f.set(params::eqLow, 6.0f);
    CHECK(f.store.isEdited());

    f.store.store();
    CHECK_FALSE(f.store.isEdited());

    f.set(params::eqLow, -3.0f);
    CHECK(f.store.isEdited());

    f.store.recall();
    CHECK_FALSE(f.store.isEdited());
    CHECK(f.plain(params::eqLow) == Catch::Approx(6.0f));
}

TEST_CASE("ProgramStore: INPUT LEVEL, POWER and BYPASS are outside the program", "[state][program]")
{
    Fixture f;
    f.set(params::inputLevel, -12.0f);
    f.set(params::hostBypass, 1.0f);
    f.set(params::panelBypass, 1.0f);
    CHECK_FALSE(f.store.isEdited());

    f.store.store();
    f.set(params::inputLevel, 0.0f);
    f.store.recall();
    // Left alone. JUCE snaps to the 0.1 dB grid from -24 dB in float, so 0 dB can come back a few
    // 1e-7 off (it does with Apple Clang), and Approx's relative epsilon has no slack at zero.
    CHECK(f.plain(params::inputLevel) == Catch::Approx(0.0f).margin(1e-4));
}

TEST_CASE("ProgramStore: recall with nothing stored goes back to the factory values", "[state][program]")
{
    Fixture f;
    f.set(params::delayFeedback, 80.0f);
    f.store.recall();
    CHECK(f.parameter(params::delayFeedback).getValue()
          == Catch::Approx(f.parameter(params::delayFeedback).getDefaultValue()));
}

TEST_CASE("ProgramStore: the factory reset clears the memory too", "[state][program]")
{
    Fixture f;
    f.set(params::eqLow, 6.0f);
    f.store.store();
    f.store.resetToFactory();

    CHECK_FALSE(f.store.isEdited());
    CHECK(f.parameter(params::eqLow).getValue() == Catch::Approx(f.parameter(params::eqLow).getDefaultValue()));

    juce::XmlElement xml{ "STATE" };
    f.store.write(xml);
    CHECK(xml.getNumChildElements() == 0); // nothing stored any more
}

TEST_CASE("ProgramStore: the STORED child round-trips through the state XML", "[state][program]")
{
    juce::XmlElement xml{ "STATE" };
    {
        Fixture f;
        f.set(params::eqLow, 6.0f);
        f.set(params::order, 0.0f);
        f.store.store();
        f.store.write(xml);
    }

    const auto* child = xml.getChildByName("STORED");
    REQUIRE(child != nullptr);
    CHECK(child->getDoubleAttribute(params::eqLow) == Catch::Approx(6.0)); // plain values, readable
    CHECK_FALSE(child->hasAttribute(params::inputLevel));

    Fixture f;
    f.store.readAndRemove(xml);
    CHECK(xml.getChildByName("STORED") == nullptr); // kept out of the APVTS tree
    CHECK(f.store.isEdited()); // the parameters are still at factory, the memory is not

    f.store.recall();
    CHECK(f.plain(params::eqLow) == Catch::Approx(6.0f));
    CHECK(f.plain(params::order) == Catch::Approx(0.0f));
    CHECK_FALSE(f.store.isEdited());
}

TEST_CASE("ProgramStore: a saved program missing a parameter keeps its default", "[state][program]")
{
    Fixture f;
    juce::XmlElement xml{ "STATE" };
    xml.createNewChildElement("STORED")->setAttribute(params::eqLow, 6.0);

    f.store.readAndRemove(xml);
    f.set(params::eqHigh, 9.0f);
    f.store.recall();
    CHECK(f.plain(params::eqLow) == Catch::Approx(6.0f));
    CHECK(f.parameter(params::eqHigh).getValue() == Catch::Approx(f.parameter(params::eqHigh).getDefaultValue()));
}

TEST_CASE("ProgramStore: a state without STORED empties the memory", "[state][program]")
{
    Fixture f;
    f.set(params::eqLow, 6.0f);
    f.store.store();

    juce::XmlElement xml{ "STATE" };
    f.store.readAndRemove(xml);
    CHECK(f.store.isEdited()); // compared with the factory values again
}

TEST_CASE("UiState: settings round-trip through the state XML", "[state][ui]")
{
    juce::XmlElement xml{ "STATE" };
    CHECK_FALSE(ui::readUiSettings(xml).has_value());

    ui::UiSettings settings;
    settings.drawerOpen = true;
    settings.scale = 1.25f;
    settings.greenDisplay = true;
    ui::writeUiSettings(xml, settings);
    ui::writeUiSettings(xml, settings); // replaces, never adds a second child
    CHECK(xml.getNumChildElements() == 1);

    const auto read = ui::readUiSettings(xml);
    REQUIRE(read.has_value());
    CHECK(read->drawerOpen);
    CHECK(read->scale == Catch::Approx(1.25f));
    CHECK(read->greenDisplay);

    ui::removeUiSettings(xml);
    CHECK_FALSE(ui::readUiSettings(xml).has_value());
    CHECK(xml.getNumChildElements() == 0);
}

TEST_CASE("UiState: a bad scale is clamped or replaced", "[state][ui]")
{
    const auto readScale = [](double scale)
    {
        juce::XmlElement xml{ "STATE" };
        xml.createNewChildElement("UI")->setAttribute("scale", scale);
        return ui::readUiSettings(xml)->scale;
    };

    CHECK(readScale(100.0) == Catch::Approx(ui::theme::maxScale));
    CHECK(readScale(0.01) == Catch::Approx(ui::theme::minScale));
    CHECK(readScale(std::numeric_limits<double>::quiet_NaN()) == Catch::Approx(1.0f));
}

TEST_CASE("UiState: missing attributes keep their defaults", "[state][ui]")
{
    juce::XmlElement xml{ "STATE" };
    xml.createNewChildElement("UI");
    const auto read = ui::readUiSettings(xml);
    REQUIRE(read.has_value());
    CHECK_FALSE(read->drawerOpen);
    CHECK(read->scale == Catch::Approx(1.0f));
    CHECK_FALSE(read->greenDisplay);
}

TEST_CASE("UiState: the store hands back what it was given", "[state][ui]")
{
    ui::UiSettingsStore store;
    ui::UiSettings settings;
    settings.scale = 0.75f;
    settings.drawerOpen = true;
    store.set(settings);
    CHECK(store.get().scale == Catch::Approx(0.75f));
    CHECK(store.get().drawerOpen);
}
