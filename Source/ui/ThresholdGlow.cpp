#include "ThresholdGlow.h"

namespace lucky
{

namespace
{
constexpr int framesPerSecond = 60;

float coefficient (float seconds)
{
    return 1.0f - std::exp (-1.0f / (seconds * framesPerSecond));
}
} // namespace

ThresholdGlow::ThresholdGlow()
{
    setInterceptsMouseClicks (false, false);
    startTimerHz (framesPerSecond);
}

void ThresholdGlow::setDial (juce::Point<float> dialCentre, float dialRadius)
{
    centre = dialCentre;
    radius = dialRadius;
}

void ThresholdGlow::setColour (juce::Colour newColour)
{
    colour = newColour;
}

void ThresholdGlow::setActive (bool shouldBeActive)
{
    active = shouldBeActive;
    if (! active)
    {
        glow = 0.0f;
        repaint();
    }
}

void ThresholdGlow::timerCallback()
{
    if (! active || ! isShowing() || reductionSource == nullptr)
        return;

    const auto level = juce::jlimit (0.0f, 1.0f, reductionSource() / fullReductionDb);
    const auto before = glow;
    glow += (level - glow) * coefficient (level > glow ? riseSeconds : fallSeconds);
    if (glow < 0.002f)
        glow = 0.0f;
    if (glow > 0.0f || before > 0.0f)
        repaint();
}

void ThresholdGlow::paint (juce::Graphics& g)
{
    if (glow <= 0.0f)
        return;
    g.setColour (colour.withAlpha (0.28f * glow));
    g.fillEllipse (juce::Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (centre));
}

} // namespace lucky
