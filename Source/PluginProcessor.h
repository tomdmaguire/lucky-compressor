#pragma once

#include "dsp/CompressorEngine.h"
#include "dsp/Modes.h"
#include <juce_audio_processors/juce_audio_processors.h>

class LuckyCompressorProcessor final : public juce::AudioProcessor,
                                 private juce::Thread
{
public:
    /** How much new sound, at the start, triggers a fresh Compare match prediction (until the history is full). */
    static constexpr double matchRefreshSeconds = 0.25;
    /** Compare's match is predicted at most this often (of wall time, or of audio when rendering offline) while
        settings move, since each prediction replays 3 s of audio. */
    static constexpr double matchIntervalSeconds = 0.05;

    static inline const juce::String modeId { "mode" };
    static inline const juce::String thresholdId { "threshold" };
    static inline const juce::String ratioId { "ratio" };
    static inline const juce::String attackId { "attack" };
    static inline const juce::String releaseId { "release" };
    static inline const juce::String autoReleaseId { "autoRelease" };
    static inline const juce::String bypassId { "bypass" };
    static inline const juce::String mixId { "mix" };
    static inline const juce::String mixModeId { "mixMode" };
    static inline const juce::String blendId { "blend" };
    static inline const juce::String colourId { "colour" };
    static inline const juce::String makeupId { "output" };
    static inline const juce::StringArray mixModes { "Mix", "Blend" };
    /** Blend at or below this is silent (−∞), as in Lucky Reverb. */
    static constexpr float blendSilentDb = -60.0f;
    static constexpr float minMakeupDb = -24.0f, maxMakeupDb = 24.0f;

    LuckyCompressorProcessor();
    ~LuckyCompressorProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    /** Message thread: switches mode, saving the current controls for the old mode and loading the new mode's. */
    void switchMode (lucky::Mode);

    lucky::Mode getMode() const noexcept;

    /** The controls as the host parameters hold them now. */
    lucky::Controls getControls() const noexcept;

    /** The detector settings the current mode and controls resolve to. */
    lucky::DetectorSettings getDetectorSettings() const noexcept { return lucky::modes::resolve (getMode(), getControls()); }

    /** The tone Colour adds in the current mode: the hardware's own amount (1×), or the Lab's Colour step while the
        Lab is open. */
    lucky::ColourSettings getColour() const noexcept
    {
        return { getMode(), labColour.load() ? colourParameter->load() / 100.0f : 1.0f, getDetectorSettings().thresholdDb };
    }

    /** Colour's steps are for exploring in the Lab: they apply only while an editor shows the Lab, and closing it
        goes back to the hardware's own amount. */
    void setLabColour (bool inLab) noexcept { labColour.store (inLab); }

    /** The compressed signal's make-up gain (linear), applied before Mix or Blend. */
    float getMakeupGain() const noexcept { return juce::Decibels::decibelsToGain (makeupParameter->load()); }

    /** True when the dry signal stays at 0 dB and Blend adds the compressed one; false for a Mix crossfade. */
    bool isBlendMode() const noexcept { return mixModeParameter->load() > 0.5f; }

    /** How the compressed signal is combined with the dry one, from the Mix or Blend control. */
    lucky::Blend getBlend() const noexcept
    {
        return isBlendMode() ? lucky::Blend::added (blendParameter->load(), blendSilentDb) : lucky::Blend::mix (mixParameter->load());
    }

    /** The blend as heard: Mix or Blend with the make-up in its wet part. */
    lucky::Blend getHeardBlend() const noexcept
    {
        auto blend = getBlend();
        blend.wet *= getMakeupGain();
        return blend;
    }

    /** Re-predicts the gain Compare plays your audio at (so it is as loud as the compressed sound) if the settings,
        blend or make-up changed, or while the history is still filling with sound, and returns true if it did.
        Runs on a background thread, and on the audio thread when rendering offline, at most every
        matchIntervalSeconds; tests call it directly. */
    bool updateCompareMatch();

    /** Turns the background match thread's predictions on or off (on by default). Tests and tools turn it off so
        their direct updateCompareMatch() calls never race with it. */
    void setBackgroundMatching (bool shouldMatch) noexcept { backgroundMatching.store (shouldMatch); }

    /** Editor state that belongs to this instance and is saved with the session: whether the Lab is open, and
        whether this instance has already asked before showing gain reduction and explained the Lab (each asks at
        most once per instance; "Don't show again" turns them off for every instance). */
    struct InstanceView
    {
        std::atomic<bool> labOpen { false }, askedAboutGainReduction { false }, explainedLab { false };
    };

    InstanceView& getInstanceView() noexcept { return instanceView; }

    /** How Compare plays your audio now: the gain (dB) that matches it to the compressed sound's loudness, and
        whether turning up stopped short to keep its peaks below -1 dBFS. */
    struct CompareMatch
    {
        float gainDb = 0.0f;
        bool limited = false;
    };

    /** Compare's match, or nothing before it has heard enough audio to predict one. Any thread. */
    std::optional<CompareMatch> getCompareMatch() const noexcept
    {
        if (! compareMatched.load())
            return std::nullopt;
        return CompareMatch { juce::Decibels::gainToDecibels (engine.getUncompressedTarget()), compareLimited.load() };
    }

    /** Message thread: renders the Lab's test hit with the current settings and plays it. */
    void playTestHit();

    const lucky::CompressorEngine& getEngine() const noexcept { return engine; }
    juce::AudioProcessorValueTreeState& getParameters() noexcept { return parameters; }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void run() override;
    void setControls (const lucky::Controls&);

    juce::AudioProcessorValueTreeState parameters;
    lucky::CompressorEngine engine;
    /** What each mode remembers: its controls, its Colour (%, 1× until changed, since each is its own classic's tone),
        and its make-up (dB) and Mix or Blend, which work as a pair (in parallel compression) and belong with that
        mode's settings. */
    struct ModeMemory
    {
        lucky::Controls controls;
        float colour = 100.0f, makeup = 0.0f, mix = 100.0f, mixMode = 0.0f, blend = -12.0f;
    };

    /** The current mode's settings as the parameters hold them now. */
    ModeMemory currentModeMemory() const noexcept;

    /** Guards memory: the editor switches modes on the message thread while hosts may save or load state on others. */
    juce::SpinLock memoryLock;
    std::array<ModeMemory, lucky::numModes> memory;
    std::atomic<float>* modeParameter = nullptr;
    std::atomic<float>* thresholdParameter = nullptr;
    std::atomic<float>* ratioParameter = nullptr;
    std::atomic<float>* attackParameter = nullptr;
    std::atomic<float>* releaseParameter = nullptr;
    std::atomic<float>* autoReleaseParameter = nullptr;
    std::atomic<float>* bypassParameter = nullptr;
    std::atomic<float>* mixParameter = nullptr;
    std::atomic<float>* mixModeParameter = nullptr;
    std::atomic<float>* blendParameter = nullptr;
    std::atomic<float>* colourParameter = nullptr;
    std::atomic<float>* makeupParameter = nullptr;
    std::atomic<bool> labColour { false };
    InstanceView instanceView;
    juce::SpinLock matchLock;
    std::atomic<bool> backgroundMatching { true };
    std::atomic<bool> compareMatched { false }, compareLimited { false };
    std::optional<lucky::DetectorSettings> matchedSettings;
    long long matchedSound = 0;
    lucky::Blend matchedBlend;
    int samplesSinceMatch = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LuckyCompressorProcessor)
};
