#include "PillToggle.h"

namespace lucky
{

namespace
{
constexpr float padding = 11.0f, iconWidth = 15.0f, iconGap = 7.0f;

juce::FontOptions font() { return theme::labelFont (12.0f); }

juce::Path eyeShape (juce::Rectangle<float> r)
{
    juce::Path eye;
    eye.startNewSubPath (r.getX(), r.getCentreY());
    eye.quadraticTo (r.getCentreX(), r.getY() - r.getHeight() * 0.35f, r.getRight(), r.getCentreY());
    eye.quadraticTo (r.getCentreX(), r.getBottom() + r.getHeight() * 0.35f, r.getX(), r.getCentreY());
    eye.closeSubPath();
    return eye;
}
/** An ear in profile, facing right: the outer rim curling down to the lobe, and the inner fold. */
juce::Path earShape (juce::Rectangle<float> r)
{
    const auto x = [r] (float f) { return r.getX() + f * r.getWidth(); };
    const auto y = [r] (float f) { return r.getY() + f * r.getHeight(); };
    juce::Path ear;
    ear.startNewSubPath (x (0.08f), y (0.42f));
    ear.cubicTo (x (0.05f), y (0.05f), x (0.95f), y (-0.05f), x (0.95f), y (0.40f));
    ear.cubicTo (x (0.95f), y (0.62f), x (0.62f), y (0.66f), x (0.60f), y (0.84f));
    ear.cubicTo (x (0.58f), y (1.02f), x (0.30f), y (1.04f), x (0.22f), y (0.88f));
    ear.startNewSubPath (x (0.34f), y (0.48f));
    ear.cubicTo (x (0.30f), y (0.22f), x (0.70f), y (0.20f), x (0.68f), y (0.42f));
    ear.cubicTo (x (0.66f), y (0.54f), x (0.50f), y (0.52f), x (0.50f), y (0.62f));
    return ear;
}
} // namespace

PillToggle::PillToggle (Icon iconToShow, juce::String labelText, bool tint)
    : icon (iconToShow), label (std::move (labelText)), tintWhenOn (tint)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setWantsKeyboardFocus (false);
    setRepaintsOnMouseActivity (true);
}

int PillToggle::getIdealWidth() const
{
    return juce::roundToInt (padding * 2.0f + iconWidth + iconGap + juce::GlyphArrangement::getStringWidth (font(), label) + 4.0f);
}

void PillToggle::setOn (bool shouldBeOn)
{
    if (on == shouldBeOn)
        return;
    on = shouldBeOn;
    repaint();
}

void PillToggle::setColour (juce::Colour newColour)
{
    colour = newColour;
    repaint();
}

void PillToggle::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced (0.75f);
    const auto radius = bounds.getHeight() * 0.5f;
    if (on && tintWhenOn)
    {
        g.setColour (colour.withAlpha (0.18f));
        g.fillRoundedRectangle (bounds, radius);
    }
    g.setColour (on ? colour.withAlpha (0.8f) : theme::outline.brighter (isMouseOver() ? 0.45f : 0.2f));
    g.drawRoundedRectangle (bounds, radius, 1.0f);

    auto content = bounds.reduced (padding, 0.0f);
    const auto tint = on ? colour : (isMouseOver() ? theme::text : theme::textDim);
    g.setColour (tint);
    if (icon == Icon::eye)
    {
        const auto r = content.removeFromLeft (iconWidth).withSizeKeepingCentre (iconWidth, 9.0f);
        g.strokePath (eyeShape (r), juce::PathStrokeType (1.2f));
        g.fillEllipse (r.withSizeKeepingCentre (3.8f, 3.8f));
        if (! on)
            g.drawLine ({ r.getX() + 1.0f, r.getBottom() + 2.0f, r.getRight() - 1.0f, r.getY() - 2.0f }, 1.2f);
    }
    else
    {
        const auto r = content.removeFromLeft (iconWidth).withSizeKeepingCentre (10.0f, 13.0f);
        g.strokePath (earShape (r), juce::PathStrokeType (1.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    g.setColour (on ? theme::text : tint);
    g.setFont (font());
    g.drawText (label, content.withTrimmedLeft (iconGap), juce::Justification::centredLeft);
}

void PillToggle::mouseUp (const juce::MouseEvent& event)
{
    if (getLocalBounds().contains (event.getPosition()) && onClick)
        onClick();
}

} // namespace lucky
