#pragma once

#include <juce_graphics/juce_graphics.h>

#include <array>

/** Geometry and colours of the rack UI.
    Every size is in logical rack pixels at 100 %: the editor scales the whole rack with one transform. */
namespace bokehwash::ui::theme
{

inline constexpr int rackWidth = 1060;
inline constexpr int rackClosedHeight = 260;
inline constexpr int rackOpenHeight = 816;

inline const juce::Rectangle<int> panelBounds{ 10, 10, 1040, 214 };
inline const juce::Rectangle<int> handleBounds{ 0, 234, 1060, 26 };
// 536 tall: the drawer with its block diagram and effect graphics rows (10 px of case below it).
inline const juce::Rectangle<int> drawerBounds{ 10, 270, 1040, 536 };

/** Front panel sections, in panel coordinates. */
inline const juce::Rectangle<int> leftSection{ 0, 0, 330, 214 };
inline const juce::Rectangle<int> midSection{ 330, 0, 320, 214 };
inline const juce::Rectangle<int> rightSection{ 650, 0, 390, 214 };

inline constexpr float minScale = 0.5f;
inline constexpr float maxScale = 2.0f;
inline constexpr std::array<float, 4> scaleSteps{ 0.75f, 1.0f, 1.25f, 1.5f };
/** Two scales closer than this count as the same (a few pixels of window width). */
inline constexpr float scaleTolerance = 0.005f;

namespace colours
{
inline const juce::Colour background{ 0xff0c0d0f };
inline const juce::Colour ink{ 0xffe6e8eb };
inline const juce::Colour plateInk{ 0xffd5d7da };
inline const juce::Colour plateInkDim{ 0x4dd5d7da };
inline const juce::Colour focus{ 0xff8fdcff };
inline const juce::Colour wordmark{ 0xffd9dce0 };
inline const juce::Colour handleText{ 0xffc9ccd1 };
inline const juce::Colour sizeLabel{ 0xff8d9299 };
inline const juce::Colour pill{ 0xff16171a };
inline const juce::Colour pillText{ 0xffaeb3b9 };
inline const juce::Colour pillOn{ 0xffd5d7da };
inline const juce::Colour pillOnText{ 0xff1b1c1f };
} // namespace colours

} // namespace bokehwash::ui::theme
