#include "PluginEditor.h"
#include "ui/Prompt.h"
#include "dsp/ExampleHit.h"
#include "ui/ModeColours.h"
#include "ui/Tips.h"

namespace
{
using lucky::Knob;
using lucky::Mode;
namespace modes = lucky::modes;
namespace format = lucky::format;

constexpr int topBarHeight = lucky::theme::topBarHeight;
constexpr int brandWidth = 230;
constexpr int menuWidth = 56;
constexpr int stripHeight = 158;
constexpr int bottomRowHeight = 44;
static_assert (LuckyCompressorView::compactHeight == topBarHeight + stripHeight + bottomRowHeight);
constexpr float liveShare = 0.5f;
/** The Threshold glow fills the dial inside its ring. */
constexpr float thresholdGlowRadius = 37.0f;
/** How far back the glow looks for the deepest reduction, so it follows the music without flickering. */
constexpr double glowWindowSeconds = 0.04;
/** How far back the GR number looks for the deepest reduction, so it is steady enough to read. */
constexpr double readoutWindowSeconds = 0.3;
const juce::String showReductionKey { "showGainReduction" };
const juce::String askBeforeReductionKey { "askBeforeShowingGainReduction" };
const juce::String explainLabKey { "explainLab" };
const juce::String showInfoBarKey { "showInfoBar" };
/** VCA Auto sits one switch position past 1.2 s on the release dial. */
constexpr float autoReleasePositionMs = 2400.0f;

float logPosition (float from, float to, float value)
{
    return std::log (std::max (value, from * 0.5f) / from) / std::log (to / from);
}

float logValue (float from, float to, float position)
{
    return from * std::pow (to / from, position);
}

/** One log scale shared by every mode, so a mode's reach can be compared with the others on the same dial. */
struct Scale
{
    float from, to;
    juce::String startLabel, endLabel;

    float position (float value) const { return logPosition (from, to, value); }
    float value (float position) const { return logValue (from, to, position); }
};

const Scale& attackScale()
{
    static const Scale scale { modes::minAttackMs, modes::maxAttackMs, "10 " + format::micro + "s", "100 ms" };
    return scale;
}

const Scale& releaseScale()
{
    static const Scale scale { modes::minReleaseMs, modes::maxReleaseMs, "5 ms", "5 s" };
    return scale;
}

const Scale& ratioScale()
{
    static const Scale scale { modes::minRatio, modes::maxRatio, "1:1", "20:1" };
    return scale;
}

/** A knob on a shared scale, usable between low and high. */
Knob::Spec scaleSpec (const juce::String& label, const Scale& scale, float low, float high, float defaultValue,
                      std::function<juce::String (float)> text)
{
    Knob::Spec spec;
    spec.label = label;
    spec.toPosition = [&scale] (float v) { return scale.position (v); };
    spec.fromPosition = [&scale] (float p) { return scale.value (p); };
    spec.usableFrom = scale.position (low);
    spec.usableTo = scale.position (high);
    spec.startLabel = scale.startLabel;
    spec.endLabel = scale.endLabel;
    spec.defaultValue = defaultValue;
    spec.text = std::move (text);
    return spec;
}

/** A knob on a shared scale that clicks between the given values. */
template <size_t n>
Knob::Spec switchedSpec (const juce::String& label, const Scale& scale, const std::array<float, n>& steps, float defaultValue,
                         std::function<juce::String (float)> text)
{
    auto spec = scaleSpec (label, scale, steps.front(), steps.back(), defaultValue, std::move (text));
    spec.stepValues.assign (steps.begin(), steps.end());
    return spec;
}

/** A knob on a shared scale showing a value it doesn't let you change. */
Knob::Spec shownSpec (const juce::String& label, const Scale& scale, Knob::Look look, float position, const juce::String& text,
                      const juce::String& caption)
{
    Knob::Spec spec;
    spec.label = label;
    spec.look = look;
    spec.startLabel = scale.startLabel;
    spec.endLabel = scale.endLabel;
    spec.toPosition = [position] (float) { return position; };
    spec.text = [text] (float) { return text; };
    spec.caption = [caption] (float) { return caption; };
    return spec;
}

/** Separates two parts of a dial caption, as in "Dial 5 · Tight". */
const juce::String dot { juce::CharPointer_UTF8 (" \xc2\xb7 ") };

/** Threshold on one dB scale in every mode (turn left for more compression), with the mode's reach lit. In the
    Lab view, FET and Opto also show the hardware's own control: its Input or Peak Reduction setting. */
Knob::Spec amountSpec (Mode mode, bool labView)
{
    constexpr auto low = modes::minThresholdDb, high = modes::maxThresholdDb;
    Knob::Spec spec;
    spec.label = "Threshold";
    spec.defaultValue = modes::defaults (mode).thresholdDb;
    spec.toPosition = [] (float v) { return (v - low) / (high - low); };
    spec.fromPosition = [] (float p) { return low + p * (high - low); };
    spec.usableFrom = spec.toPosition (mode == Mode::clean ? modes::minThresholdDb : modes::classicMinThresholdDb);
    spec.startLabel = format::decibels (low);
    spec.endLabel = "0 dB";
    spec.text = [] (float v) { return format::decibels (v); };
    if (labView && mode == Mode::fet)
        spec.caption = [] (float v) { return "Input +" + juce::String (juce::roundToInt (-v)) + " dB"; };
    if (labView && mode == Mode::opto)
        spec.caption = [] (float v) { return "Peak Reduction " + juce::String (juce::roundToInt (-v / modes::optoDbPerPeakReduction)); };
    return spec;
}

/** Outside the Lab view a dial shows no words for what its value does ("Punchy"), only the value. */
Knob::Spec forView (Knob::Spec spec, bool labView)
{
    if (! labView)
        spec.heldCaption = nullptr;
    return spec;
}

/** Ratio; Opto's is fixed, and the Lab view adds that its knee is soft. */
Knob::Spec ratioSpec (Mode mode, bool labView)
{
    switch (mode)
    {
        case Mode::clean: return scaleSpec ("Ratio", ratioScale(), modes::minRatio, modes::maxRatio, 4.0f, format::ratio);
        case Mode::fet: return switchedSpec ("Ratio", ratioScale(), modes::fetRatios, 4.0f, format::ratio);
        case Mode::vca: return switchedSpec ("Ratio", ratioScale(), modes::vcaRatios, 4.0f, format::ratio);
        case Mode::opto: break;
    }
    return shownSpec ("Ratio", ratioScale(), Knob::Look::fixed, ratioScale().position (modes::optoRatio), format::approx + "3:1", labView ? "Fixed" + dot + "Soft" : juce::String ("Fixed"));
}

Knob::Spec attackSpec (Mode mode)
{
    switch (mode)
    {
        case Mode::clean:
        {
            auto spec = scaleSpec ("Attack", attackScale(), modes::minAttackMs, modes::maxAttackMs, 10.0f, format::time);
            spec.heldCaption = lucky::tips::attackWord;
            return spec;
        }
        case Mode::fet:
        {
            auto spec = scaleSpec ("Attack", attackScale(), modes::fetFastestAttackMs, modes::fetSlowestAttackMs,
                                   modes::defaults (Mode::fet).attackMs, format::time);
            spec.caption = [] (float ms) { return "Dial " + juce::String (modes::fetAttackDial (ms), 1); };
            spec.heldCaption = [] (float ms) { return "Dial " + juce::String (modes::fetAttackDial (ms), 1) + dot + lucky::tips::attackWord (ms); };
            return spec;
        }
        case Mode::vca:
        {
            auto spec = switchedSpec ("Attack", attackScale(), modes::vcaAttacksMs, 10.0f, format::time);
            spec.heldCaption = lucky::tips::attackWord;
            return spec;
        }
        case Mode::opto: break;
    }
    return shownSpec ("Attack", attackScale(), Knob::Look::fixed, attackScale().position (modes::optoAttackMs), "10 ms", "Fixed");
}

/** Release; on VCA a value below zero means Auto, and on Opto the value is the release in seconds it follows. */
Knob::Spec releaseSpec (Mode mode)
{
    switch (mode)
    {
        case Mode::clean:
        {
            auto spec = scaleSpec ("Release", releaseScale(), modes::minReleaseMs, modes::maxReleaseMs, 150.0f, format::time);
            spec.heldCaption = lucky::tips::releaseWord;
            return spec;
        }
        case Mode::fet:
        {
            auto spec = scaleSpec ("Release", releaseScale(), modes::fetFastestReleaseMs, modes::fetSlowestReleaseMs,
                                   modes::defaults (Mode::fet).releaseMs, format::time);
            spec.caption = [] (float ms) { return "Dial " + juce::String (modes::fetReleaseDial (ms), 1); };
            spec.heldCaption = [] (float ms) { return "Dial " + juce::String (modes::fetReleaseDial (ms), 1) + dot + lucky::tips::releaseWord (ms); };
            return spec;
        }
        case Mode::vca:
        {
            auto spec = switchedSpec ("Release", releaseScale(), std::array<float, 5> { 100.0f, 300.0f, 600.0f, 1200.0f, -1.0f }, 300.0f,
                                      [] (float v) { return v < 0.0f ? juce::String ("Auto") : format::time (v); });
            spec.toPosition = [] (float v) { return releaseScale().position (v < 0.0f ? autoReleasePositionMs : v); };
            spec.usableFrom = releaseScale().position (100.0f);
            spec.usableTo = releaseScale().position (autoReleasePositionMs);
            return spec;
        }
        case Mode::opto: break;
    }

    auto spec = shownSpec ("Release", releaseScale(), Knob::Look::follows, 0.0f, {}, "Follows audio");
    spec.toPosition = [] (float seconds) { return releaseScale().position (seconds * 1000.0f); };
    spec.text = [] (float seconds) { return format::time (seconds * 1000.0f); };
    return spec;
}

/** The last knob as a Mix crossfade (0 to 100% compressed) or, in Blend, the level the compressed signal is added
    at while the dry one stays at 0 dB. Its label is replaced by the MIX | BLEND tabs. */
Knob::Spec blendSpec (const juce::RangedAudioParameter& blend)
{
    Knob::Spec spec;
    spec.toPosition = [&blend] (float db) { return blend.convertTo0to1 (db); };
    spec.fromPosition = [&blend] (float p) { return blend.convertFrom0to1 (p); };
    spec.defaultValue = -12.0f;
    spec.startLabel = format::minus + juce::String (juce::CharPointer_UTF8 ("\xe2\x88\x9e"));
    spec.endLabel = "+6 dB";
    spec.text = [] (float db) { return db <= LuckyCompressorProcessor::blendSilentDb ? format::minus + juce::String (juce::CharPointer_UTF8 ("\xe2\x88\x9e")) + " dB" : format::decibels (db); };
    spec.caption = [] (float) { return juce::String ("Dry stays at 0 dB"); };
    return spec;
}

Knob::Spec mixSpec()
{
    Knob::Spec spec;
    spec.toPosition = [] (float v) { return v / 100.0f; };
    spec.fromPosition = [] (float p) { return p * 100.0f; };
    spec.defaultValue = 100.0f;
    spec.startLabel = "Dry";
    spec.endLabel = "Comp";
    spec.text = [] (float v) { return juce::String (juce::roundToInt (v)) + "%"; };
    spec.caption = [] (float v) { return v >= 99.5f ? juce::String() : v <= 0.5f ? juce::String ("No compression") : juce::String ("Parallel"); };
    return spec;
}

/** The compressed signal's make-up gain, before Mix or Blend; remembered per mode. */
Knob::Spec makeupSpec()
{
    constexpr auto low = LuckyCompressorProcessor::minMakeupDb, high = LuckyCompressorProcessor::maxMakeupDb;
    Knob::Spec spec;
    spec.label = "Make-up";
    spec.toPosition = [] (float v) { return (v - low) / (high - low); };
    spec.fromPosition = [] (float p) { return low + p * (high - low); };
    spec.tickAt = spec.toPosition (0.0f);
    spec.startLabel = format::decibels (low);
    spec.endLabel = "+" + juce::String (juce::roundToInt (high)) + " dB";
    spec.text = format::decibels;
    return spec;
}

} // namespace

LuckyCompressorView::ModeTab::ModeTab (Mode m) : juce::Button (modes::name (m)), mode (m)
{
    setWantsKeyboardFocus (false);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void LuckyCompressorView::ModeTab::paintButton (juce::Graphics& g, bool isMouseOver, bool)
{
    const auto bounds = getLocalBounds().toFloat();
    const auto selected = getToggleState();
    if (! selected && isMouseOver)
    {
        g.setColour (lucky::theme::text.withAlpha (0.04f));
        g.fillRect (bounds);
    }

    const auto font = lucky::theme::labelFont (13.0f);
    const auto label = getButtonText().toUpperCase();
    const auto textWidth = juce::GlyphArrangement::getStringWidth (font, label);
    auto content = bounds.withSizeKeepingCentre (textWidth + 15.0f, bounds.getHeight());
    g.setColour (comparing ? lucky::theme::greyedOut : lucky::theme::modeColour (mode));
    g.fillEllipse (content.removeFromLeft (7.0f).withSizeKeepingCentre (7.0f, 7.0f));
    g.setColour (selected || isMouseOver ? lucky::theme::text : lucky::theme::textDim);
    g.setFont (font);
    g.drawText (label, content.withTrimmedLeft (8.0f), juce::Justification::centredLeft);

    if (selected)
    {
        g.setColour (comparing ? lucky::theme::greyedOut : lucky::theme::modeColour (mode));
        g.fillRect (bounds.withTop (bounds.getBottom() - 2.0f));
    }
}

LuckyCompressorView::LabButton::LabButton() : juce::Button ("The Lab")
{
    setWantsKeyboardFocus (false);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

namespace
{
constexpr float labMarkSize = 16.0f, labGap = 9.0f, labPadding = 18.0f, labArrowWidth = 9.0f;
const juce::String labText { "THE LAB" };
juce::FontOptions labFont() { return lucky::theme::labelFont (12.0f).withStyle ("Bold"); }
} // namespace

int LuckyCompressorView::LabButton::getIdealWidth() const
{
    return juce::roundToInt (labPadding * 2.0f + labMarkSize + labGap * 2.0f + juce::GlyphArrangement::getStringWidth (labFont(), labText) + 6.0f
                             + labArrowWidth);
}

void LuckyCompressorView::LabButton::paintButton (juce::Graphics& g, bool isMouseOver, bool)
{
    const auto open = getToggleState();
    const auto pill = getLocalBounds().toFloat();
    g.setColour (colour.withAlpha ((open ? 0.29f : 0.11f) + (isMouseOver ? 0.06f : 0.0f)));
    g.fillRoundedRectangle (pill, pill.getHeight() * 0.5f);

    auto content = pill.reduced (labPadding, 0.0f);
    const auto mark = content.removeFromLeft (labMarkSize).withSizeKeepingCentre (labMarkSize, labMarkSize);
    if (open)
    {
        lucky::ripple::paint (g, mark, colour);
    }
    else
    {
        const auto now = juce::Time::getMillisecondCounterHiRes() * 0.001;
        for (const auto offset : { 0.0, 0.5 })
        {
            const auto phase = static_cast<float> (std::fmod (now / pulseSeconds + offset, 1.0));
            const auto radius = labMarkSize * 0.5f * (0.35f + 0.65f * phase);
            g.setColour (colour.withAlpha (0.75f * (1.0f - phase)));
            g.drawEllipse (juce::Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (mark.getCentre()), 1.3f);
        }
        g.setColour (colour);
        g.fillEllipse (mark.withSizeKeepingCentre (6.0f, 6.0f));
    }

    const auto arrow = content.removeFromRight (labArrowWidth).withSizeKeepingCentre (labArrowWidth, 5.0f);
    juce::Path chevron;
    chevron.startNewSubPath (arrow.getX(), open ? arrow.getBottom() : arrow.getY());
    chevron.lineTo (arrow.getCentreX(), open ? arrow.getY() : arrow.getBottom());
    chevron.lineTo (arrow.getRight(), open ? arrow.getBottom() : arrow.getY());
    g.setColour (colour);
    g.strokePath (chevron, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setColour (open || isMouseOver ? juce::Colours::white : lucky::theme::text);
    g.setFont (labFont());
    g.drawText (labText, content.reduced (labGap, 0.0f), juce::Justification::centred);
}

LuckyCompressorView::LuckyCompressorView (LuckyCompressorProcessor& processor)
    : owner (processor),
      liveView (processor.getEngine(), [&processor] { return processor.getSampleRate(); })
{
    for (int m = 0; m < lucky::numModes; ++m)
    {
        auto& tab = tabs[static_cast<size_t> (m)];
        tab = std::make_unique<ModeTab> (static_cast<Mode> (m));
        tab->onClick = [this, m]
        {
            owner.switchMode (static_cast<Mode> (m));
            if (comparing)
                setComparing (false);
        };
        tab->setTooltip (lucky::tips::mode (static_cast<Mode> (m)));
        addAndMakeVisible (*tab);
    }

    lucky::setUpMenuButton (menuButton);
    menuButton.onClick = [this] { showMenu(); };
    addAndMakeVisible (menuButton);
    labButton.onClick = [this] { toggleLab (! labView); };
    addAndMakeVisible (labButton);

    addAndMakeVisible (liveView);
    addAndMakeVisible (hitView);

    thresholdGlow.reductionSource = [this] { return lucky::LiveView::recentReductionDb (owner.getEngine(), owner.getSampleRate(), glowWindowSeconds); };
    addAndMakeVisible (thresholdGlow);

    for (int c = 0; c < numControls; ++c)
    {
        auto& knob = knobs[static_cast<size_t> (c)];
        const auto control = static_cast<Control> (c);
        knob.onGestureStart = [this, control]
        {
            auto& id = gestureIds[static_cast<size_t> (control)];
            id = parameterIdFor (control);
            owner.getParameters().getParameter (id)->beginChangeGesture();
            if (control == release)
                owner.getParameters().getParameter (LuckyCompressorProcessor::autoReleaseId)->beginChangeGesture();
        };
        knob.onGestureEnd = [this, control]
        {
            auto& id = gestureIds[static_cast<size_t> (control)];
            if (id.isNotEmpty())
                owner.getParameters().getParameter (id)->endChangeGesture();
            id.clear();
            if (control == release)
                owner.getParameters().getParameter (LuckyCompressorProcessor::autoReleaseId)->endChangeGesture();
        };
        knob.onChange = [this, control] (float value) { setKnobValue (control, value); };
        addAndMakeVisible (knob);
    }
    knobs[amount].setTooltip ("Threshold: the level where it starts compressing. Turn it left to compress more of your sound.");
    knobs[makeup].setTooltip ("Make-up: turns the compressed sound up (or down) before it's mixed with the original. "
                              "Compare plays the original at the same loudness.");
    mixTabs.setTooltips ({ "Mix: crossfade between the original and the compressed sound. Lower it to bring the hits' punch back "
                           "while keeping the quiet parts lifted (parallel compression).",
                           "Blend: the original stays at 0 dB and the knob adds the compressed sound underneath, as in New York "
                           "style parallel compression." });
    mixTabs.onChoose = [this] (int index)
    {
        setParameter (LuckyCompressorProcessor::mixModeId, static_cast<float> (index));
        sync();
    };
    addAndMakeVisible (mixTabs);

    eyeButton.onClick = [this] { eyeClicked(); };
    addAndMakeVisible (eyeButton);
    compareButton.setTooltip ("Compare: hear your sound without compression, at the same loudness.");
    compareButton.onClick = [this] { setComparing (! comparing); };
    addAndMakeVisible (compareButton);
    addChildComponent (compareNotice);
    menuButton.setTooltip ("Menu: window size, the info bar and the prompts.");
    addChildComponent (infoBar);
    infoBar.setVisible (settings->getBool (showInfoBarKey, true));

    labView = owner.getInstanceView().labOpen;
    showLabState();
    setReductionShown (settings->getBool (showReductionKey, false));
    hitView.onColourChosen = [this] (float percent)
    {
        setParameter (LuckyCompressorProcessor::colourId, percent);
        sync();
    };
    hitView.onPlayHit = [this]
    {
        owner.playTestHit();
        hitView.flashHit();
    };
    sync();
    startTimerHz (30);
}

LuckyCompressorView::~LuckyCompressorView()
{
    owner.setLabColour (false);
}

void LuckyCompressorView::setParameter (const juce::String& id, float value)
{
    auto* parameter = owner.getParameters().getParameter (id);
    parameter->beginChangeGesture();
    parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
    parameter->endChangeGesture();
}

void LuckyCompressorView::setComparing (bool on)
{
    setParameter (LuckyCompressorProcessor::bypassId, on ? 1.0f : 0.0f);
    sync();
}

void LuckyCompressorView::setKnobValue (Control control, float value)
{
    const auto set = [this] (const juce::String& id, float v)
    {
        auto* parameter = owner.getParameters().getParameter (id);
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (v));
    };

    if (control == release)
    {
        set (LuckyCompressorProcessor::autoReleaseId, value < 0.0f ? 1.0f : 0.0f);
        if (value >= 0.0f)
            set (LuckyCompressorProcessor::releaseId, value);
    }
    else
    {
        set (parameterIdFor (control), value);
    }
    sync();
}

juce::String LuckyCompressorView::parameterIdFor (Control control) const
{
    switch (control)
    {
        case amount: return LuckyCompressorProcessor::thresholdId;
        case ratio: return LuckyCompressorProcessor::ratioId;
        case attack: return LuckyCompressorProcessor::attackId;
        case release: return LuckyCompressorProcessor::releaseId;
        case makeup: return LuckyCompressorProcessor::makeupId;
        case mix: return owner.isBlendMode() ? LuckyCompressorProcessor::blendId : LuckyCompressorProcessor::mixId;
        case numControls: break;
    }
    return {};
}

float LuckyCompressorView::releaseSeconds() const
{
    const auto& engine = owner.getEngine();
    return engine.isHearingAudio() ? engine.getReleaseSeconds() : hitView.getReleaseSeconds();
}

void LuckyCompressorView::applyMode (Mode mode)
{
    shownMode = mode;
    shownAutoCaption.reset();
    for (auto& tab : tabs)
        tab->setToggleState (tab->mode == mode, juce::dontSendNotification);

    knobs[amount].setSpec (amountSpec (mode, labView));
    knobs[ratio].setSpec (ratioSpec (mode, labView));
    knobs[attack].setSpec (forView (attackSpec (mode), labView));
    knobs[release].setSpec (forView (releaseSpec (mode), labView));
    knobs[makeup].setSpec (makeupSpec());
    const auto clean = mode == Mode::clean;
    const juce::String eachRange (" Switch modes to see each one's range on this dial.");
    knobs[attack].setTooltip ("Attack: how fast it clamps down on a hit. Slower lets the front of each hit through, for more punch."
                              + (clean ? " FET reaches 20 " + format::micro + "s to 0.8 ms, VCA 0.1 to 30 ms, and Opto is fixed at 10 ms." + eachRange
                                       : mode == Mode::opto ? juce::String (" Opto's is fixed at 10 ms.") : juce::String()));
    knobs[release].setTooltip ("Release: how fast it lets go after a hit. Faster brings the quiet parts back up sooner; slower sounds smoother."
                               + (clean ? " FET reaches 50 ms to 1.1 s, VCA 0.1 to 1.2 s or Auto, and Opto follows the music." + eachRange
                                        : mode == Mode::opto ? juce::String (" Opto's follows the music.") : juce::String()));
    knobs[ratio].setTooltip ("Ratio: how hard it pushes down above the threshold. At 4:1, every 4 dB over comes out as 1 dB."
                             + (mode == Mode::opto ? juce::String (" Opto's is fixed at about 3:1, with a soft knee.") : juce::String()));
    applyAccent();
}

juce::Colour LuckyCompressorView::accent() const
{
    return comparing ? lucky::theme::greyedOut : lucky::theme::modeColour (shownMode.value_or (Mode::clean));
}

void LuckyCompressorView::applyAccent()
{
    const auto colourNow = accent();
    for (auto& knob : knobs)
        knob.setColour (colourNow);
    mixTabs.setColour (colourNow);
    compareNotice.setVisible (comparing);
    liveView.setColour (colourNow);
    hitView.setColour (colourNow);
    thresholdGlow.setColour (colourNow);
    thresholdGlow.setActive (! comparing);
    labButton.colour = colourNow;
    labButton.repaint();
    eyeButton.setColour (colourNow);
    compareButton.setColour (lucky::theme::modeColour (shownMode.value_or (Mode::clean)));
    for (auto& tab : tabs)
    {
        tab->comparing = comparing;
        tab->repaint();
    }
    repaint();
}

void LuckyCompressorView::sync()
{
    const auto mode = owner.getMode();
    if (shownMode != mode)
        applyMode (mode);

    const auto controls = modes::constrain (mode, owner.getControls());
    const auto detector = owner.getDetectorSettings();
    if (labView)
    {
        hitView.update (detector, lucky::example_hit::windowSeconds, owner.getBlend(), owner.getColour());
        hitView.setColourAmount (owner.getParameters().getRawParameterValue (LuckyCompressorProcessor::colourId)->load(), mode != Mode::clean);
    }
    knobs[makeup].setValue (owner.getParameters().getRawParameterValue (LuckyCompressorProcessor::makeupId)->load());
    const auto blendMode = owner.isBlendMode();
    if (shownBlendMode != blendMode)
    {
        shownBlendMode = blendMode;
        knobs[mix].setSpec (blendMode ? blendSpec (*owner.getParameters().getParameter (LuckyCompressorProcessor::blendId)) : mixSpec());
        mixTabs.setChosen (blendMode ? 1 : 0);
    }
    knobs[mix].setValue (owner.getParameters().getRawParameterValue (blendMode ? LuckyCompressorProcessor::blendId : LuckyCompressorProcessor::mixId)->load());

    knobs[amount].setValue (controls.thresholdDb);
    knobs[ratio].setValue (controls.ratio);
    knobs[attack].setValue (controls.attackMs);
    if (mode == Mode::opto)
        knobs[release].setValue (releaseSeconds());
    else if (mode == Mode::vca && controls.autoRelease)
        knobs[release].setValue (-1.0f);
    else
        knobs[release].setValue (controls.releaseMs);

    if (const auto autoCaption = controls.autoRelease ? format::approx + " " + format::time (releaseSeconds() * 1000.0f) + " now" : juce::String();
        mode == Mode::vca && shownAutoCaption != autoCaption)
    {
        shownAutoCaption = autoCaption;
        auto releaseSpecNow = knobs[release].getSpec();
        releaseSpecNow.caption = [autoCaption] (float) { return autoCaption; };
        releaseSpecNow.heldCaption = nullptr;
        if (labView)
            releaseSpecNow.heldCaption = [autoCaption] (float ms) { return autoCaption.isNotEmpty() ? autoCaption : lucky::tips::releaseWord (ms); };
        knobs[release].setSpec (releaseSpecNow);
    }

    const auto& parameters = owner.getParameters();
    if (const auto comparingNow = parameters.getRawParameterValue (LuckyCompressorProcessor::bypassId)->load() > 0.5f; comparing != comparingNow)
    {
        comparing = comparingNow;
        applyAccent();
    }
    if (comparing)
        updateCompareNotice();
    compareButton.setOn (comparing);
    liveView.setThreshold (detector.thresholdDb);
    if (owner.getInstanceView().labOpen != labView)
        setLabView (owner.getInstanceView().labOpen);
}

void LuckyCompressorView::timerCallback()
{
    sync();
    if (reductionShown)
        repaint (reductionNumberArea());
}

juce::Rectangle<int> LuckyCompressorView::stripArea() const
{
    return getLocalBounds().withTrimmedBottom (infoBar.isVisible() ? lucky::InfoBar::height : 0).removeFromBottom (stripHeight);
}

juce::Rectangle<int> LuckyCompressorView::controlRowArea() const
{
    return getLocalBounds().withTrimmedTop (topBarHeight).removeFromTop (bottomRowHeight);
}

juce::Rectangle<int> LuckyCompressorView::reductionNumberArea() const
{
    return { eyeButton.getRight() + 10, eyeButton.getY(), 90, eyeButton.getHeight() };
}

void LuckyCompressorView::resized()
{
    auto bounds = getLocalBounds();
    auto top = bounds.removeFromTop (topBarHeight);
    menuButton.setBounds (top.removeFromRight (menuWidth));
    top.removeFromRight (1);
    top.removeFromLeft (brandWidth + 1);
    const auto tabWidth = top.getWidth() / lucky::numModes;
    for (int m = lucky::numModes; --m >= 0;)
        tabs[static_cast<size_t> (m)]->setBounds (m == 0 ? top : top.removeFromRight (tabWidth));

    auto row = bounds.removeFromTop (bottomRowHeight).reduced (20, 0);
    if (infoBar.isVisible())
        infoBar.setBounds (bounds.removeFromBottom (lucky::InfoBar::height));
    auto strip = bounds.removeFromBottom (stripHeight);
    if (labView)
    {
        liveView.setBounds (bounds.removeFromLeft (juce::roundToInt (static_cast<float> (bounds.getWidth()) * liveShare)));
        bounds.removeFromLeft (1);
        hitView.setBounds (bounds);
    }

    labButton.setBounds (row.withSizeKeepingCentre (labButton.getIdealWidth(), LabButton::height));
    eyeButton.setBounds (row.removeFromLeft (eyeButton.getIdealWidth()).withSizeKeepingCentre (eyeButton.getIdealWidth(), lucky::PillToggle::height));
    compareButton.setBounds (row.removeFromRight (compareButton.getIdealWidth()).withSizeKeepingCentre (compareButton.getIdealWidth(), lucky::PillToggle::height));

    thresholdGlow.setBounds (strip);
    compareNotice.setBounds (strip);
    strip.removeFromTop (14);
    const auto cellWidth = strip.getWidth() / numControls;
    for (auto& knob : knobs)
        knob.setBounds (strip.removeFromLeft (cellWidth).withHeight (Knob::labelHeight + Knob::dialSize + Knob::captionHeight + 6));
    const auto& dialKnob = knobs[amount].getBounds();
    thresholdGlow.setDial ({ static_cast<float> (dialKnob.getCentreX() - thresholdGlow.getX()),
                              static_cast<float> (dialKnob.getY() + Knob::labelHeight + Knob::dialSize / 2 - thresholdGlow.getY()) },
                            thresholdGlowRadius);
    mixTabs.setBounds (knobs[mix].getBounds().withHeight (Knob::labelHeight + 4).withSizeKeepingCentre (130, Knob::labelHeight + 4));
}

void LuckyCompressorView::paint (juce::Graphics& g)
{
    using namespace lucky;
    g.fillAll (theme::background);

    const auto top = getLocalBounds().removeFromTop (topBarHeight);
    g.setColour (theme::topBar);
    g.fillRect (top);
    g.setColour (theme::background);
    g.fillRect (top.getX() + brandWidth, top.getY(), 1, top.getHeight());
    g.fillRect (menuButton.getX() - 1, top.getY(), 1, top.getHeight());

    const auto colourOfMode = accent();
    const auto logo = juce::Rectangle<float> (16.0f, (float) (topBarHeight - 28) * 0.5f, 28.0f, 28.0f);
    ripple::paint (g, logo, colourOfMode);
    g.setColour (theme::text);
    g.setFont (theme::labelFont (17.0f).withStyle ("Bold"));
    g.drawText ("LUCKY COMPRESSOR", juce::Rectangle<int> (54, 0, brandWidth - 58, topBarHeight), juce::Justification::centredLeft);

    const auto strip = stripArea();
    g.setColour (theme::strip);
    g.fillRect (strip);

    const auto row = controlRowArea();
    g.setColour (theme::strip);
    g.fillRect (row);
    g.setColour (theme::background);
    g.fillRect (row.withHeight (1));
    g.setColour (theme::outline);
    g.fillRect (row.withTop (row.getBottom() - 1));
    g.fillRect (strip.withHeight (1));
    if (labView)
    {
        g.setColour (theme::strip);
        g.fillRect (liveView.getRight(), liveView.getY(), 1, liveView.getHeight());
    }
    if (reductionShown)
    {
        const auto reduction = LiveView::recentReductionDb (owner.getEngine(), owner.getSampleRate(), readoutWindowSeconds);
        g.setColour (theme::text);
        g.setFont (theme::labelFont (12.0f));
        g.drawText ((reduction > 0.05f ? format::minus : juce::String()) + juce::String (reduction, 1) + " dB", reductionNumberArea(),
                    juce::Justification::centredLeft);
    }
}

void LuckyCompressorView::showMenu()
{
    juce::PopupMenu menu;
    menu.addSectionHeader (juce::String ("Lucky Compressor v") + JucePlugin_VersionString);
    if (addWindowSizeMenu)
        addWindowSizeMenu (menu);
    menu.addSeparator();
    menu.addItem ("Show info bar", true, infoBar.isVisible(), [this] { setInfoBarShown (! infoBar.isVisible()); });
    menu.addItem ("Explain the Lab", true, settings->getBool (explainLabKey, true),
                  [this] { settings->setBool (explainLabKey, ! settings->getBool (explainLabKey, true)); });
    menu.addItem ("Ask before showing GR", true, settings->getBool (askBeforeReductionKey, true),
                  [this] { settings->setBool (askBeforeReductionKey, ! settings->getBool (askBeforeReductionKey, true)); });
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&menuButton));
}

void LuckyCompressorView::showLabState()
{
    hitView.setVisible (labView);
    liveView.setVisible (labView);
    labButton.setToggleState (labView, juce::dontSendNotification);
    labButton.setTooltip (labView ? "The Lab: close it to mix by ear" : "The Lab: explore how your settings work, try them on a test snare and hear each classic's tone.");
    owner.setLabColour (labView);
}

void LuckyCompressorView::setLabView (bool on)
{
    labView = on;
    owner.getInstanceView().labOpen = on;
    showLabState();
    if (shownMode)
        applyMode (*shownMode);
    if (onBaseHeightChanged)
        onBaseHeightChanged (getBaseHeight());
    resized();
    sync();
    repaint();
}

void LuckyCompressorView::toggleLab (bool on)
{
    setLabView (on);
    auto& instance = owner.getInstanceView();
    if (! on || instance.explainedLab || ! settings->getBool (explainLabKey, true))
        return;

    instance.explainedLab = true;
    const juce::Component::SafePointer<LuckyCompressorView> safe (this);
    auto prompt = std::make_unique<lucky::Prompt> (
        lucky::theme::modeColour (owner.getMode()), lucky::Prompt::lab(),
        [safe] (bool, bool dontShowAgain)
        {
            if (safe != nullptr && dontShowAgain)
                safe->settings->setBool (explainLabKey, false);
        });
    juce::CallOutBox::launchAsynchronously (std::move (prompt), getLabButtonArea(), this);
}

void LuckyCompressorView::setInfoBarShown (bool shown)
{
    settings->setBool (showInfoBarKey, shown);
    infoBar.setVisible (shown);
    if (onBaseHeightChanged)
        onBaseHeightChanged (getBaseHeight());
    resized();
    repaint();
}

void LuckyCompressorView::updateCompareNotice()
{
    const auto match = owner.getCompareMatch();
    if (! match)
    {
        compareNotice.setBody ("Your sound without compression. It matches the compressed loudness once it has heard some audio.");
        return;
    }
    const auto amount = juce::String (std::abs (match->gainDb), 1) + " dB";
    if (match->limited)
        compareNotice.setBody ("Your sound without compression, turned up " + amount
                               + ": as far as it goes without clipping, so it may sound a little quieter.");
    else if (std::abs (match->gainDb) < 0.1f)
        compareNotice.setBody ("Your sound without compression, already as loud as the compressed sound.");
    else
        compareNotice.setBody ("Your sound without compression, turned " + juce::String (match->gainDb > 0.0f ? "up " : "down ") + amount
                               + " to match the compressed loudness.");
}

void LuckyCompressorView::setReductionShown (bool shown)
{
    reductionShown = shown;
    eyeButton.setOn (shown);
    eyeButton.setTooltip (shown ? "Gain reduction (GR): hide the number" : "Gain reduction (GR): show how much it's compressing, as a number");
    settings->setBool (showReductionKey, shown);
    repaint (reductionNumberArea());
}

void LuckyCompressorView::eyeClicked()
{
    auto& instance = owner.getInstanceView();
    if (reductionShown || instance.askedAboutGainReduction || ! settings->getBool (askBeforeReductionKey, true))
    {
        setReductionShown (! reductionShown);
        return;
    }

    instance.askedAboutGainReduction = true;
    const juce::Component::SafePointer<LuckyCompressorView> safe (this);
    auto prompt = std::make_unique<lucky::Prompt> (
        lucky::theme::modeColour (owner.getMode()), lucky::Prompt::revealGainReduction(),
        [safe] (bool show, bool dontAskAgain)
        {
            if (safe == nullptr)
                return;
            if (dontAskAgain)
                safe->settings->setBool (askBeforeReductionKey, false);
            if (show)
                safe->setReductionShown (true);
        });
    juce::CallOutBox::launchAsynchronously (std::move (prompt), getReductionButtonArea(), this);
}

LuckyCompressorEditor::LuckyCompressorEditor (LuckyCompressorProcessor& processorToEdit)
    : ScaledEditor (processorToEdit, LuckyCompressorView::baseWidth, LuckyCompressorView::labHeight), view (processorToEdit)
{
    view.addWindowSizeMenu = [this] (juce::PopupMenu& menu) { ScaledEditor::addWindowSizeMenu (menu); };
    setView (view);
    setBaseHeight (view.getBaseHeight());
    view.onBaseHeightChanged = [this] (int height) { setBaseHeight (height); };
}
