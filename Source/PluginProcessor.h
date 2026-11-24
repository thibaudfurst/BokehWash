#pragma once

#include "ProgramStore.h"
#include "dsp/BokehWashChain.h"
#include "dsp/MeterLevels.h"
#include "ui/UiState.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <atomic>

namespace bokehwash
{

class BokehWashAudioProcessor final : public juce::AudioProcessor
{
public:
    BokehWashAudioProcessor();
    ~BokehWashAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;

    void processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override;
    using AudioProcessor::processBlock;
    /** For hosts that bypass the plugin themselves: as POWER off, the chain fades to the input (a mono input on
        both outputs) and rests. */
    void processBlockBypassed(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override;
    using AudioProcessor::processBlockBypassed;

    /** POWER, inverted: the host's bypass switch drives the panel's power. */
    juce::AudioProcessorParameter* getBypassParameter() const override { return hostBypassParameter; }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override;

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Bokeh Wash"; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    [[nodiscard]] juce::AudioProcessorValueTreeState& getValueTreeState() noexcept { return apvts; }
    [[nodiscard]] ui::UiSettingsStore& getUiSettings() noexcept { return uiSettings; }
    /** Levels for the UI's LEDs and meters, pushed once per block. */
    [[nodiscard]] MeterLevels& getMeterLevels() noexcept { return meters; }
    /** The panel's STORE / RECALL memory. */
    [[nodiscard]] ProgramStore& getProgramStore() noexcept { return program; }

private:
    struct RawParameters
    {
        std::atomic<float>* inputLevel = nullptr;
        std::atomic<float>* compOn = nullptr;
        std::atomic<float>* compThreshold = nullptr;
        std::atomic<float>* compRatio = nullptr;
        std::atomic<float>* compAttack = nullptr;
        std::atomic<float>* compLevel = nullptr;
        std::atomic<float>* eqOn = nullptr;
        std::atomic<float>* eqLow = nullptr;
        std::atomic<float>* eqMid = nullptr;
        std::atomic<float>* eqMidFreq = nullptr;
        std::atomic<float>* eqHigh = nullptr;
        std::atomic<float>* symOn = nullptr;
        std::atomic<float>* symSpeed = nullptr;
        std::atomic<float>* symDepth = nullptr;
        std::atomic<float>* symMix = nullptr;
        std::atomic<float>* revOn = nullptr;
        std::atomic<float>* delayLeft = nullptr;
        std::atomic<float>* delayRight = nullptr;
        std::atomic<float>* delayFeedback = nullptr;
        std::atomic<float>* delayMix = nullptr;
        std::atomic<float>* reverbTime = nullptr;
        std::atomic<float>* reverbHf = nullptr;
        std::atomic<float>* reverbPreDelay = nullptr;
        std::atomic<float>* reverbMix = nullptr;
        std::atomic<float>* order = nullptr;
        std::atomic<float>* output = nullptr;
        std::atomic<float>* hostBypass = nullptr;
        std::atomic<float>* panelBypass = nullptr;
    };

    /** Mono in -> stereo out, extra outputs cleared. False when there is nothing to process. */
    bool prepareChannels(juce::AudioBuffer<float>& buffer);
    /** Both process callbacks: `hostProcessing` false (the host's own bypass) runs the chain as POWER off. */
    void process(juce::AudioBuffer<float>& buffer, bool hostProcessing) noexcept;

    [[nodiscard]] ChainSettings readSettings() const noexcept;

    juce::AudioProcessorValueTreeState apvts;
    ui::UiSettingsStore uiSettings;
    ProgramStore program{ apvts };
    RawParameters raw;
    juce::AudioProcessorParameter* hostBypassParameter = nullptr;
    BokehWashChain chain;
    MeterLevels meters;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BokehWashAudioProcessor)
};

} // namespace bokehwash
