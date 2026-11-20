#pragma once

#include "dsp/BokehWashChain.h"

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
    };

    [[nodiscard]] ChainSettings readSettings() const noexcept;

    juce::AudioProcessorValueTreeState apvts;
    RawParameters raw;
    BokehWashChain chain;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BokehWashAudioProcessor)
};

} // namespace bokehwash
