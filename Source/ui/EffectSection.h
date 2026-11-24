#pragma once

#include "ui/BlockSwitch.h"
#include "ui/KnobCell.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <memory>
#include <vector>

namespace bokehwash::ui
{

/** One block's column in the drawer's EFFECT GRAPHICS row: a header (plate tag, name, LED switch), a graph per
    pane, then two columns of knobs. The reverb -> delay block has two panes side by side. */
class EffectSection final : public juce::Component
{
public:
    struct Pane
    {
        juce::String heading; ///< printed over the pane's graph; empty for a single-pane block
        std::vector<const char*> parameterIds;
    };

    struct Spec
    {
        juce::String title;    ///< "COMPRESSOR", "REVERB -> DELAY"
        juce::String tag;      ///< boxed plate tag before the title ("MOD", "REV"), or empty
        juce::String blockName; ///< for the switch's accessible name and tooltip
        const char* onParameterId;
        int width;
        std::vector<Pane> panes;
    };

    EffectSection(juce::AudioProcessorValueTreeState& state, Spec spec);
    ~EffectSection() override;

    static constexpr int height = 340;

    /** Where pane `index`'s graph goes, in this section's coordinates. */
    [[nodiscard]] juce::Rectangle<int> getGraphArea(std::size_t index) const;

    /** Shows `graph` (owned by the caller) in pane `index`'s graph area, dimmed with the knobs when off. */
    void setGraph(std::size_t index, juce::Component& graph);

    /** False while the whole chain is bypassed or off: dimmed and the LED dark, as if the block were off. */
    void setChainActive(bool active);

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    void updateDimming();
    bool blockOn = true, chainActive = true;
    [[nodiscard]] juce::Rectangle<int> paneArea(std::size_t index) const;
    void setBlockOn(bool on);

    Spec spec;
    BlockSwitch blockSwitch;
    juce::Component content; ///< graphs and knobs: dimmed while the block is off
    std::vector<std::vector<std::unique_ptr<KnobCell>>> cells; ///< per pane
    std::vector<juce::Component*> graphs;                      ///< per pane, may be null
    std::unique_ptr<juce::ParameterAttachment> onAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EffectSection)
};

} // namespace bokehwash::ui
