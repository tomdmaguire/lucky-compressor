#pragma once

#include "ModeColours.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace lucky
{

/** Shows that the compressor is working without an amount to read: a soft fill inside the Threshold dial follows the
    gain reduction, dark when nothing is compressed and fading at the release's pace. Smoothed so it never flickers. */
class ThresholdGlow final : public juce::Component,
                            private juce::Timer
{
public:
    /** Gain reduction (dB) at which the glow is full; deliberately loose, so it reads as "a little" or "a lot". */
    static constexpr float fullReductionDb = 12.0f;
    /** How fast the glow follows the reduction up and down. */
    static constexpr float riseSeconds = 0.03f, fallSeconds = 0.15f;

    ThresholdGlow();

    /** Called every frame for the recent gain reduction, in dB. */
    std::function<float()> reductionSource;

    /** Where the dial's centre is, in this component's coordinates, and its radius. */
    void setDial (juce::Point<float> centre, float radius);

    void setColour (juce::Colour);

    /** Stops (and clears) the glow while the compressor isn't being heard, as when comparing. */
    void setActive (bool);

    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;

    juce::Point<float> centre;
    float radius = 48.0f;
    juce::Colour colour = theme::accent;
    float glow = 0.0f;
    bool active = true;
};

} // namespace lucky
