#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace lucky
{

/** A short prompt in a callout: a title, a paragraph, one or two buttons and a "don't ask again" box. The primary
    button is the recommended choice; clicking away closes the callout without choosing. It never takes keyboard
    focus, so the host keeps its keys. */
class Prompt final : public juce::Component
{
public:
    static constexpr int width = 370;

    struct Text
    {
        juce::String title, body, primary, secondary, checkbox;
    };

    /** onChoice gets whether the secondary button was picked and whether the box was ticked. With no secondary text
        there is only the primary button. */
    Prompt (juce::Colour accent, const Text&, std::function<void (bool secondary, bool ticked)> onChoice);

    /** Asks before showing the gain-reduction number, recommending to keep it hidden and listen instead. */
    static Text revealGainReduction();

    /** Explains the Lab the first time it is opened. */
    static Text lab();

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    static juce::TextLayout layout (const juce::String&, juce::FontOptions, juce::Colour, float width);
    void choose (bool secondary);

    juce::TextLayout title, body;
    juce::TextButton primaryButton, secondaryButton;
    juce::ToggleButton checkbox;
    std::function<void (bool, bool)> onChoice;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Prompt)
};

} // namespace lucky
