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
        const auto r = content.removeFromLeft (iconWidth).withSizeKeepingCentre (11.0f, 11.0f);
        g.drawEllipse (r, 1.2f);
        juce::Path half;
        half.addPieSegment (r, 0.0f, juce::MathConstants<float>::pi, 0.0f);
        g.fillPath (half);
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
