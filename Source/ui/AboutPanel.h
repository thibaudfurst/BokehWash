#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>

namespace bokehwash::ui
{

/** About Bokeh Wash, opened from the wordmark: a printed rating label laid over the front panel, in the drawer's
    ink-on-charcoal style. Three columns: the wordmark with version and maker; what the plugin
    is; and the license notice, which LICENSE TEXT (the full AGPL v3, built in) and CREDITS swap for their own
    text. CLOSE or Esc closes it. */
class AboutPanel final : public juce::Component
{
public:
    AboutPanel();
    ~AboutPanel() override;

    /** CLOSE or Esc. */
    std::function<void()> onClose;

    /** Back to the notice, as on every opening. */
    void showNotice();

    void paint(juce::Graphics& g) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress& key) override;

    /** The close pill, which takes the keyboard focus when the panel opens. */
    [[nodiscard]] juce::Component& getCloseButton();

private:
    class Pill;
    class TextPane;
    class Link;

    void show(int pane); ///< 0: notice, 1: license text, 2: credits
    /** The right column's text area, where the notice, the license text and the credits take turns. */
    [[nodiscard]] juce::Rectangle<int> moreBounds() const;

    std::unique_ptr<TextPane> about, notice, license, credits; // license: built on first showing
    std::unique_ptr<Link> source, maker; // maker: the MADE BY name, linking to the maker's site
    std::unique_ptr<Pill> licenseButton, creditsButton, closeButton;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AboutPanel)
};

} // namespace bokehwash::ui
