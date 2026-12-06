#include "HitView.h"
#include "WaveformDrawing.h"

namespace lucky
{

HitView::HitButton::HitButton()
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setWantsKeyboardFocus (false);
    setRepaintsOnMouseActivity (true);
    setTooltip ("Play: hear the test snare through your settings.");
}

int HitView::HitButton::getIdealWidth() const
{
    return static_cast<int> (playWidth + juce::GlyphArrangement::getStringWidth (font(), text) + 22.0f);
}

void HitView::HitButton::flash()
{
    lit = true;
    repaint();
    startTimer (flashMs);
}

void HitView::HitButton::timerCallback()
{
    stopTimer();
    lit = false;
    repaint();
}

void HitView::HitButton::mouseDown (const juce::MouseEvent&)
{
    if (onClick)
        onClick();
}

void HitView::HitButton::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced (0.75f);
    const auto active = lit || isMouseOver();
    if (lit)
    {
        g.setColour (colour.withAlpha (0.18f));
        g.fillRoundedRectangle (bounds, bounds.getHeight() * 0.5f);
    }
    g.setColour (lit ? colour : theme::outline.brighter (isMouseOver() ? 0.45f : 0.2f));
    g.drawRoundedRectangle (bounds, bounds.getHeight() * 0.5f, 1.0f);

    auto content = bounds.reduced (10.0f, 0.0f);
    const auto play = content.removeFromLeft (playWidth - 10.0f).withSizeKeepingCentre (7.0f, 8.0f);
    juce::Path triangle;
    triangle.addTriangle (play.getX(), play.getY(), play.getX(), play.getBottom(), play.getRight(), play.getCentreY());
    g.setColour (lit ? colour : (active ? theme::text : theme::textDim));
    g.fillPath (triangle);

    g.setColour (active ? theme::text : theme::textDim);
    g.setFont (font());
    g.drawText (text, content.withTrimmedLeft (4.0f), juce::Justification::centredLeft);
}

HitView::HitView()
{
    setOpaque (true);
    shownSettings.thresholdDb = 1000.0f;
    hitButton.onClick = [this] { if (onPlayHit) onPlayHit(); };
    addAndMakeVisible (hitButton);
    info.setTooltip ("Test snare: one hit through your settings, so you can see what they do to it.");
    addAndMakeVisible (info);
    colourControl.setTooltip (juce::String (juce::CharPointer_UTF8 ("Colour: a taste of the classic's tone. 1\xc3\x97 is about the hardware's level; 5\xc3\x97 and 20\xc3\x97 "
                                                                    "exaggerate it so you can hear what it adds, and Off is clean. Closing the Lab puts it back to 1\xc3\x97.")));
    colourControl.onChoose = [this] (int index)
    {
        if (onColourChosen)
            onColourChosen (colourSteps[static_cast<size_t> (index)]);
        revealColour();
    };
    colourControl.onHover = [this] (bool hovered)
    {
        colourHovered = hovered;
        colourShownUntil = juce::Time::getMillisecondCounterHiRes() * 0.001 + colourHoverFadeDelaySeconds + colourFadeSeconds;
        colourFade.startTimerHz (30);
        repaint();
    };
    addChildComponent (colourControl);
}

HitView::ColourSteps::ColourSteps()
{
    setWantsKeyboardFocus (false);
    setRepaintsOnMouseActivity (true);
}

juce::Rectangle<float> HitView::ColourSteps::stepArea (int index) const
{
    return { labelWidth + stepWidth * static_cast<float> (index), 0.0f, stepWidth, static_cast<float> (getHeight()) };
}

int HitView::ColourSteps::stepAt (juce::Point<float> point) const
{
    for (int i = 0; i < static_cast<int> (colourSteps.size()); ++i)
        if (stepArea (i).contains (point))
            return i;
    return -1;
}

void HitView::ColourSteps::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced (0.75f);
    const auto radius = bounds.getHeight() * 0.5f;
    g.setColour (theme::outline.brighter (isMouseOver() ? 0.45f : 0.2f));
    g.drawRoundedRectangle (bounds, radius, 1.0f);

    const auto font = theme::labelFont (11.0f).withStyle ("Bold");
    g.setFont (font);
    g.setColour (theme::textDim);
    g.drawText ("COLOUR", juce::Rectangle<float> (12.0f, 0.0f, labelWidth - 12.0f, static_cast<float> (getHeight())), juce::Justification::centredLeft);

    static const juce::StringArray names { "OFF", juce::String (juce::CharPointer_UTF8 ("1\xc3\x97")), juce::String (juce::CharPointer_UTF8 ("5\xc3\x97")),
                                           juce::String (juce::CharPointer_UTF8 ("20\xc3\x97")) };
    const auto hovered = isMouseOver() ? stepAt (getMouseXYRelative().toFloat()) : -1;
    for (int i = 0; i < names.size(); ++i)
    {
        const auto area = stepArea (i).reduced (1.0f, 3.0f);
        if (i == chosen)
        {
            g.setColour (colour.withAlpha (0.22f));
            g.fillRoundedRectangle (area, area.getHeight() * 0.5f);
        }
        g.setColour (i == chosen ? colour : (i == hovered ? theme::text : theme::textDim));
        g.drawText (names[i], area, juce::Justification::centred);
    }
}

void HitView::ColourSteps::mouseMove (const juce::MouseEvent& event)
{
    setMouseCursor (stepAt (event.position) >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    repaint();
}

void HitView::ColourSteps::mouseEnter (const juce::MouseEvent&)
{
    if (onHover)
        onHover (true);
}

void HitView::ColourSteps::mouseExit (const juce::MouseEvent&)
{
    if (onHover)
        onHover (false);
}

void HitView::ColourSteps::mouseUp (const juce::MouseEvent& event)
{
    if (const auto index = stepAt (event.position); index >= 0 && onChoose)
        onChoose (index);
}

void HitView::setColourAmount (float percent, bool available)
{
    auto nearest = 0;
    for (size_t i = 1; i < colourSteps.size(); ++i)
        if (std::abs (std::log ((percent + 1.0f) / (colourSteps[i] + 1.0f))) < std::abs (std::log ((percent + 1.0f) / (colourSteps[static_cast<size_t> (nearest)] + 1.0f))))
            nearest = static_cast<int> (i);
    if (colourControl.chosen != nearest)
    {
        colourControl.chosen = nearest;
        colourControl.repaint();
    }
    colourControl.setVisible (available);
}

void HitView::resized()
{
    const auto labWidth = juce::roundToInt (juce::GlyphArrangement::getStringWidth (theme::labelFont (12.0f), "TEST SNARE"));
    info.setBounds (18 + labWidth + 8, 9 + (24 - InfoDot::size) / 2, InfoDot::size, InfoDot::size);
    hitButton.setBounds (info.getRight() + 12, 9, hitButton.getIdealWidth(), 24);
    const auto stepsWidth = colourControl.getIdealWidth();
    colourControl.setBounds (getWidth() - 18 - stepsWidth, 9, stepsWidth, 24);
}

void HitView::flashHit()
{
    hitButton.flash();
}

void HitView::update (const DetectorSettings& settings, double windowSeconds, Blend blend, const ColourSettings& tone)
{
    if (settings == shownSettings && juce::approximatelyEqual (windowSeconds, shownWindow) && blend == shownBlend && tone == shownColour)
        return;
    shownColour = tone;
    shownSettings = settings;
    shownWindow = windowSeconds;
    shownBlend = blend;
    trace = example_hit::simulate (settings, windowSeconds, example_hit::sampleRate, blend, tone);

    const auto deepest = trace.reduction.empty() ? 0.0f : *std::max_element (trace.reduction.begin(), trace.reduction.end());
    Colour stage;
    stage.setSettings (tone);
    harmonics = stage.harmonicsAt (juce::Decibels::gainToDecibels (example_hit::hitPeak) - deepest, deepest);
    repaint();
}

void HitView::revealColour()
{
    colourShownUntil = juce::Time::getMillisecondCounterHiRes() * 0.001 + colourShownSeconds;
    colourFade.startTimerHz (30);
    repaint();
}

float HitView::colourAlpha() const
{
    if (colourHovered)
        return 1.0f;
    const auto left = colourShownUntil - juce::Time::getMillisecondCounterHiRes() * 0.001;
    return static_cast<float> (juce::jlimit (0.0, 1.0, left / colourFadeSeconds));
}

void HitView::paintColour (juce::Graphics& g, juce::Rectangle<float> area, float alpha) const
{
    constexpr auto floorDb = -90.0f, ceilingDb = -10.0f;
    auto panel = juce::Rectangle<float> (area.getRight() - 278.0f, area.getBottom() - 132.0f, 270.0f, 122.0f);
    g.setColour (theme::panelRaised.withAlpha (0.94f * alpha));
    g.fillRoundedRectangle (panel, 6.0f);
    g.setColour (theme::outline.brighter (0.25f).withAlpha (alpha));
    g.drawRoundedRectangle (panel, 6.0f, 1.0f);

    auto content = panel.reduced (12.0f, 9.0f);
    g.setFont (theme::labelFont (10.0f));
    g.setColour (theme::textDim.withAlpha (alpha));
    const juce::String times (juce::CharPointer_UTF8 ("\xc3\x97"));
    const auto step = colourControl.chosen;
    static const juce::StringArray titles { "NO HARMONICS ADDED", "1" + times + " HARMONICS ADDED", "5" + times + " HARMONICS ADDED",
                                            "20" + times + " HARMONICS ADDED" };
    static const juce::StringArray meanings { "Colour is off: the compressor alone, clean.",
                                              "1" + times + " is the original hardware's own colour.",
                                              "5" + times + " is the hardware's colour exaggerated, so you can hear what it adds.",
                                              "20" + times + " is the hardware's colour exaggerated, so you can hear what it adds." };
    g.drawText (titles[step], content.removeFromTop (14.0f), juce::Justification::centredLeft);
    content.removeFromTop (6.0f);

    const auto row = [&] (const juce::String& name, float dbc)
    {
        auto line = content.removeFromTop (18.0f);
        g.setFont (theme::labelFont (10.0f));
        g.setColour (theme::text.withAlpha (alpha));
        g.drawText (name, line.removeFromLeft (78.0f), juce::Justification::centredLeft);
        const auto shown = dbc > floorDb;
        const juce::String minus (juce::CharPointer_UTF8 ("\xe2\x88\x92"));
        const auto off = dbc <= -199.0f;
        g.drawText (shown ? minus + juce::String (juce::roundToInt (-dbc)) + " dB" : off ? juce::String ("off") : "< " + minus + juce::String (juce::roundToInt (-floorDb)) + " dB",
                    line.removeFromRight (64.0f), juce::Justification::centredRight);
        const auto track = line.reduced (4.0f, 6.0f);
        g.setColour (theme::grid.brighter (0.3f).withAlpha (alpha));
        g.fillRoundedRectangle (track, 2.0f);
        if (shown)
        {
            const auto fill = juce::jlimit (0.0f, 1.0f, (dbc - floorDb) / (ceilingDb - floorDb));
            g.setColour (colour.withAlpha (alpha));
            g.fillRoundedRectangle (track.withWidth (std::max (3.0f, track.getWidth() * fill)), 2.0f);
        }
    };
    const juce::String dot (juce::CharPointer_UTF8 (" \xc2\xb7 "));
    row ("2ND" + dot + "WARM", harmonics.secondDbc);
    row ("3RD" + dot + "EDGY", harmonics.thirdDbc);

    content.removeFromTop (4.0f);
    g.setFont (juce::FontOptions (11.5f));
    g.setColour (theme::textDim.withAlpha (alpha));
    g.drawFittedText (meanings[step] + " " + juce::String (juce::CharPointer_UTF8 ("Overtones at 2\xc3\x97 and 3\xc3\x97 each note's pitch, in dB below the hit.")),
                      content.removeFromTop (58.0f).toNearestInt(), juce::Justification::topLeft, 4, 1.0f);
}

void HitView::setColour (juce::Colour newColour)
{
    colour = hitButton.colour = newColour;
    colourControl.colour = newColour;
    colourControl.repaint();
    hitButton.repaint();
    repaint();
}

void HitView::paint (juce::Graphics& g)
{
    g.fillAll (theme::panel);
    const auto header = juce::Rectangle<int> (18, 9, getWidth() - 36, 24).toFloat();
    g.setFont (theme::labelFont (12.0f));
    g.setColour (theme::textDim);
    g.drawText ("TEST SNARE", header, juce::Justification::centredLeft);

    const auto area = getLocalBounds().withTrimmedTop (headerHeight).reduced (18, 0).withTrimmedBottom (footerHeight).toFloat();
    const auto half = area.getHeight() * 0.5f - 2.0f;
    paintBench (g, area);

    if (trace.input.empty())
        return;

    const auto step = 1.0f;
    const auto columns = static_cast<size_t> (area.getWidth() / step) + 1;
    const auto perColumn = static_cast<double> (trace.input.size()) / static_cast<double> (columns - 1);
    waveform::Columns inAbove (columns), inBelow (columns), outAbove (columns), outBelow (columns), deepest (columns);
    const auto height = [half] (float magnitude)
    {
        return magnitude > 1.0e-6f ? waveform::heightOf (20.0f * std::log10 (magnitude), rangeDb, half) : 0.0f;
    };

    for (size_t x = 0; x < columns; ++x)
    {
        const auto first = static_cast<size_t> (static_cast<double> (x) * perColumn);
        const auto last = std::max (first + 1, static_cast<size_t> (static_cast<double> (x + 1) * perColumn));
        auto inMax = 0.0f, inMin = 0.0f, outMax = 0.0f, outMin = 0.0f;
        for (auto i = first; i < last && i < trace.input.size(); ++i)
        {
            inMax = std::max (inMax, trace.input[i]);
            inMin = std::min (inMin, trace.input[i]);
            outMax = std::max (outMax, trace.output[i]);
            outMin = std::min (outMin, trace.output[i]);
            deepest[x] = std::max (deepest[x], trace.reduction[i]);
        }
        inAbove[x] = height (inMax);
        inBelow[x] = height (-inMin);
        outAbove[x] = height (outMax);
        outBelow[x] = height (-outMin);
    }

    // The reduction line is held and averaged over a few milliseconds to lose the ripple the hit's single
    // cycles put on it; the waveform itself is drawn as it is.
    const auto hold = static_cast<size_t> (std::ceil (reductionSmoothingSeconds * trace.sampleRate / perColumn));
    waveform::paintSignals (g, area, inAbove, inBelow, outAbove, outBelow, area.getX(), step, colour);
    waveform::paintThreshold (g, area, shownSettings.thresholdDb, rangeDb);
    waveform::paintReduction (g, area, waveform::average (waveform::holdPeaks (deepest, hold), hold), area.getX(), step, reductionRangeDb);
    waveform::paintThresholdLabel (g, area, shownSettings.thresholdDb, rangeDb);

    if (const auto alpha = colourAlpha(); alpha > 0.0f && shownColour.mode != Mode::clean)
        paintColour (g, area, alpha);

    g.setFont (theme::labelFont (10.0f));
    g.setColour (theme::textDim);
    for (auto ms = rulerLabelEveryMs; ms <= trace.windowSeconds * 1000.0 + 0.5; ms += rulerLabelEveryMs)
    {
        const auto x = area.getX() + area.getWidth() * static_cast<float> (ms / (trace.windowSeconds * 1000.0));
        const auto last = ms + rulerLabelEveryMs > trace.windowSeconds * 1000.0 + 0.5;
        g.drawText (format::time (static_cast<float> (ms)), juce::Rectangle<float> (x - (last ? 60.0f : 30.0f), area.getBottom() - 2.0f, 60.0f, 14.0f),
                    last ? juce::Justification::centredRight : juce::Justification::centred);
    }
}

void HitView::paintBench (juce::Graphics& g, juce::Rectangle<float> area) const
{
    const auto window = example_hit::windowSeconds * 1000.0;
    const float dots[] { 1.0f, 3.0f };
    g.setColour (theme::grid.brighter (0.25f));
    for (auto ms = 0.0; ms <= window + 0.5; ms += rulerStepMs)
    {
        const auto x = area.getX() + area.getWidth() * static_cast<float> (ms / window);
        g.drawDashedLine ({ x, area.getY(), x, area.getBottom() }, dots, 2, 1.0f);
    }
    g.setColour (theme::grid);
    g.fillRect (area.getX(), area.getCentreY(), area.getWidth(), 1.0f);
}

} // namespace lucky
