#pragma once

#include "ui/ParameterInfo.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <functional>
#include <memory>

namespace bokehwash::ui
{

/** A small 80s rack knob over a printed tick ring, bound to one parameter.
    Drag up/down (Shift = fine), wheel, arrow keys, Page Up/Down, Home/End; double-click or Delete resets. */
class RackKnob final : public juce::Component, public juce::SettableTooltipClient
{
public:
    RackKnob(juce::RangedAudioParameter& parameter, const ParameterInfo& info);
    ~RackKnob() override;

    enum class Look
    {
        rack,      ///< the drawer's small ribbed knob over a dot ring
        panelDial, ///< the panel's big INPUT LEVEL knob: a matte disc with a raised bar, read as a 0-10 dial
    };
    void setLook(Look newLook);

    /** Called on the message thread whenever the parameter's value changes (from here, the host or elsewhere). */
    std::function<void()> onValueChange;

    [[nodiscard]] double getValue() const noexcept { return value; }
    [[nodiscard]] const ParameterInfo& getInfo() const noexcept { return info; }

    /** Sets the parameter as one complete gesture (typed values, accessibility). */
    void setValue(double newValue);

    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseDoubleClick(const juce::MouseEvent& e) override;
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;
    bool keyPressed(const juce::KeyPress& key) override;
    void focusGained(FocusChangeType cause) override;
    void focusLost(FocusChangeType cause) override;
    void enablementChanged() override;

    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

private:
    class ValueInterface;

    void paintPanelDial(juce::Graphics& g) const;
    [[nodiscard]] juce::String accessibleText() const;
    [[nodiscard]] double normalised() const;
    [[nodiscard]] double fromNormalised(double proportion) const;
    [[nodiscard]] double defaultValue() const;
    [[nodiscard]] int numChoices() const { return static_cast<int>(info.format.choices.size()); }
    void nudge(int direction, bool fine, int times = 1);
    void valueChanged(float newValue);
    /** Ends the drag, closing its host gesture if one was opened. Safe to call at any time. */
    void endDrag();

    juce::RangedAudioParameter& parameter;
    ParameterInfo info;
    juce::ParameterAttachment attachment;
    double value = 0.0;

    // Drag state: the knob follows the mouse incrementally, so changing Shift mid-drag never jumps.
    double dragProportion = 0.0;
    float lastDragY = 0.0f;
    bool dragging = false;    ///< the left button went down here and hasn't been released (or cut short)
    bool gestureOpen = false; ///< the drag has begun a host gesture: only once it first moves the value
    float wheelAccumulator = 0.0f;
    bool showFocusRing = false; ///< only when focus came from the keyboard, like CSS :focus-visible
    Look look = Look::rack;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RackKnob)
};

} // namespace bokehwash::ui
