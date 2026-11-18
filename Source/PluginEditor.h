#pragma once

#include "PluginProcessor.h"
#include "ui/CompareNotice.h"
#include "ui/PillToggle.h"
#include "ui/HitView.h"
#include "ui/LiveView.h"
#include "ui/ThresholdGlow.h"
#include "ui/ModeColours.h"

/** The editor's content at its base size; the editor scales it to the window. */
class LuckyCompressorView final : public juce::Component,
                            private juce::Timer
{
public:
    static constexpr int baseWidth = 900;
    /** Height at base size without the Lab (top bar, the row with GR, THE LAB and Compare, and the knobs), and with
        it, when the Lab opens below that row and the knobs move to the bottom (grey, dark, grey, like Lucky Reverb). */
    static constexpr int compactHeight = 52 + 158 + 44, labHeight = 600;

    explicit LuckyCompressorView (LuckyCompressorProcessor&);
    ~LuckyCompressorView() override;

    /** The view's height at base size now. */
    int getBaseHeight() const noexcept { return labView ? labHeight : compactHeight; }

    /** Called when opening or closing the Lab changes the view's height. */
    std::function<void (int height)> onBaseHeightChanged;

    /** Adds the editor's Window size items to the ••• menu. */
    std::function<void (juce::PopupMenu&)> addWindowSizeMenu;

    /** Brings everything up to date with the processor now, instead of on the next timer tick. */
    void sync();

    void paint (juce::Graphics&) override;
    void resized() override;

    /** Opens or closes the Lab below the row: your sound and the test snare with its Colour steps (which only apply
        while it is open), plus the hardware readouts and words on the dials. Resizes the window to fit. */
    void setLabView (bool);

    /** The GR button's area in this view, where the prompt that asks before showing the number points. */
    juce::Rectangle<int> getReductionButtonArea() const { return eyeButton.getBounds(); }

    /** THE LAB button's area, where the prompt that explains the Lab points. */
    juce::Rectangle<int> getLabButtonArea() const { return labButton.getBounds(); }

    /** Shows the harmonics readout, as choosing a Colour step does. */
    void revealColour() { hitView.revealColour(); }

private:
    enum Control
    {
        amount,
        makeup,
        attack,
        release,
        ratio,
        mix,
        numControls
    };

    /** A mode tab: a dot in the mode's colour, the name, and an underline when selected. Hovering it shows the mode's
        tip straight away, under the tab. */
    struct ModeTab final : juce::Button
    {
        explicit ModeTab (lucky::Mode);
        /** Greys the dot and underline while comparing with uncompressed: the mode is still chosen, just not heard. */
        bool comparing = false;
        std::function<void (bool hovered)> onHover;
        void paintButton (juce::Graphics&, bool isMouseOver, bool isButtonDown) override;
        void mouseEnter (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override;
        const lucky::Mode mode;
    };

    /** THE LAB, centred in the row under the top bar: a handle for the drawer the Lab opens in below it. A pill tinted in
        the mode's colour with the ripple mark and an arrow: while closed the dot sends out pulsing rings, inviting a
        click, and the arrow points down; open, the tint deepens, the logo's still rings show and the arrow points up. */
    struct LabButton final : juce::Button
    {
        static constexpr double pulseSeconds = 2.4;
        static constexpr int height = 30;

        LabButton();
        int getIdealWidth() const;
        void paintButton (juce::Graphics&, bool isMouseOver, bool isButtonDown) override;
        juce::Colour colour = lucky::theme::accent;
        juce::VBlankAttachment vblank { this, [this] { if (! getToggleState() && isShowing()) repaint(); } };
    };

    void timerCallback() override;
    void applyMode (lucky::Mode);
    void setParameter (const juce::String& id, float value);
    void setComparing (bool);
    /** Shows the mode's tip under its tab straight away, without the usual tooltip delay. */
    void showTip (ModeTab&);
    /** Says, over the knobs, what Compare plays and how loud. */
    void updateCompareNotice();
    /** The mode's colour, or grey while comparing with uncompressed. */
    juce::Colour accent() const;
    void applyAccent();
    void setKnobValue (Control, float value);
    /** The parameter a knob writes to now: the Mix knob writes Blend in Blend mode. */
    juce::String parameterIdFor (Control) const;
    float releaseSeconds() const;
    void showMenu();
    /** Opens or closes the Lab from THE LAB button; the first time in an instance, it explains itself. */
    void toggleLab (bool on);
    /** Shows the Lab's panels, THE LAB button's state and the Colour steps as labView says. */
    void showLabState();
    void eyeClicked();
    void setReductionShown (bool);
    juce::Rectangle<int> stripArea() const;
    /** The row under the top bar: GR, THE LAB and Compare. */
    juce::Rectangle<int> controlRowArea() const;
    /** Where the gain-reduction number shows, right of the GR button, while revealed. */
    juce::Rectangle<int> reductionNumberArea() const;

    LuckyCompressorProcessor& owner;
    juce::SharedResourcePointer<lucky::Settings> settings;
    std::array<std::unique_ptr<ModeTab>, lucky::numModes> tabs;
    juce::DrawableButton menuButton { "Menu", juce::DrawableButton::ImageFitted };
    LabButton labButton;
    lucky::LiveView liveView;
    lucky::HitView hitView;
    lucky::ThresholdGlow thresholdGlow;
    std::array<lucky::Knob, numControls> knobs;
    /** The parameter each knob's drag began a gesture on, so it ends the same one even if the mode changes mid-drag. */
    std::array<juce::String, numControls> gestureIds;
    lucky::PillToggle eyeButton { lucky::PillToggle::Icon::eye, "GR" };
    lucky::PillToggle compareButton { lucky::PillToggle::Icon::ear, "COMPARE", true };
    lucky::CompareNotice compareNotice;
    lucky::LabelTabs mixTabs { LuckyCompressorProcessor::mixModes };
    std::optional<bool> shownBlendMode;
    juce::TooltipWindow tooltips { this, 500 };
    std::optional<lucky::Mode> shownMode;
    /** The VCA Auto release caption the release knob shows, so its spec is only rebuilt when the text changes. */
    std::optional<juce::String> shownAutoCaption;
    bool labView = false, comparing = false, reductionShown = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LuckyCompressorView)
};

class LuckyCompressorEditor final : public lucky::ScaledEditor
{
public:
    explicit LuckyCompressorEditor (LuckyCompressorProcessor&);

    /** The view at base size, for snapshots. */
    LuckyCompressorView& getView() noexcept { return view; }

private:
    LuckyCompressorView view;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LuckyCompressorEditor)
};
