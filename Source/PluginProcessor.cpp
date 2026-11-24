#include "PluginProcessor.h"

#include "Parameters.h"
#include "PluginEditor.h"

namespace bokehwash
{

namespace
{
std::atomic<float>* getRaw(juce::AudioProcessorValueTreeState& state, const char* id)
{
    auto* value = state.getRawParameterValue(id);
    jassert(value != nullptr);
    return value;
}

float load(const std::atomic<float>* value) noexcept
{
    return value->load(std::memory_order_relaxed);
}
} // namespace

BokehWashAudioProcessor::BokehWashAudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "BokehWashState", params::createParameterLayout())
{
    raw.inputLevel = getRaw(apvts, params::inputLevel);
    raw.compOn = getRaw(apvts, params::compOn);
    raw.compThreshold = getRaw(apvts, params::compThreshold);
    raw.compRatio = getRaw(apvts, params::compRatio);
    raw.compAttack = getRaw(apvts, params::compAttack);
    raw.compLevel = getRaw(apvts, params::compLevel);
    raw.eqOn = getRaw(apvts, params::eqOn);
    raw.eqLow = getRaw(apvts, params::eqLow);
    raw.eqMid = getRaw(apvts, params::eqMid);
    raw.eqMidFreq = getRaw(apvts, params::eqMidFreq);
    raw.eqHigh = getRaw(apvts, params::eqHigh);
    raw.symOn = getRaw(apvts, params::symOn);
    raw.symSpeed = getRaw(apvts, params::symSpeed);
    raw.symDepth = getRaw(apvts, params::symDepth);
    raw.symMix = getRaw(apvts, params::symMix);
    raw.revOn = getRaw(apvts, params::revOn);
    raw.delayLeft = getRaw(apvts, params::delayLeft);
    raw.delayRight = getRaw(apvts, params::delayRight);
    raw.delayFeedback = getRaw(apvts, params::delayFeedback);
    raw.delayMix = getRaw(apvts, params::delayMix);
    raw.reverbTime = getRaw(apvts, params::reverbTime);
    raw.reverbHf = getRaw(apvts, params::reverbHf);
    raw.reverbPreDelay = getRaw(apvts, params::reverbPreDelay);
    raw.reverbMix = getRaw(apvts, params::reverbMix);
    raw.order = getRaw(apvts, params::order);
    raw.output = getRaw(apvts, params::output);
    raw.hostBypass = getRaw(apvts, params::hostBypass);
    raw.panelBypass = getRaw(apvts, params::panelBypass);
    hostBypassParameter = apvts.getParameter(params::hostBypass);
    jassert(hostBypassParameter != nullptr);
}

void BokehWashAudioProcessor::prepareToPlay(double sampleRate, int /*samplesPerBlock*/)
{
    // All allocation happens here; processBlock() never allocates.
    chain.prepare(sampleRate);
    setLatencySamples(0);
}

void BokehWashAudioProcessor::releaseResources()
{
    chain.reset();
}

bool BokehWashAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();

    return out == juce::AudioChannelSet::stereo() &&
           (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
}

ChainSettings BokehWashAudioProcessor::readSettings() const noexcept
{
    ChainSettings s;
    s.inputDb = load(raw.inputLevel);

    s.compOn = load(raw.compOn) > 0.5f;
    s.compThresholdDb = load(raw.compThreshold);
    s.compRatio = static_cast<CompressorRatio>(juce::jlimit(0, 3, juce::roundToInt(load(raw.compRatio))));
    s.compAttackMs = load(raw.compAttack);
    s.compLevelDb = load(raw.compLevel);

    s.eqOn = load(raw.eqOn) > 0.5f;
    s.eqLowDb = load(raw.eqLow);
    s.eqMidDb = load(raw.eqMid);
    s.eqMidHz = load(raw.eqMidFreq);
    s.eqHighDb = load(raw.eqHigh);

    s.symOn = load(raw.symOn) > 0.5f;
    s.symSpeedHz = load(raw.symSpeed);
    s.symDepthPercent = load(raw.symDepth);
    s.symMixPercent = load(raw.symMix);

    s.revOn = load(raw.revOn) > 0.5f;
    s.delayLeftMs = load(raw.delayLeft);
    s.delayRightMs = load(raw.delayRight);
    s.delayFeedbackPercent = load(raw.delayFeedback);
    s.delayMixPercent = load(raw.delayMix);
    s.reverbTimeSeconds = load(raw.reverbTime);
    s.reverbHf = load(raw.reverbHf);
    s.reverbPreDelayMs = load(raw.reverbPreDelay);
    s.reverbMixPercent = load(raw.reverbMix);

    s.order = load(raw.order) > 0.5f ? BlockOrder::RevThenMod : BlockOrder::ModThenRev;
    s.outputDb = load(raw.output);

    s.bypass = load(raw.panelBypass) > 0.5f;
    s.powered = load(raw.hostBypass) < 0.5f;
    return s;
}

double BokehWashAudioProcessor::getTailLengthSeconds() const
{
    // Follows the current settings. VST3 has no "tail changed" notification, so hosts that
    // only query this on activation keep the value from that moment.
    return computeTailSeconds(readSettings());
}

bool BokehWashAudioProcessor::prepareChannels(juce::AudioBuffer<float>& buffer)
{
    const auto numSamples = buffer.getNumSamples();
    const auto numInputs = getTotalNumInputChannels();
    const auto numOutputs = getTotalNumOutputChannels();

    if (numOutputs < 2 || buffer.getNumChannels() < 2)
        return false;

    if (numInputs == 0)
    {
        buffer.clear();
        return false;
    }

    // Mono in -> stereo out: the Symphonic, delay and reverb build the stereo image.
    if (numInputs == 1)
        buffer.copyFrom(1, 0, buffer, 0, 0, numSamples);

    for (auto ch = 2; ch < numOutputs; ++ch)
        buffer.clear(ch, 0, numSamples);
    return true;
}

void BokehWashAudioProcessor::processBlockBypassed(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& /*midi*/)
{
    juce::ScopedNoDenormals noDenormals;
    // As POWER off: the chain fades to the input and rests, so un-bypassing restarts it from silence rather than
    // replaying the tails it held when the host bypassed it.
    process(buffer, false);
}

void BokehWashAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& /*midi*/)
{
    juce::ScopedNoDenormals noDenormals;
    process(buffer, true);
}

void BokehWashAudioProcessor::process(juce::AudioBuffer<float>& buffer, bool hostProcessing) noexcept
{
    if (!prepareChannels(buffer))
        return;
    const auto numSamples = buffer.getNumSamples();

    auto settings = readSettings();
    settings.powered = settings.powered && hostProcessing;
    // Input as the INPUT LEVEL knob drives the chain (the panel's PEAK / SIGNAL LEDs).
    const auto inputPeak = juce::jmax(buffer.getMagnitude(0, 0, numSamples), buffer.getMagnitude(1, 0, numSamples))
                           * juce::Decibels::decibelsToGain(settings.inputDb);

    chain.process(buffer.getWritePointer(0), buffer.getWritePointer(1), numSamples, settings);

    meters.push(inputPeak, buffer.getMagnitude(0, 0, numSamples), buffer.getMagnitude(1, 0, numSamples),
                chain.getGainReductionDb());
}

juce::AudioProcessorEditor* BokehWashAudioProcessor::createEditor()
{
    return new BokehWashAudioProcessorEditor(*this);
}

void BokehWashAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    if (const auto xml = apvts.copyState().createXml())
    {
        ui::writeUiSettings(*xml, uiSettings.get());
        program.write(*xml);
        copyXmlToBinary(*xml, destData);
    }
}

void BokehWashAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    const auto xml = getXmlFromBinary(data, sizeInBytes);
    if (xml == nullptr || !xml->hasTagName(apvts.state.getType()))
        return;

    // The UI settings live outside the APVTS tree; a state without them leaves the current UI as it is.
    if (const auto settings = ui::readUiSettings(*xml))
        uiSettings.restore(*settings);
    ui::removeUiSettings(*xml);
    program.readAndRemove(*xml);

    apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

} // namespace bokehwash

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new bokehwash::BokehWashAudioProcessor();
}
