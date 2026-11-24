#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace bokehwash::ui
{

/** Laid over the panel and the drawer while POWER is off, to dim the switched-off unit: darkens what
    is under it and takes its clicks. Shown only while off; an invisible component takes no clicks. */
class OffShade final : public juce::Component
{
public:
    /** `cornerRadius` matches the plate it lies on, so the rack's rounded corners stay clear. */
    explicit OffShade(float cornerRadius) : radius(cornerRadius)
    {
        setVisible(false);
        setAccessible(false);
    }

    /** How much it darkens what is under it, for what is drawn above it but should look shaded. */
    static constexpr float darkening = 0.22f;

    void paint(juce::Graphics& g) override
    {
        g.setColour(juce::Colours::black.withAlpha(darkening));
        g.fillRoundedRectangle(getLocalBounds().toFloat(), radius);
    }

private:
    float radius;
};

} // namespace bokehwash::ui
