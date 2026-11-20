#include "PluginEditor.h"

#include "Parameters.h"
#include "PluginProcessor.h"

namespace bokehwash
{

namespace
{
constexpr int titleHeight = 36;
constexpr int rowHeight = 112;
constexpr int rowTitleWidth = 90;
constexpr int controlWidth = 92;
constexpr int margin = 10;
constexpr int maxControlsPerRow = 5;
} // namespace

BokehWashAudioProcessorEditor::BokehWashAudioProcessorEditor(BokehWashAudioProcessor& p)
    : AudioProcessorEditor(&p), state(p.getValueTreeState())
{
    addRow("COMP", params::compOn,
           { params::compThreshold, params::compRatio, params::compAttack, params::compLevel });
    addRow("EQ", params::eqOn, { params::eqLow, params::eqMid, params::eqMidFreq, params::eqHigh });
    addRow("SYM", params::symOn, { params::symSpeed, params::symDepth, params::symMix });
    // One switch for both rows: the original hardware unit treats Reverb -> Delay as a single block.
    addRow("REV > DLY", params::revOn,
           { params::reverbTime, params::reverbHf, params::reverbPreDelay, params::reverbMix });
    addRow("  > DELAY", nullptr,
           { params::delayLeft, params::delayRight, params::delayFeedback, params::delayMix });
    addRow("GLOBAL", nullptr, { params::inputLevel, params::order, params::output });

    const auto width = margin * 2 + rowTitleWidth + maxControlsPerRow * controlWidth;
    const auto height = titleHeight + static_cast<int>(rows.size()) * rowHeight + margin;
    setResizable(true, true);
    setResizeLimits(width, height, width * 2, height * 2);
    setSize(width, height);
}

BokehWashAudioProcessorEditor::Control BokehWashAudioProcessorEditor::makeControl(const char* parameterId)
{
    Control control;
    auto* parameter = state.getParameter(parameterId);
    jassert(parameter != nullptr);

    control.label = std::make_unique<juce::Label>(juce::String{}, parameter->getName(32));
    control.label->setJustificationType(juce::Justification::centred);
    control.label->setFont(juce::FontOptions{ 12.0f });
    addAndMakeVisible(*control.label);

    if (dynamic_cast<juce::AudioParameterChoice*>(parameter) != nullptr)
    {
        control.combo = std::make_unique<juce::ComboBox>();
        control.combo->addItemList(parameter->getAllValueStrings(), 1);
        addAndMakeVisible(*control.combo);
        control.comboAttachment = std::make_unique<ComboAttachment>(state, parameterId, *control.combo);
    }
    else
    {
        control.slider = std::make_unique<juce::Slider>(juce::Slider::RotaryHorizontalVerticalDrag,
                                                        juce::Slider::TextBoxBelow);
        control.slider->setTextBoxStyle(juce::Slider::TextBoxBelow, false, controlWidth - 8, 18);
        addAndMakeVisible(*control.slider);
        control.sliderAttachment = std::make_unique<SliderAttachment>(state, parameterId, *control.slider);
    }

    return control;
}

void BokehWashAudioProcessorEditor::addRow(const juce::String& title, const char* toggleId,
                                           std::initializer_list<const char*> controlIds)
{
    Row row;
    row.title = title;

    if (toggleId != nullptr)
    {
        row.toggle = std::make_unique<juce::ToggleButton>("On");
        addAndMakeVisible(*row.toggle);
        row.toggleAttachment = std::make_unique<ButtonAttachment>(state, toggleId, *row.toggle);
    }

    for (const auto* id : controlIds)
        row.controls.push_back(makeControl(id));

    rows.push_back(std::move(row));
}

void BokehWashAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour{ 0xff1d1f22 });

    auto bounds = getLocalBounds().reduced(margin, 0);
    g.setColour(juce::Colours::white);
    g.setFont(juce::FontOptions{ 20.0f, juce::Font::bold });
    g.drawText("BOKEH WASH", bounds.removeFromTop(titleHeight), juce::Justification::centredLeft);

    const auto scaledRowHeight = (getHeight() - titleHeight - margin) / static_cast<int>(rows.size());
    g.setFont(juce::FontOptions{ 14.0f, juce::Font::bold });

    for (const auto& row : rows)
    {
        auto rowBounds = bounds.removeFromTop(scaledRowHeight);
        g.setColour(juce::Colour{ 0xff2a2d31 });
        g.fillRoundedRectangle(rowBounds.reduced(0, 3).toFloat(), 6.0f);
        g.setColour(juce::Colours::lightgrey);
        g.drawText(row.title, rowBounds.removeFromLeft(rowTitleWidth).reduced(8, 10).removeFromTop(20),
                   juce::Justification::centredLeft);
    }
}

void BokehWashAudioProcessorEditor::resized()
{
    auto bounds = getLocalBounds().reduced(margin, 0);
    bounds.removeFromTop(titleHeight);

    const auto scaledRowHeight = (getHeight() - titleHeight - margin) / static_cast<int>(rows.size());
    const auto scaledControlWidth = (bounds.getWidth() - rowTitleWidth) / maxControlsPerRow;

    for (auto& row : rows)
    {
        auto rowBounds = bounds.removeFromTop(scaledRowHeight).reduced(0, 6);
        auto titleArea = rowBounds.removeFromLeft(rowTitleWidth);

        if (row.toggle != nullptr)
            row.toggle->setBounds(titleArea.reduced(6, 0).withTrimmedTop(32).withHeight(24));

        for (auto& control : row.controls)
        {
            auto area = rowBounds.removeFromLeft(scaledControlWidth).reduced(4, 0);
            control.label->setBounds(area.removeFromTop(16));

            if (control.slider != nullptr)
                control.slider->setBounds(area);
            else if (control.combo != nullptr)
                control.combo->setBounds(area.withSizeKeepingCentre(area.getWidth(), 24));
        }
    }
}

} // namespace bokehwash
