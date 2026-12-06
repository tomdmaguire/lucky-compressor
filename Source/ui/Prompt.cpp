#include "Prompt.h"
#include "ModeColours.h"

namespace lucky
{
namespace
{
constexpr int padding = 16, gap = 10, buttonHeight = 28, checkHeight = 18;
} // namespace

juce::TextLayout Prompt::layout (const juce::String& text, juce::FontOptions font, juce::Colour colour, float layoutWidth)
{
    juce::AttributedString string;
    string.append (text, juce::Font (font), colour);
    string.setLineSpacing (3.0f);
    juce::TextLayout result;
    result.createLayout (string, layoutWidth);
    return result;
}

Prompt::Text Prompt::revealGainReduction()
{
    return { "Show the gain-reduction number?",
             juce::String (juce::CharPointer_UTF8 ("We recommend keeping it hidden for now. A number on screen pulls your eyes off the sound: you start "
                                                   "compressing to hit \"\xe2\x88\x92" "3 dB\" instead of listening for when the drum starts losing its punch. "
                                                   "Try guessing by ear first, then check.")),
             "Keep it hidden", "Show GR", "Don't ask again" };
}

Prompt::Text Prompt::lab()
{
    return { "Welcome to the Lab",
             "Explore how compression works: see what your settings do (gain reduction drawn and as a number), try them on "
             "a test snare, and hear a taste of each classic's tone with Colour, exaggerated.\n\nHandy for learning. Switch it off to mix by ear.",
             "Got it", {}, "Don't show this again" };
}

Prompt::Prompt (juce::Colour accent, const Text& text, std::function<void (bool, bool)> choice)
    : primaryButton (text.primary), secondaryButton (text.secondary), checkbox (text.checkbox), onChoice (std::move (choice))
{
    const auto textWidth = static_cast<float> (width - 2 * padding);
    title = layout (text.title, theme::labelFont (15.0f).withKerningFactor (0.0f), theme::text, textWidth);
    body = layout (text.body, juce::FontOptions (13.5f), theme::textDim, textWidth);

    for (auto* button : { &primaryButton, &secondaryButton })
    {
        button->getProperties().set ("outline", true);
        button->setColour (juce::Slider::rotarySliderFillColourId, accent);
        button->setWantsKeyboardFocus (false);
        button->setMouseCursor (juce::MouseCursor::PointingHandCursor);
        addChildComponent (*button);
    }
    primaryButton.getProperties().set ("primary", true);
    primaryButton.setVisible (true);
    secondaryButton.setVisible (text.secondary.isNotEmpty());
    primaryButton.onClick = [this] { choose (false); };
    secondaryButton.onClick = [this] { choose (true); };

    checkbox.setColour (juce::ToggleButton::textColourId, theme::textDim);
    checkbox.setColour (juce::ToggleButton::tickColourId, accent);
    checkbox.setColour (juce::ToggleButton::tickDisabledColourId, theme::textDim);
    checkbox.setWantsKeyboardFocus (false);
    checkbox.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    addAndMakeVisible (checkbox);

    setWantsKeyboardFocus (false);
    const auto height = padding + juce::roundToInt (title.getHeight()) + 6 + juce::roundToInt (body.getHeight()) + 16 + buttonHeight + padding;
    setSize (width, height);
}

void Prompt::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().reduced (padding).toFloat();
    title.draw (g, area.removeFromTop (title.getHeight()));
    area.removeFromTop (6.0f);
    body.draw (g, area.removeFromTop (body.getHeight()));
}

void Prompt::resized()
{
    auto area = getLocalBounds().reduced (padding);
    area.removeFromTop (juce::roundToInt (title.getHeight()) + 6 + juce::roundToInt (body.getHeight()) + 16);
    auto row = area.removeFromTop (buttonHeight);
    const auto withSecondary = secondaryButton.isVisible();
    primaryButton.setBounds (row.removeFromRight (withSecondary ? 112 : 96));
    row.removeFromRight (gap);
    if (withSecondary)
    {
        secondaryButton.setBounds (row.removeFromRight (80));
        row.removeFromRight (gap);
    }
    checkbox.setBounds (row.withSizeKeepingCentre (row.getWidth(), checkHeight).translated (-4, 0));
}

void Prompt::choose (bool secondary)
{
    if (onChoice)
        onChoice (secondary, checkbox.getToggleState());
    if (auto* box = findParentComponentOfClass<juce::CallOutBox>())
        box->dismiss();
}

} // namespace lucky
