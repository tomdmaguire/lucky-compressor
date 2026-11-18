#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <lucky_ui/lucky_ui.h>

namespace lucky
{

/** An on/off pill with an icon and a label, like "GR" with an eye: grey while off; while on, outlined (and, if
    asked, tinted) in the accent colour. The owner decides what a click does (it may ask first). */
class PillToggle final : public juce::Component,
                         public juce::SettableTooltipClient
{
public:
    enum class Icon
    {
        eye,     ///< open while on, crossed out while off
        compare  ///< a circle half filled: the original against the processed sound
    };

    static constexpr int height = 24;

    PillToggle (Icon, juce::String label, bool tintWhenOn = false);

    int getIdealWidth() const;

    void setOn (bool);
    bool isOn() const noexcept { return on; }
    void setColour (juce::Colour);

    std::function<void()> onClick;

    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    const Icon icon;
    const juce::String label;
    const bool tintWhenOn;
    bool on = false;
    juce::Colour colour = theme::accent;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PillToggle)
};

} // namespace lucky
