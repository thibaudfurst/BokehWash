#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <functional>
#include <memory>

namespace bokehwash::ui
{

/** The moulded lip under the panel that opens and closes the drawer. It never moves: closed it is the bottom
    edge of the case, open the drawer slides out below it. Its toggle state is the drawer's open state. */
class DrawerHandle final : public juce::Button
{
public:
    DrawerHandle();

    void paintButton(juce::Graphics& g, bool isMouseOver, bool isButtonDown) override;

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DrawerHandle)
};

/** SIZE 75 / 100 / 125 / 150 at the right end of the handle bar. Dragging the window edge scales freely in
    between; a step's pill lights when the current scale matches it. */
class SizeSelector final : public juce::Component
{
public:
    SizeSelector();
    ~SizeSelector() override;

    std::function<void(float)> onScaleChosen;

    /** Lights the pill that matches `scale`, if any. */
    void setCurrentScale(float scale);

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    class Pill;

    std::array<std::unique_ptr<Pill>, 4> pills;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SizeSelector)
};

} // namespace bokehwash::ui
