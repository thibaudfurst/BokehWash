#pragma once

#include <juce_graphics/juce_graphics.h>

#include <initializer_list>
#include <memory>
#include <utility>

/** Painting helpers shared by the rack's mouldings and printed plates. */
namespace bokehwash::ui::surfaces
{

using Stops = std::initializer_list<std::pair<double, juce::Colour>>;

/** What the helpers build once and reuse: the grain texture and the blurred shadow masks (a box blur per
    shadow on every paint is what made repaints slow). Message thread only. The helpers reach it through
    juce::SharedResourcePointer, so something long-lived must hold one too (the editor's look-and-feel does),
    otherwise it would be rebuilt on each call. */
class PaintCache
{
public:
    PaintCache();
    ~PaintCache();

    struct Impl;
    std::unique_ptr<Impl> impl;

    JUCE_DECLARE_NON_COPYABLE(PaintCache)
};

/** A top-to-bottom gradient across `area`, with stops given as (proportion, colour). */
[[nodiscard]] juce::ColourGradient vertical(juce::Rectangle<float> area, Stops stops);

/** A left-to-right gradient across `area`. */
[[nodiscard]] juce::ColourGradient horizontal(juce::Rectangle<float> area, Stops stops);

/** The faint plastic grain laid over the plates (a tiled noise texture). */
void fillGrain(juce::Graphics& g, const juce::Path& area, float opacity = 0.07f);

/** CSS `box-shadow: inset`: a blurred shadow cast inside `shape` from its edges. */
void drawInnerShadow(juce::Graphics& g, const juce::Path& shape, juce::Colour colour, int blurRadius,
                     juce::Point<int> offset);

/** CSS `box-shadow` (outer): a blurred copy of `shape` drawn behind it. */
void drawOuterShadow(juce::Graphics& g, const juce::Path& shape, juce::Colour colour, int blurRadius,
                     juce::Point<int> offset);

/** A moulded speaker-style grille of fine vertical ribs, shaded darker towards the edge away from the
    LCD (`litFromBelow` for the grille above the glass, false for the one below it). */
void drawGrille(juce::Graphics& g, juce::Rectangle<float> area, bool litFromBelow);

} // namespace bokehwash::ui::surfaces
