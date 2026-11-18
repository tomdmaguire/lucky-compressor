#include "CompareNotice.h"

namespace lucky
{

CompareNotice::CompareNotice()
{
    setInterceptsMouseClicks (true, false);
}

void CompareNotice::setBody (const juce::String& text)
{
    if (body == text)
        return;
    body = text;
    repaint();
}

void CompareNotice::paint (juce::Graphics& g)
{
    g.fillAll (theme::strip.withAlpha (0.72f));

    const auto card = getLocalBounds().withSizeKeepingCentre (cardWidth, cardHeight).toFloat().reduced (0.5f);
    g.setColour (theme::panelRaised.withAlpha (0.97f));
    g.fillRoundedRectangle (card, 6.0f);
    g.setColour (theme::outline.brighter (0.2f));
    g.drawRoundedRectangle (card, 6.0f, 1.0f);

    auto area = card.reduced (18.0f, 14.0f);
    g.setColour (theme::text);
    g.setFont (theme::labelFont (13.0f).withStyle ("Bold"));
    g.drawText ("HEARING IT UNCOMPRESSED", area.removeFromTop (20.0f), juce::Justification::centred);
    area.removeFromTop (4.0f);
    g.setColour (theme::textDim);
    g.setFont (juce::FontOptions (13.5f));
    g.drawFittedText (body, area.toNearestInt(), juce::Justification::centred, 2, 0.9f);
}

} // namespace lucky
