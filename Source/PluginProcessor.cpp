#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
const juce::Identifier memoryType { "ModeMemory" };
const juce::Identifier modeProperty { "mode" };
/** Level-match gains sessions saved before level match was replaced by Compare's match; dropped on load. */
const std::array<juce::Identifier, 3> retiredMatchProperties { "matchGainDb", "wetMatchGainDb", "uncompressedMatchGainDb" };
const juce::Identifier labOpenProperty { "labOpen" };
const juce::Identifier askedAboutGainReductionProperty { "askedAboutGainReduction" };
const juce::Identifier explainedLabProperty { "explainedLab" };

/** A log-scaled range, so a knob spends as much travel on 0.1-1 ms as on 10-100 ms. */
juce::NormalisableRange<float> logRange (float start, float end)
{
    return { start, end,
             [] (float s, float e, float proportion) { return s * std::pow (e / s, proportion); },
             [] (float s, float e, float value) { return std::log (value / s) / std::log (e / s); } };
}

juce::String formatMs (float ms, int)
{
    if (ms < 1.0f)
        return juce::String (juce::roundToInt (ms * 1000.0f)) + " us";
    if (ms < 10.0f)
        return juce::String (ms, 1) + " ms";
    if (ms < 1000.0f)
        return juce::String (juce::roundToInt (ms)) + " ms";
    return juce::String (ms / 1000.0f, 2) + " s";
}
} // namespace

LuckyCompressorProcessor::LuckyCompressorProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      juce::Thread ("Lucky Compressor compare match"),
      parameters (*this, nullptr, "LuckyComp" /* Lucky Comp's state type, so sessions saved before the rename still load */, createLayout())
{
    for (int m = 0; m < lucky::numModes; ++m)
        memory[static_cast<size_t> (m)].controls = lucky::modes::defaults (static_cast<lucky::Mode> (m));

    modeParameter = parameters.getRawParameterValue (modeId);
    thresholdParameter = parameters.getRawParameterValue (thresholdId);
    ratioParameter = parameters.getRawParameterValue (ratioId);
    attackParameter = parameters.getRawParameterValue (attackId);
    releaseParameter = parameters.getRawParameterValue (releaseId);
    autoReleaseParameter = parameters.getRawParameterValue (autoReleaseId);
    bypassParameter = parameters.getRawParameterValue (bypassId);
    mixParameter = parameters.getRawParameterValue (mixId);
    mixModeParameter = parameters.getRawParameterValue (mixModeId);
    blendParameter = parameters.getRawParameterValue (blendId);
    colourParameter = parameters.getRawParameterValue (colourId);
    makeupParameter = parameters.getRawParameterValue (makeupId);
    startThread (juce::Thread::Priority::low);
}

LuckyCompressorProcessor::~LuckyCompressorProcessor()
{
    stopThread (2000);
}

void LuckyCompressorProcessor::run()
{
    auto lastPredictionMs = 0.0;
    while (! threadShouldExit())
    {
        const auto now = juce::Time::getMillisecondCounterHiRes();
        if (backgroundMatching.load() && ! isNonRealtime() && now - lastPredictionMs >= matchIntervalSeconds * 1000.0 && updateCompareMatch())
            lastPredictionMs = now;
        wait (15);
    }
}

bool LuckyCompressorProcessor::updateCompareMatch()
{
    const juce::SpinLock::ScopedTryLockType lock (matchLock);
    if (! lock.isLocked())
        return false;

    const auto settings = getDetectorSettings();
    const auto blend = getHeardBlend();
    const auto& matcher = engine.getMatcher();
    const auto sound = matcher.getSoundRecorded();
    const auto full = sound >= matcher.getHistoryLength();
    const auto refresh = ! full && sound - matchedSound >= static_cast<long long> (matchRefreshSeconds * matcher.getSampleRate());
    if (matchedSettings == settings && matchedBlend == blend && ! refresh)
        return false;

    const auto match = matcher.matchCompare (settings, blend);
    if (! match)
        return false;

    engine.setUncompressedTarget (match->gain);
    compareLimited = match->limited;
    compareMatched = true;
    matchedSettings = settings;
    matchedBlend = blend;
    matchedSound = sound;
    return true;
}

juce::AudioProcessorValueTreeState::ParameterLayout LuckyCompressorProcessor::createLayout()
{
    using namespace lucky::modes;
    const auto defaults = lucky::modes::defaults (lucky::Mode::clean);
    const auto dB = juce::AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (
        [] (float v, int) { return juce::String (v, 1) + " dB"; });
    const auto ms = juce::AudioParameterFloatAttributes().withStringFromValueFunction (formatMs);
    const auto ratio = juce::AudioParameterFloatAttributes().withStringFromValueFunction (
        [] (float v, int) { return juce::String (v, v < 10.0f ? 1 : 0) + ":1"; });

    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { modeId, 1 }, "Mode",
                                                              juce::StringArray { "Clean", "FET", "Opto", "VCA" }, 0));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { thresholdId, 1 }, "Threshold",
                                                             juce::NormalisableRange<float> (minThresholdDb, maxThresholdDb), defaults.thresholdDb, dB));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { ratioId, 1 }, "Ratio", logRange (minRatio, maxRatio), defaults.ratio, ratio));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { attackId, 1 }, "Attack", logRange (minAttackMs, maxAttackMs), defaults.attackMs, ms));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { releaseId, 1 }, "Release", logRange (minReleaseMs, maxReleaseMs), defaults.releaseMs, ms));
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { autoReleaseId, 1 }, "Auto release", false));
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { bypassId, 1 }, "Compare with uncompressed", false));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { mixId, 1 }, "Mix", juce::NormalisableRange<float> (0.0f, 100.0f), 100.0f,
                                                             juce::AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (
                                                                 [] (float v, int) { return juce::String (juce::roundToInt (v)) + "%"; })));
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { mixModeId, 1 }, "Mix mode", mixModes, 0));
    const juce::NormalisableRange<float> colourRange (0.0f, lucky::Colour::maxAmount * 100.0f,
                                                     [] (float, float, float p) { return lucky::Colour::amountAt (p) * 100.0f; },
                                                     [] (float, float, float v) { return lucky::Colour::positionOf (v / 100.0f); });
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { colourId, 1 }, "Colour", colourRange, 100.0f,
                                                             juce::AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (
                                                                 [] (float v, int) { return juce::String (v / 100.0f, 2) + "x"; })));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { blendId, 1 }, "Blend",
                                                             juce::NormalisableRange<float> (blendSilentDb, 6.0f, 0.1f, 2.5f), -12.0f,
                                                             juce::AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (
                                                                 [] (float v, int) { return v <= blendSilentDb ? juce::String ("-inf dB") : juce::String (v, 1) + " dB"; })));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { makeupId, 1 }, "Make-up",
                                                             juce::NormalisableRange<float> (minMakeupDb, maxMakeupDb, 0.1f), 0.0f, dB));
    return layout;
}

void LuckyCompressorProcessor::prepareToPlay (double sampleRate, int)
{
    const juce::SpinLock::ScopedLockType lock (matchLock);
    engine.setSettings (getDetectorSettings());
    engine.setBlend (getBlend());
    engine.setColour (getColour());
    engine.setMakeup (getMakeupGain());
    engine.prepare (sampleRate);
    samplesSinceMatch = static_cast<int> (matchIntervalSeconds * sampleRate);
    matchedSound = 0;
}

bool LuckyCompressorProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

lucky::Mode LuckyCompressorProcessor::getMode() const noexcept
{
    return static_cast<lucky::Mode> (juce::jlimit (0, lucky::numModes - 1, juce::roundToInt (modeParameter->load())));
}

lucky::Controls LuckyCompressorProcessor::getControls() const noexcept
{
    return { thresholdParameter->load(), ratioParameter->load(), attackParameter->load(), releaseParameter->load(),
             autoReleaseParameter->load() > 0.5f };
}

void LuckyCompressorProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    for (auto ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    engine.setSettings (getDetectorSettings());
    engine.setBypass (bypassParameter->load() > 0.5f);
    engine.setBlend (getBlend());
    engine.setMakeup (getMakeupGain());
    engine.setColour (getColour());
    engine.process (buffer);

    if (isNonRealtime())
    {
        samplesSinceMatch = std::min (samplesSinceMatch + buffer.getNumSamples(), std::numeric_limits<int>::max() / 2);
        if (samplesSinceMatch >= static_cast<int> (matchIntervalSeconds * getSampleRate()) && updateCompareMatch())
            samplesSinceMatch = 0;
    }
}

void LuckyCompressorProcessor::setControls (const lucky::Controls& controls)
{
    const auto set = [this] (const juce::String& id, float value)
    {
        auto* parameter = parameters.getParameter (id);
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
        parameter->endChangeGesture();
    };
    set (thresholdId, controls.thresholdDb);
    set (ratioId, controls.ratio);
    set (attackId, controls.attackMs);
    set (releaseId, controls.releaseMs);
    set (autoReleaseId, controls.autoRelease ? 1.0f : 0.0f);
}

LuckyCompressorProcessor::ModeMemory LuckyCompressorProcessor::currentModeMemory() const noexcept
{
    return { lucky::modes::constrain (getMode(), getControls()), colourParameter->load(), makeupParameter->load(),
             mixParameter->load(), mixModeParameter->load(), blendParameter->load() };
}

void LuckyCompressorProcessor::switchMode (lucky::Mode mode)
{
    const auto current = getMode();
    if (mode == current)
        return;

    ModeMemory next;
    {
        const juce::SpinLock::ScopedLockType lock (memoryLock);
        memory[static_cast<size_t> (current)] = currentModeMemory();
        next = memory[static_cast<size_t> (mode)];
    }
    const auto set = [this] (const juce::String& id, float value)
    {
        auto* parameter = parameters.getParameter (id);
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
        parameter->endChangeGesture();
    };
    set (modeId, static_cast<float> (mode));
    setControls (next.controls);
    set (colourId, next.colour);
    set (makeupId, next.makeup);
    set (mixId, next.mix);
    set (mixModeId, next.mixMode);
    set (blendId, next.blend);
}

void LuckyCompressorProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = parameters.copyState();
    state.removeChild (state.getChildWithName (memoryType), nullptr);

    std::array<ModeMemory, lucky::numModes> saved;
    {
        const juce::SpinLock::ScopedLockType lock (memoryLock);
        memory[static_cast<size_t> (getMode())] = currentModeMemory();
        saved = memory;
    }
    for (int m = 0; m < lucky::numModes; ++m)
    {
        const auto& c = saved[static_cast<size_t> (m)].controls;
        juce::ValueTree entry (memoryType);
        entry.setProperty (modeProperty, m, nullptr);
        entry.setProperty (thresholdId, c.thresholdDb, nullptr);
        entry.setProperty (ratioId, c.ratio, nullptr);
        entry.setProperty (attackId, c.attackMs, nullptr);
        entry.setProperty (releaseId, c.releaseMs, nullptr);
        entry.setProperty (autoReleaseId, c.autoRelease, nullptr);
        entry.setProperty (colourId, saved[static_cast<size_t> (m)].colour, nullptr);
        entry.setProperty (makeupId, saved[static_cast<size_t> (m)].makeup, nullptr);
        entry.setProperty (mixId, saved[static_cast<size_t> (m)].mix, nullptr);
        entry.setProperty (mixModeId, saved[static_cast<size_t> (m)].mixMode, nullptr);
        entry.setProperty (blendId, saved[static_cast<size_t> (m)].blend, nullptr);
        state.appendChild (entry, nullptr);
    }
    state.setProperty (labOpenProperty, instanceView.labOpen.load(), nullptr);
    state.setProperty (askedAboutGainReductionProperty, instanceView.askedAboutGainReduction.load(), nullptr);
    state.setProperty (explainedLabProperty, instanceView.explainedLab.load(), nullptr);

    if (const auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void LuckyCompressorProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    const auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (parameters.state.getType()))
        return;

    auto state = juce::ValueTree::fromXml (*xml);
    const auto parameterIn = [&state] (const juce::String& id, float fallback)
    {
        const auto saved = state.getChildWithProperty ("id", id);
        return saved.isValid() ? static_cast<float> (saved.getProperty ("value", fallback)) : fallback;
    };
    // Sessions saved when Mix and Blend were shared by every mode give each mode the shared ones.
    const ModeMemory shared { {}, 100.0f, 0.0f, parameterIn (mixId, 100.0f), parameterIn (mixModeId, 0.0f), parameterIn (blendId, -12.0f) };
    {
        const juce::SpinLock::ScopedLockType lock (memoryLock);
        for (const auto& entry : state)
        {
            if (! entry.hasType (memoryType))
                continue;
            const auto m = static_cast<int> (entry.getProperty (modeProperty, -1));
            if (m < 0 || m >= lucky::numModes)
                continue;
            const auto fallback = lucky::modes::defaults (static_cast<lucky::Mode> (m));
            memory[static_cast<size_t> (m)] = { { static_cast<float> (entry.getProperty (thresholdId, fallback.thresholdDb)),
                                                  static_cast<float> (entry.getProperty (ratioId, fallback.ratio)),
                                                  static_cast<float> (entry.getProperty (attackId, fallback.attackMs)),
                                                  static_cast<float> (entry.getProperty (releaseId, fallback.releaseMs)),
                                                  static_cast<bool> (entry.getProperty (autoReleaseId, fallback.autoRelease)) },
                                                static_cast<float> (entry.getProperty (colourId, 100.0f)),
                                                std::clamp (static_cast<float> (entry.getProperty (makeupId, 0.0f)), minMakeupDb, maxMakeupDb),
                                                static_cast<float> (entry.getProperty (mixId, shared.mix)),
                                                static_cast<float> (entry.getProperty (mixModeId, shared.mixMode)),
                                                static_cast<float> (entry.getProperty (blendId, shared.blend)) };
        }
    }

    for (int i = state.getNumChildren(); --i >= 0;)
        if (state.getChild (i).hasType (memoryType))
            state.removeChild (i, nullptr);
    for (const auto& property : retiredMatchProperties)
        state.removeProperty (property, nullptr);
    instanceView.labOpen = static_cast<bool> (state.getProperty (labOpenProperty, false));
    instanceView.askedAboutGainReduction = static_cast<bool> (state.getProperty (askedAboutGainReductionProperty, false));
    instanceView.explainedLab = static_cast<bool> (state.getProperty (explainedLabProperty, false));
    for (const auto& property : { labOpenProperty, askedAboutGainReductionProperty, explainedLabProperty })
        state.removeProperty (property, nullptr);
    parameters.replaceState (state);
}

void LuckyCompressorProcessor::playTestHit()
{
    const auto rate = getSampleRate() > 0.0 ? getSampleRate() : lucky::example_hit::sampleRate;
    engine.playTestHit (lucky::example_hit::renderHit (getDetectorSettings(), rate, getHeardBlend(), getColour()));
}

juce::AudioProcessorEditor* LuckyCompressorProcessor::createEditor()
{
    return new LuckyCompressorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new LuckyCompressorProcessor();
}
