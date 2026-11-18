#pragma once

#include "ModeColours.h"
#include "dsp/ExampleHit.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace lucky
{

/** The test snare panel: a test snare through the current settings, drawn as a real waveform (each cycle visible, on a dB scale)
    on a measuring grid, so it reads as a test bench rather than your audio: input faint, output solid, the
    threshold, and the gain-reduction line. */
class HitView final : public juce::Component
{
public:
    static constexpr float rangeDb = 54.0f;
    static constexpr float reductionRangeDb = 24.0f;
    static constexpr int headerHeight = 42;
    /** Room under the plot for the time ruler. */
    static constexpr int footerHeight = 30;
    static constexpr double reductionSmoothingSeconds = 0.006;
    static constexpr double rulerStepMs = 100.0;
    static constexpr double rulerLabelEveryMs = 200.0;

    HitView();

    /** Re-runs the hit if the settings, blend or window changed. */
    void update (const DetectorSettings&, double windowSeconds, Blend, const ColourSettings&);

    void setColour (juce::Colour);

    /** The detector's release when the example hit lets go, for when no audio is playing. */
    float getReleaseSeconds() const noexcept { return trace.releaseSeconds; }

    /** Called when the test hit button is clicked. */
    std::function<void()> onPlayHit;

    /** Lights the PLAY button briefly. */
    void flashHit();

    /** Shows, for a moment, what Colour adds to the snare at its loudest: the second and third harmonics in dB below
        the hit. The waveform can't show tone (harmonics 30 dB down barely move it), so this does. */
    void revealColour();

    /** The Colour steps (Off, 1×, 5×, 20×), as Colour amounts in %. */
    static constexpr std::array<float, 4> colourSteps { 0.0f, 100.0f, 500.0f, 2000.0f };
    static constexpr double colourHoverFadeDelaySeconds = 1.0;

    /** Called with the Colour amount (%) of the step clicked. */
    std::function<void (float percent)> onColourChosen;

    /** Shows the step nearest the Colour amount (%); hides the steps in modes without colour. */
    void setColourAmount (float percent, bool available);

    static constexpr double colourShownSeconds = 2.0, colourFadeSeconds = 0.4;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    /** "▶ PLAY": plays the test snare through the compressor. */
    struct HitButton final : juce::Component, juce::SettableTooltipClient, private juce::Timer
    {
        static constexpr int flashMs = 250;
        static constexpr float playWidth = 18.0f;

        HitButton();
        int getIdealWidth() const;
        void flash();
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void timerCallback() override;
        static juce::FontOptions font() { return theme::labelFont (11.0f).withStyle ("Bold"); }

        std::function<void()> onClick;
        juce::Colour colour = theme::accent;
        const juce::String text { "PLAY" };
        bool lit = false;
    };

    /** The measuring grid behind the hit: a dotted line every rulerStepMs. */
    void paintBench (juce::Graphics&, juce::Rectangle<float> area) const;

    /** "COLOUR | OFF 1× 5× 20×" in one outlined pill: the chosen step is filled in the mode's colour. Hovering it
        keeps the harmonics panel showing. */
    struct ColourSteps final : juce::Component, juce::SettableTooltipClient
    {
        static constexpr float labelWidth = 62.0f, stepWidth = 34.0f;

        ColourSteps();
        int getIdealWidth() const { return static_cast<int> (labelWidth + stepWidth * static_cast<float> (colourSteps.size()) + 8.0f); }
        void paint (juce::Graphics&) override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseEnter (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;

        std::function<void (int index)> onChoose;
        std::function<void (bool hovered)> onHover;
        int chosen = 1;
        juce::Colour colour = theme::accent;

    private:
        juce::Rectangle<float> stepArea (int index) const;
        int stepAt (juce::Point<float>) const;
    };

    /** The harmonics panel, in the bottom right of the plot (clear of the gain-reduction line), faded by alpha. */
    void paintColour (juce::Graphics&, juce::Rectangle<float> area, float alpha) const;
    float colourAlpha() const;

    HitTrace trace;
    DetectorSettings shownSettings;
    double shownWindow = 0.0;
    Blend shownBlend;
    ColourSettings shownColour;
    Colour::Harmonics harmonics;
    double colourShownUntil = 0.0;
    bool colourHovered = false;
    juce::TimedCallback colourFade { [this]
                                     {
                                         repaint();
                                         if (colourAlpha() <= 0.0f)
                                             colourFade.stopTimer();
                                     } };
    juce::Colour colour = theme::accent;
    HitButton hitButton;
    InfoDot info;
    ColourSteps colourControl;
};

} // namespace lucky
