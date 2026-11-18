#include "PluginProcessor.h"
#include "TestSignals.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();

namespace
{
constexpr double rate = 48000.0;
constexpr int blockSize = 512;

std::unique_ptr<LuckyCompressorProcessor> makeProcessor()
{
    std::unique_ptr<LuckyCompressorProcessor> processor (dynamic_cast<LuckyCompressorProcessor*> (createPluginFilter()));
    processor->setBackgroundMatching (false);
    processor->setPlayConfigDetails (2, 2, rate, blockSize);
    processor->prepareToPlay (rate, blockSize);
    return processor;
}

void setParameter (LuckyCompressorProcessor& processor, const juce::String& id, float value)
{
    auto* parameter = processor.getParameters().getParameter (id);
    parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
}

/** The gain Compare plays the input at. */
float compareGain (const LuckyCompressorProcessor& processor)
{
    return processor.getEngine().getUncompressedTarget();
}

/** K-weighted loudness of the last two seconds, in dB. */
double loudnessDb (const juce::AudioBuffer<float>& b)
{
    return lucky::test::loudnessDb (b, rate);
}

/** The drum loop 12 dB down, peaking near -13 dBFS: room for make-up to turn it up. The loop itself peaks at
    -1 dBFS. */
juce::AudioBuffer<float> quietLoop()
{
    auto loop = lucky::test::drumLoop (rate);
    loop.applyGain (juce::Decibels::decibelsToGain (-12.0f));
    return loop;
}

juce::AudioBuffer<float> run (LuckyCompressorProcessor& processor, const juce::AudioBuffer<float>& input)
{
    juce::AudioBuffer<float> output (input);
    juce::MidiBuffer midi;
    for (int start = 0; start < output.getNumSamples(); start += blockSize)
    {
        juce::AudioBuffer<float> block (output.getArrayOfWritePointers(), 2, start, std::min (blockSize, output.getNumSamples() - start));
        processor.processBlock (block, midi);
    }
    return output;
}
} // namespace

class ProcessorTests final : public juce::UnitTest
{
public:
    ProcessorTests() : juce::UnitTest ("Processor", "Lucky Compressor Processor") {}

    void runTest() override
    {
        using lucky::Mode;

        beginTest ("Starts in Clean with its defaults");
        {
            auto p = makeProcessor();
            expect (p->getMode() == Mode::clean);
            const auto c = p->getControls(), d = lucky::modes::defaults (Mode::clean);
            expectWithinAbsoluteError (c.thresholdDb, d.thresholdDb, 0.001f);
            expectWithinAbsoluteError (c.ratio, d.ratio, 0.001f);
            expectWithinAbsoluteError (c.attackMs, d.attackMs, 0.001f);
            expectWithinAbsoluteError (c.releaseMs, d.releaseMs, 0.01f);
        }

        beginTest ("Each mode remembers its own settings");
        {
            auto p = makeProcessor();
            setParameter (*p, LuckyCompressorProcessor::thresholdId, -33.0f);
            setParameter (*p, LuckyCompressorProcessor::attackId, 2.0f);
            p->switchMode (Mode::fet);
            expect (p->getMode() == Mode::fet);
            expectWithinAbsoluteError (p->getControls().thresholdDb, lucky::modes::defaults (Mode::fet).thresholdDb, 0.01f);
            expectWithinAbsoluteError (p->getControls().attackMs, lucky::modes::defaults (Mode::fet).attackMs, 0.001f);

            p->setLabColour (true);
            setParameter (*p, LuckyCompressorProcessor::thresholdId, -12.0f);
            setParameter (*p, LuckyCompressorProcessor::colourId, 400.0f);
            p->switchMode (Mode::opto);
            expectWithinAbsoluteError (p->getColour().amount, 1.0f, 0.001f);
            p->switchMode (Mode::clean);
            expectWithinAbsoluteError (p->getControls().thresholdDb, -33.0f, 0.01f);
            expectWithinAbsoluteError (p->getControls().attackMs, 2.0f, 0.01f);
            p->switchMode (Mode::fet);
            expectWithinAbsoluteError (p->getControls().thresholdDb, -12.0f, 0.01f);
            expectWithinAbsoluteError (p->getColour().amount, 4.0f, 0.01f);
        }

        beginTest ("State round-trips the parameters and every mode's memory");
        {
            auto p = makeProcessor();
            setParameter (*p, LuckyCompressorProcessor::thresholdId, -40.0f);
            p->switchMode (Mode::opto);
            setParameter (*p, LuckyCompressorProcessor::colourId, 300.0f);
            setParameter (*p, LuckyCompressorProcessor::makeupId, 5.0f);
            p->switchMode (Mode::vca);
            setParameter (*p, LuckyCompressorProcessor::autoReleaseId, 1.0f);
            setParameter (*p, LuckyCompressorProcessor::makeupId, -3.0f);
            juce::MemoryBlock state;
            p->getStateInformation (state);

            auto q = makeProcessor();
            q->setLabColour (true);
            q->setStateInformation (state.getData(), static_cast<int> (state.getSize()));
            expect (q->getMode() == Mode::vca);
            expect (q->getControls().autoRelease);
            expectWithinAbsoluteError (q->getParameters().getRawParameterValue (LuckyCompressorProcessor::makeupId)->load(), -3.0f, 0.01f);
            q->switchMode (Mode::opto);
            expectWithinAbsoluteError (q->getParameters().getRawParameterValue (LuckyCompressorProcessor::makeupId)->load(), 5.0f, 0.01f);
            expectWithinAbsoluteError (q->getColour().amount, 3.0f, 0.01f);
            q->switchMode (Mode::clean);
            expectWithinAbsoluteError (q->getControls().thresholdDb, -40.0f, 0.01f);
            expectWithinAbsoluteError (q->getParameters().getRawParameterValue (LuckyCompressorProcessor::makeupId)->load(), 0.0f, 0.01f);
        }

        beginTest ("Each mode remembers its own Mix and Blend");
        {
            auto p = makeProcessor();
            const auto value = [&p] (const juce::String& id) { return p->getParameters().getRawParameterValue (id)->load(); };
            setParameter (*p, LuckyCompressorProcessor::mixId, 40.0f);
            p->switchMode (Mode::fet);
            expectWithinAbsoluteError (value (LuckyCompressorProcessor::mixId), 100.0f, 0.01f);
            setParameter (*p, LuckyCompressorProcessor::mixModeId, 1.0f);
            setParameter (*p, LuckyCompressorProcessor::blendId, -6.0f);
            p->switchMode (Mode::clean);
            expectWithinAbsoluteError (value (LuckyCompressorProcessor::mixId), 40.0f, 0.01f);
            expect (! p->isBlendMode());
            p->switchMode (Mode::fet);
            expect (p->isBlendMode());
            expectWithinAbsoluteError (value (LuckyCompressorProcessor::blendId), -6.0f, 0.1f);
        }

        beginTest ("A session saved with one shared Mix gives it to every mode");
        {
            auto p = makeProcessor();
            setParameter (*p, LuckyCompressorProcessor::mixId, 60.0f);
            juce::MemoryBlock state;
            p->getStateInformation (state);
            auto tree = juce::ValueTree::fromXml (*juce::AudioProcessor::getXmlFromBinary (state.getData(), static_cast<int> (state.getSize())));
            for (auto entry : tree)
                for (const auto& id : { LuckyCompressorProcessor::mixId, LuckyCompressorProcessor::mixModeId, LuckyCompressorProcessor::blendId })
                    entry.removeProperty (id, nullptr);
            juce::MemoryBlock old;
            juce::AudioProcessor::copyXmlToBinary (*tree.createXml(), old);

            auto q = makeProcessor();
            q->setStateInformation (old.getData(), static_cast<int> (old.getSize()));
            q->switchMode (Mode::opto);
            expectWithinAbsoluteError (q->getParameters().getRawParameterValue (LuckyCompressorProcessor::mixId)->load(), 60.0f, 0.01f);
        }

        beginTest ("Outside the Lab, Colour is the hardware's own 1x; the Lab's steps apply only while it is open");
        {
            const auto loop = lucky::test::drumLoop (rate);
            const auto render = [&loop] (float colour, bool audible)
            {
                auto p = makeProcessor();
                p->switchMode (Mode::fet);
                setParameter (*p, LuckyCompressorProcessor::colourId, colour);
                p->setLabColour (audible);
                p->prepareToPlay (rate, blockSize);
                return run (*p, loop);
            };
            const auto off = render (100.0f, true), hidden = render (500.0f, false), shown = render (500.0f, true);
            auto same = true, differs = false;
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < loop.getNumSamples(); ++i)
                {
                    same = same && juce::exactlyEqual (off.getSample (ch, i), hidden.getSample (ch, i));
                    differs = differs || std::abs (off.getSample (ch, i) - shown.getSample (ch, i)) > 1.0e-4f;
                }
            expect (same, "outside the Lab, Colour is 1x whatever the step");
            expect (differs, "in the Lab, the step changes the sound");
        }

        beginTest ("Compare's match answers a settings change straight away");
        {
            auto p = makeProcessor();
            setParameter (*p, LuckyCompressorProcessor::thresholdId, -24.0f);
            run (*p, quietLoop());
            p->updateCompareMatch();
            const auto before = compareGain (*p);
            setParameter (*p, LuckyCompressorProcessor::thresholdId, -40.0f);
            p->updateCompareMatch();
            const auto after = compareGain (*p);
            expect (before < 1.0f);
            expect (after < before * 0.8f, juce::String (before) + " -> " + juce::String (after));
        }

        beginTest ("Comparing plays your audio at the compressed sound's loudness, make-up and Mix included");
        {
            const auto loop = quietLoop();
            for (const auto [makeupDb, mix] : { std::pair { 0.0f, 100.0f }, std::pair { 6.0f, 100.0f }, std::pair { 9.0f, 50.0f } })
            {
                auto p = makeProcessor();
                setParameter (*p, LuckyCompressorProcessor::thresholdId, -40.0f);
                setParameter (*p, LuckyCompressorProcessor::makeupId, makeupDb);
                setParameter (*p, LuckyCompressorProcessor::mixId, mix);
                run (*p, loop);
                const auto compressed = run (*p, loop);
                p->updateCompareMatch();
                setParameter (*p, LuckyCompressorProcessor::bypassId, 1.0f);
                run (*p, loop);
                const auto compared = run (*p, loop);
                logMessage ("make-up " + juce::String (makeupDb) + " dB, Mix " + juce::String (mix) + "%: compressed "
                            + juce::String (loudnessDb (compressed), 2) + ", compared " + juce::String (loudnessDb (compared), 2));
                expectWithinAbsoluteError (loudnessDb (compared), loudnessDb (compressed), 0.5);
            }
        }

        beginTest ("Make-up follows into Compare's match");
        {
            auto p = makeProcessor();
            setParameter (*p, LuckyCompressorProcessor::thresholdId, -30.0f);
            run (*p, quietLoop());
            p->updateCompareMatch();
            const auto before = compareGain (*p);
            setParameter (*p, LuckyCompressorProcessor::makeupId, 6.0f);
            p->updateCompareMatch();
            expectWithinAbsoluteError (compareGain (*p) / before, juce::Decibels::decibelsToGain (6.0f), 0.01f);
        }

        beginTest ("Comparing never turns your audio up past -1 dBFS");
        {
            auto p = makeProcessor();
            setParameter (*p, LuckyCompressorProcessor::thresholdId, 0.0f);
            setParameter (*p, LuckyCompressorProcessor::makeupId, 12.0f);
            const auto loop = lucky::test::drumLoop (rate);
            run (*p, loop);
            p->updateCompareMatch();
            setParameter (*p, LuckyCompressorProcessor::bypassId, 1.0f);
            run (*p, loop);
            const auto out = run (*p, loop);
            const auto peakDb = juce::Decibels::gainToDecibels (out.getMagnitude (0, out.getNumSamples()));
            expect (peakDb <= lucky::LevelMatcher::peakCeilingDb + 0.05f, juce::String (peakDb, 2) + " dBFS");
        }

        beginTest ("Before any prediction, comparing plays your audio untouched");
        {
            auto p = makeProcessor();
            setParameter (*p, LuckyCompressorProcessor::bypassId, 1.0f);
            const auto loop = quietLoop();
            juce::AudioBuffer<float> fade (2, blockSize);
            fade.clear();
            run (*p, fade);
            const auto out = run (*p, loop);
            auto identical = true;
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < loop.getNumSamples(); ++i)
                    identical = identical && juce::exactlyEqual (out.getSample (ch, i), loop.getSample (ch, i));
            expect (identical);
        }

        beginTest ("The test snare sounds different when comparing (Clean, threshold -44 dB)");
        {
            const auto playHit = [] (bool bypassed)
            {
                auto p = makeProcessor();
                setParameter (*p, LuckyCompressorProcessor::thresholdId, -44.0f);
                setParameter (*p, LuckyCompressorProcessor::bypassId, bypassed ? 1.0f : 0.0f);
                juce::AudioBuffer<float> silence (2, blockSize);
                silence.clear();
                run (*p, silence);
                p->playTestHit();
                juce::AudioBuffer<float> out (2, static_cast<int> (rate));
                out.clear();
                return run (*p, out);
            };
            const auto compressed = playHit (false), raw = playHit (true);
            const auto peak = [] (const juce::AudioBuffer<float>& b) { return b.getMagnitude (0, 0, b.getNumSamples()); };
            const auto tail = [] (const juce::AudioBuffer<float>& b) { return b.getRMSLevel (0, static_cast<int> (rate * 0.2), static_cast<int> (rate * 0.2)); };
            logMessage ("peak " + juce::String (peak (compressed)) + " vs " + juce::String (peak (raw)) + ", tail "
                        + juce::String (tail (compressed)) + " vs " + juce::String (tail (raw)));
            expect (raw.getMagnitude (0, raw.getNumSamples()) > 0.1f, "the raw hit plays");
            expect (std::abs (juce::Decibels::gainToDecibels (tail (compressed) / peak (compressed))
                              - juce::Decibels::gainToDecibels (tail (raw) / peak (raw))) > 3.0f,
                    "compression changes the balance of crack and tail");
        }

        beginTest ("Offline, Compare's match is predicted at most every 50 ms of audio while a setting moves");
        {
            auto p = makeProcessor();
            p->setNonRealtime (true);
            setParameter (*p, LuckyCompressorProcessor::thresholdId, -20.0f);
            run (*p, quietLoop());
            const auto loop = quietLoop();
            constexpr int smallBlock = 64;
            juce::MidiBuffer midi;
            auto changes = 0;
            auto last = compareGain (*p);
            const auto seconds = 1.0;
            for (int start = 0, i = 0; start + smallBlock <= static_cast<int> (seconds * rate); start += smallBlock, ++i)
            {
                setParameter (*p, LuckyCompressorProcessor::thresholdId, -20.0f - static_cast<float> (i % 20));
                juce::AudioBuffer<float> block (2, smallBlock);
                for (int ch = 0; ch < 2; ++ch)
                    block.copyFrom (ch, 0, loop, ch, start, smallBlock);
                p->processBlock (block, midi);
                if (! juce::approximatelyEqual (compareGain (*p), last))
                {
                    ++changes;
                    last = compareGain (*p);
                }
            }
            logMessage ("predictions in 1 s of audio: " + juce::String (changes));
            expect (changes >= 10 && changes <= static_cast<int> (seconds / LuckyCompressorProcessor::matchIntervalSeconds) + 1);
        }

        beginTest ("After reopening a session, the dials still compress");
        {
            auto p = makeProcessor();
            run (*p, lucky::test::drumLoop (rate));
            juce::MemoryBlock state;
            p->getStateInformation (state);

            auto q = makeProcessor();
            q->setStateInformation (state.getData(), static_cast<int> (state.getSize()));
            q->prepareToPlay (rate, blockSize);
            const auto loop = lucky::test::drumLoop (rate);
            const auto n = loop.getNumSamples();
            setParameter (*q, LuckyCompressorProcessor::thresholdId, 0.0f);
            const auto gentle = lucky::test::energy (run (*q, loop), 0, n);
            setParameter (*q, LuckyCompressorProcessor::thresholdId, -44.0f);
            const auto heavy = lucky::test::energy (run (*q, loop), 0, n);
            logMessage ("energy at 0 dB " + juce::String (gentle) + ", at -44 dB " + juce::String (heavy));
            expect (heavy < gentle * 0.25, "a lower threshold compresses harder after a reload");
        }

        beginTest ("Compresses: without make-up the loop comes out quieter");
        {
            auto p = makeProcessor();
            setParameter (*p, LuckyCompressorProcessor::thresholdId, -24.0f);
            const auto loop = lucky::test::drumLoop (rate);
            const auto out = run (*p, loop);
            const auto n = loop.getNumSamples();
            expect (lucky::test::energy (out, 0, n) < lucky::test::energy (loop, 0, n) * 0.5);
            expect (p->getEngine().getMeterPosition() > 0);
        }

        beginTest ("Each instance's Lab state and the prompts it has shown round-trip with the session");
        {
            auto p = makeProcessor();
            p->getInstanceView().labOpen = true;
            p->getInstanceView().explainedLab = true;
            juce::MemoryBlock state;
            p->getStateInformation (state);

            auto q = makeProcessor();
            q->setStateInformation (state.getData(), static_cast<int> (state.getSize()));
            expect (q->getInstanceView().labOpen.load());
            expect (q->getInstanceView().explainedLab.load());
            expect (! q->getInstanceView().askedAboutGainReduction.load());
            expect (! makeProcessor()->getInstanceView().labOpen.load(), "a new instance starts with the Lab closed");
        }

        beginTest ("A session saved with level match loads cleanly and doesn't keep its old gains");
        {
            auto p = makeProcessor();
            juce::MemoryBlock state;
            p->getStateInformation (state);
            auto tree = juce::ValueTree::fromXml (*juce::AudioProcessor::getXmlFromBinary (state.getData(), static_cast<int> (state.getSize())));
            for (const auto* name : { "matchGainDb", "wetMatchGainDb", "uncompressedMatchGainDb" })
                tree.setProperty (name, 200.0, nullptr);
            juce::MemoryBlock old;
            juce::AudioProcessor::copyXmlToBinary (*tree.createXml(), old);

            auto q = makeProcessor();
            q->setStateInformation (old.getData(), static_cast<int> (old.getSize()));
            expectEquals (compareGain (*q), 1.0f);
            juce::MemoryBlock resaved;
            q->getStateInformation (resaved);
            const auto again = juce::AudioProcessor::getXmlFromBinary (resaved.getData(), static_cast<int> (resaved.getSize()));
            expect (again != nullptr && ! again->hasAttribute ("matchGainDb") && ! again->hasAttribute ("wetMatchGainDb"));
        }
    }
};

static ProcessorTests processorTests;

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    juce::UnitTestRunner runner;
    runner.setAssertOnFailure (false);
    runner.runTestsInCategory ("Lucky Compressor Processor");
    for (int i = 0; i < runner.getNumResults(); ++i)
        if (runner.getResult (i)->failures > 0)
            return 1;
    return 0;
}
