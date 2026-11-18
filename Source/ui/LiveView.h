#pragma once

#include "ModeColours.h"
#include "dsp/CompressorEngine.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace lucky
{

/** The Lab's view of the last few seconds of audio: the input faint under the compressed sound (before make-up),
    the threshold dashed and gain reduction as a white line from the top. */
class LiveView final : public juce::Component
{
public:
    static constexpr double shownSeconds = 4.0;
    static constexpr float rangeDb = 54.0f;
    static constexpr float reductionRangeDb = 24.0f;
    static constexpr int headerHeight = 42;
    /** Width of one slice of history, in pixels at base size. */
    static constexpr float columnWidth = 1.0f;
    /** How fast a drawn envelope may fall from one column to the next; real decays are slower. */
    static constexpr float fallDbPerColumn = 4.0f;

    LiveView (const CompressorEngine&, std::function<double()> sampleRate);

    /** The deepest gain reduction (dB) the engine's meters hold for the last few seconds' worth given. */
    static float recentReductionDb (const CompressorEngine&, double sampleRate, double seconds);

    void setColour (juce::Colour);
    void setThreshold (float db);

    void paint (juce::Graphics&) override;

private:
    const CompressorEngine& engine;
    std::function<double()> sampleRate;
    juce::Colour colour = theme::accent;
    float thresholdDb = -24.0f;
    juce::VBlankAttachment vblank { this, [this] { if (isShowing()) repaint(); } };
};

} // namespace lucky
