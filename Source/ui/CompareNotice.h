#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <lucky_ui/lucky_ui.h>

namespace lucky
{

/** Covers the knobs while comparing with uncompressed: the greyed knobs show faintly through it, under a card saying
    what you hear and how loud Compare plays it. It takes the clicks, so nothing you can't hear gets turned; the
    Compare pill (or a mode tab) ends comparing. */
class CompareNotice final : public juce::Component
{
public:
    static constexpr int cardWidth = 440, cardHeight = 76;

    CompareNotice();

    /** The line under the title. */
    void setBody (const juce::String&);

    void paint (juce::Graphics&) override;

private:
    juce::String body;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CompareNotice)
};

} // namespace lucky
