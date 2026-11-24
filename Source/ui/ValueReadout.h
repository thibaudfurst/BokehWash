#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace bokehwash::ui
{

/** A small recessed value readout that turns into a text field on click (or Enter / Space when focused).
    Enter or clicking away sets the typed value; Esc cancels. */
class ValueReadout final : public juce::Component, public juce::SettableTooltipClient
{
public:
    ValueReadout();

    /** The text shown when not editing ("-40.0dB"). */
    std::function<juce::String()> getDisplayText;
    /** The text the field starts with ("-40", "4:1"). */
    std::function<juce::String()> getEditText;
    /** Typed text to apply; the owner parses, clamps and ignores what it cannot read. */
    std::function<void(const juce::String&)> onTextEntered;

    [[nodiscard]] bool isEditing() const { return editor.isVisible(); }
    void beginEdit();

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseEnter(const juce::MouseEvent& e) override;
    void mouseExit(const juce::MouseEvent& e) override;
    bool keyPressed(const juce::KeyPress& key) override;
    void focusGained(FocusChangeType cause) override;
    void focusLost(FocusChangeType cause) override;

    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

private:
    /** Hides the field, applying the typed text if `commit`. `keepFocus` returns focus to the readout
        (Enter / Esc); a finish caused by focus moving elsewhere must leave it where it went. */
    void finishEdit(bool commit, bool keepFocus);

    juce::TextEditor editor;
    bool hovering = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ValueReadout)
};

} // namespace bokehwash::ui
