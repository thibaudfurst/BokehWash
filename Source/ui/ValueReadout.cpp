#include "ui/ValueReadout.h"

#include "ui/Fonts.h"
#include "ui/Theme.h"

namespace bokehwash::ui
{

namespace
{
constexpr float radius = 3.0f;
const juce::Colour wellColour{ 0xff1f2023 };
const juce::Colour textColour{ 0xfff4f5f6 };

juce::Font readoutFont()
{
    return juce::Font{ labelFont(11.5f, Weight::semiBold, 0.5f) };
}
} // namespace

ValueReadout::ValueReadout()
{
    setWantsKeyboardFocus(true);
    setMouseCursor(juce::MouseCursor::IBeamCursor);

    editor.setJustification(juce::Justification::centred);
    editor.setMultiLine(false);
    editor.setSelectAllWhenFocused(true);
    editor.setColour(juce::TextEditor::backgroundColourId, juce::Colours::transparentBlack);
    editor.setColour(juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    editor.setColour(juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack);
    editor.setColour(juce::TextEditor::textColourId, juce::Colours::white);
    editor.setColour(juce::TextEditor::highlightColourId, theme::colours::focus.withAlpha(0.35f));
    editor.setColour(juce::CaretComponent::caretColourId, theme::colours::focus);
    editor.setFont(readoutFont());
    editor.onReturnKey = [this] { finishEdit(true, true); };
    editor.onEscapeKey = [this] { finishEdit(false, true); };
    // Focus is already moving elsewhere (a click on another control): commit, but leave the focus there.
    editor.onFocusLost = [this] { finishEdit(true, false); };
    addChildComponent(editor);
}

void ValueReadout::beginEdit()
{
    if (isEditing())
        return;

    editor.setFont(readoutFont());
    editor.setText(getEditText ? getEditText() : juce::String{}, false);
    editor.setVisible(true);
    editor.grabKeyboardFocus();
    editor.selectAll();
    repaint();
}

void ValueReadout::finishEdit(bool commit, bool keepFocus)
{
    if (!isEditing())
        return;

    const auto typed = editor.getText();
    editor.setVisible(false);
    if (commit && onTextEntered)
        onTextEntered(typed);

    if (keepFocus)
        grabKeyboardFocus();
    repaint();
}

void ValueReadout::paint(juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();

    // Recessed well: dark fill, inner top shadow, a faint lit lip below.
    g.setColour(juce::Colours::white.withAlpha(0.07f));
    g.fillRoundedRectangle(bounds.translated(0.0f, 1.0f), radius);
    g.setColour(wellColour);
    g.fillRoundedRectangle(bounds, radius);
    g.setGradientFill(juce::ColourGradient{ juce::Colours::black.withAlpha(0.7f), 0.0f, bounds.getY(),
                                            juce::Colours::transparentBlack, 0.0f, bounds.getY() + 3.0f, false });
    g.fillRoundedRectangle(bounds, radius);

    if (isEditing() || hasKeyboardFocus(false))
    {
        g.setColour(theme::colours::focus);
        g.drawRoundedRectangle(bounds.expanded(1.0f), radius + 1.0f, 2.0f);
    }
    else if (hovering)
    {
        g.setColour(theme::colours::plateInkDim);
        g.drawRoundedRectangle(bounds.expanded(0.5f), radius + 0.5f, 1.0f);
    }

    if (!isEditing())
    {
        g.setColour(textColour);
        g.setFont(readoutFont());
        // Half the trailing tracking to the right, so the text sits centred.
        g.drawText(getDisplayText ? getDisplayText() : juce::String{}, bounds.withTrimmedTop(1.0f).translated(0.25f, 0.0f),
                   juce::Justification::centred, false);
    }
}

void ValueReadout::resized()
{
    editor.setBounds(getLocalBounds());
    editor.setIndents(2, juce::jmax(0, (getHeight() - juce::roundToInt(readoutFont().getHeight())) / 2));
}

void ValueReadout::mouseUp(const juce::MouseEvent& e)
{
    if (e.mouseWasClicked())
        beginEdit();
}

void ValueReadout::mouseEnter(const juce::MouseEvent&)
{
    hovering = true;
    repaint();
}

void ValueReadout::mouseExit(const juce::MouseEvent&)
{
    hovering = false;
    repaint();
}

bool ValueReadout::keyPressed(const juce::KeyPress& key)
{
    if (key == juce::KeyPress::returnKey || key == juce::KeyPress::spaceKey)
    {
        beginEdit();
        return true;
    }
    return false;
}

void ValueReadout::focusGained(FocusChangeType)
{
    repaint();
}

void ValueReadout::focusLost(FocusChangeType)
{
    repaint();
}

std::unique_ptr<juce::AccessibilityHandler> ValueReadout::createAccessibilityHandler()
{
    return std::make_unique<juce::AccessibilityHandler>(
        *this, juce::AccessibilityRole::button,
        juce::AccessibilityActions{}.addAction(juce::AccessibilityActionType::press, [this] { beginEdit(); }));
}

} // namespace bokehwash::ui
