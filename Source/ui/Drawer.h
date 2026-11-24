#pragma once

#include "dsp/MeterLevels.h"
#include "ui/BlockDiagram.h"
#include "ui/EffectGraphs.h"
#include "ui/EffectSection.h"
#include "ui/KnobCell.h"
#include "ui/OffShade.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <functional>
#include <memory>

namespace bokehwash::ui
{

/** The drawer below the panel: one charcoal plate printed like the original unit's top cover.
    BLOCK DIAGRAM holds the clickable diagram, the OUTPUT knob its out arrow points at and the output meter;
    EFFECT GRAPHICS holds one section per block (graph and knobs), with MOD and REV in the current chain order.
    They slide into place when the order changes. The rack's frame timer feeds the meters and repaints changed
    graphs through tick(). */
class Drawer final : public juce::Component
{
public:
    /** `sampleRate` reports the processor's current rate (the EQ graph follows the digital filters). */
    Drawer(juce::AudioProcessorValueTreeState& state, std::function<double()> sampleRate);
    ~Drawer() override;

    /** One UI frame, `seconds` after the previous one: shows this frame's levels (taken once by the rack, so
        other readers share them), repaints graphs whose parameters changed and scrolls the LFO waves. */
    void tick(const MeterLevels::Snapshot& levels, double seconds);

    /** POWER off shades the drawer and takes its clicks; BYPASS (or off) shows every block as off. */
    void setUnitState(bool powered, bool bypassed);

    void resized() override;

private:
    /** The plate, its grain and the printed headings, cached as an image (they never change), so a graph
        repainting at 30 Hz blits them instead of filling the gradient and the grain again. */
    class Backdrop final : public juce::Component
    {
    public:
        explicit Backdrop(const Drawer& d) : drawer(d)
        {
            setInterceptsMouseClicks(false, false);
            setAccessible(false);
            setBufferedToImage(true);
        }
        void paint(juce::Graphics& g) override { drawer.paintPlate(g); }

    private:
        const Drawer& drawer;
    };

    /** A printed rule between two blocks, centred in the 20 px gap. It belongs to the block on its right and
        moves with it. COMP always comes first, so every other block has one. */
    class Rule final : public juce::Component
    {
    public:
        Rule()
        {
            setInterceptsMouseClicks(false, false);
            setAccessible(false);
        }
        void paint(juce::Graphics& g) override;
    };

    /** Places the sections in chain order; `animate` slides them there (an order change while visible). */
    void layoutSections(bool animate);
    void paintPlate(juce::Graphics& g) const;

    std::function<double()> sampleRate;

    Backdrop backdrop{ *this };
    CompressorGraph compGraph;
    EqGraph eqGraph;
    SymphonicGraph symGraph;
    ReverbGraph revGraph;
    DelayGraph delayGraph;
    OutputMeter outputMeter;

    BlockDiagram diagram;
    EffectSection comp, eq, sym, rev;
    KnobCell output;
    Rule eqRule, symRule, revRule;
    std::unique_ptr<juce::ParameterAttachment> orderAttachment;
    bool revFirst = false;
    OffShade shade{ 6.0f };
    bool chainActive = true;

    float outputLeft = 0.0f, outputRight = 0.0f; ///< held peaks, falling back between hits

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Drawer)
};

} // namespace bokehwash::ui
