#include "TestSignals.h"
#include "dsp/CompressorEngine.h"
#include <juce_core/juce_core.h>

namespace lucky
{

class EngineTests final : public juce::UnitTest
{
public:
    EngineTests() : juce::UnitTest ("Engine", "Lucky Compressor") {}

    static constexpr double rate = 48000.0;
    static constexpr int blockSize = 512;

    static juce::AudioBuffer<float> run (CompressorEngine& engine, const juce::AudioBuffer<float>& input)
    {
        juce::AudioBuffer<float> output (input);
        for (int start = 0; start < output.getNumSamples(); start += blockSize)
        {
            juce::AudioBuffer<float> block (output.getArrayOfWritePointers(), 2, start, std::min (blockSize, output.getNumSamples() - start));
            engine.process (block);
        }
        return output;
    }

    static DetectorSettings heavy() { return modes::resolve (Mode::clean, { -30.0f, 8.0f, 1.0f, 100.0f, false }); }

    void runTest() override
    {
        const auto loop = test::drumLoop (rate, 3);
        const auto total = loop.getNumSamples();

        beginTest ("Bypass is bit-identical to the input");
        {
            CompressorEngine engine;
            engine.setSettings (heavy());
            engine.setBypass (true);
            engine.prepare (rate);
            const auto out = run (engine, loop);
            auto identical = true;
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < total; ++i)
                    identical = identical && juce::exactlyEqual (out.getSample (ch, i), loop.getSample (ch, i));
            expect (identical);
            expect (engine.getReduction() >= 0.0f);
        }

        beginTest ("Comparing plays the input at the compressed loop's loudness (K-weighted)");
        {
            const auto loudnessDb = [] (const juce::AudioBuffer<float>& b) { return test::loudnessDb (b, rate); };

            CompressorEngine engine;
            engine.setSettings (heavy());
            engine.setMakeup (juce::Decibels::decibelsToGain (3.0f));
            engine.prepare (rate);
            const auto compressed = run (engine, loop);
            const auto gain = engine.getMatcher().predictCompare (heavy(), { 0.0f, juce::Decibels::decibelsToGain (3.0f) });
            expect (gain.has_value() && *gain < 1.0f);
            engine.setUncompressedTarget (gain.value_or (1.0f));
            engine.setBypass (true);
            engine.prepare (rate);
            const auto compared = run (engine, loop);
            expectWithinAbsoluteError (loudnessDb (compared), loudnessDb (compressed), 0.5);
            expect (loudnessDb (compared) < loudnessDb (loop) - 3.0, "heavy compression comes out quieter, so the input is turned down");
        }

        beginTest ("The test hit plays on its own path, under the ceiling, without touching your audio");
        {
            CompressorEngine engine;
            engine.setSettings (heavy());
            engine.prepare (rate);
            juce::AudioBuffer<float> silence (2, static_cast<int> (rate * example_hit::hitSpacingSeconds));
            silence.clear();
            engine.playTestHit (example_hit::renderHit (heavy(), rate));
            const auto out = run (engine, silence);
            const auto peak = out.getMagnitude (0, out.getNumSamples());
            expect (peak > 0.05f);
            expect (peak <= example_hit::hitCeiling + 1.0e-4f, "peak " + juce::String (peak));
            expect (engine.getMeterEntry (engine.getMeterPosition() - 1).inputDb < -100.0f, "meters show only your audio");
            expect (! engine.getMatcher().predict (heavy()).has_value(), "Compare's match never hears the hit");
            const auto again = run (engine, silence);
            expectEquals (again.getMagnitude (0, again.getNumSamples()), 0.0f);
        }

        beginTest ("The raw hit is as loud as the compressed one, and both stay under the ceiling");
        {
            const auto loudness = [] (const example_hit::HitRender& render)
            {
                auto raw = 0.0, compressed = 0.0;
                auto peak = 0.0f;
                for (size_t i = 0; i < render.raw.size(); ++i)
                {
                    raw += static_cast<double> (render.raw[i]) * render.raw[i];
                    compressed += static_cast<double> (render.compressed[i]) * render.compressed[i];
                    peak = std::max ({ peak, std::abs (render.compressed[i]), std::abs (render.raw[i]) });
                }
                return std::pair { 10.0 * std::log10 (compressed / raw), peak };
            };
            const auto gentle = modes::resolve (Mode::clean, { -20.0f, 2.0f, 10.0f, 150.0f, false });
            const auto [gentleDb, gentlePeak] = loudness (example_hit::renderHit (gentle, rate));
            expect (gentlePeak < example_hit::hitCeiling);
            expectWithinAbsoluteError (gentleDb, 0.0, 0.01);
            const auto [loudDb, loudPeak] = loudness (example_hit::renderHit (gentle, rate, { 0.0f, juce::Decibels::decibelsToGain (20.0f) }));
            expectWithinAbsoluteError (loudPeak, example_hit::hitCeiling, 1.0e-4f);
            expectWithinAbsoluteError (loudDb, 0.0, 0.01);
        }

        beginTest ("Mix at 0% passes the input through unchanged");
        {
            CompressorEngine engine;
            engine.setSettings (heavy());
            engine.setMakeup (4.0f);
            engine.setBlend (Blend::mix (0.0f));
            engine.prepare (rate);
            const auto out = run (engine, loop);
            auto worst = 0.0f;
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < total; ++i)
                    worst = std::max (worst, std::abs (out.getSample (ch, i) - loop.getSample (ch, i)));
            expect (worst < 1.0e-6f, "worst " + juce::String (worst));
        }

        beginTest ("Without make-up the compressed loop is quieter");
        {
            CompressorEngine engine;
            engine.setSettings (heavy());
            engine.prepare (rate);
            const auto out = run (engine, loop);
            expect (test::energy (out, 0, total) < test::energy (loop, 0, total) * 0.5);
        }

        beginTest ("Make-up turns the compressed side up before Mix, and leaves the dry side alone");
        {
            const auto gentle = modes::resolve (Mode::clean, { 0.0f, 1.0f, 10.0f, 150.0f, false });
            const auto at = [&] (Blend blend)
            {
                CompressorEngine engine;
                engine.setSettings (gentle);
                engine.setBlend (blend);
                engine.setMakeup (2.0f);
                engine.prepare (rate);
                return run (engine, loop);
            };
            const auto full = at (Blend::mix (100.0f)), half = at (Blend::mix (50.0f));
            auto worstFull = 0.0f, worstHalf = 0.0f;
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < total; ++i)
                {
                    worstFull = std::max (worstFull, std::abs (full.getSample (ch, i) - 2.0f * loop.getSample (ch, i)));
                    worstHalf = std::max (worstHalf, std::abs (half.getSample (ch, i) - 1.5f * loop.getSample (ch, i)));
                }
            expect (worstFull < 1.0e-5f, "Mix 100%: " + juce::String (worstFull));
            expect (worstHalf < 1.0e-5f, "Mix 50%: " + juce::String (worstHalf));
        }

        beginTest ("Switching what you hear fades instead of jumping");
        {
            CompressorEngine engine;
            engine.setSettings (heavy());
            engine.prepare (rate);
            auto signal = test::sine (rate, 0.5, 0.5f, 50.0);
            juce::AudioBuffer<float> first (signal.getArrayOfWritePointers(), 2, 0, blockSize);
            engine.process (first);
            engine.setBypass (true);
            juce::AudioBuffer<float> second (signal.getArrayOfWritePointers(), 2, blockSize, blockSize);
            const auto before = test::sine (rate, 0.5, 0.5f, 50.0);
            engine.process (second);
            auto biggestStep = 0.0f;
            for (int i = blockSize - 1; i < 2 * blockSize - 1; ++i)
                biggestStep = std::max (biggestStep, std::abs (signal.getSample (0, i + 1) - signal.getSample (0, i)));
            const auto sineStep = static_cast<float> (0.5 * 2.0 * std::numbers::pi * 50.0 / rate);
            expect (biggestStep < sineStep * 4.0f, "step " + juce::String (biggestStep));
            juce::ignoreUnused (before);
        }

        beginTest ("Meters record input, output and reduction");
        {
            CompressorEngine engine;
            engine.setSettings (heavy());
            engine.prepare (rate);
            run (engine, loop);
            const auto newest = engine.getMeterPosition();
            expectEquals (newest, total / CompressorEngine::meterBlockSize);
            auto deepest = 0.0f, loudestIn = -120.0f;
            for (int i = newest - 1200; i < newest; ++i)
            {
                const auto e = engine.getMeterEntry (i);
                deepest = std::max (deepest, e.reductionDb);
                loudestIn = std::max (loudestIn, e.inputDb);
                expect (e.outputDb <= e.inputDb + 0.001f);
            }
            expect (deepest > 6.0f);
            expect (loudestIn > -3.0f);
            expect (engine.isHearingAudio());
        }

        beginTest ("One NaN or infinite input sample is heard as silence and doesn't stick");
        {
            const auto fet = modes::resolve (Mode::fet, modes::defaults (Mode::fet));
            for (const auto bad : { std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN() })
            {
                CompressorEngine engine;
                engine.setSettings (fet);
                engine.setColour ({ Mode::fet, 1.0f });
                engine.prepare (rate);
                auto input = loop;
                input.setSample (0, 1000, bad);
                input.setSample (1, 1000, bad);
                const auto out = run (engine, input);

                auto finite = true;
                for (int ch = 0; ch < 2; ++ch)
                    for (int i = 0; i < total; ++i)
                        finite = finite && std::isfinite (out.getSample (ch, i));
                expect (finite);
                expect (std::isfinite (engine.getReduction()));
                const auto gain = engine.getMatcher().predictCompare (fet, Blend::mix (100.0f));
                expect (gain.has_value() && std::isfinite (*gain));
            }
        }

        beginTest ("Playing the hit again plays the newest one, and a pending hit doesn't survive prepare");
        {
            const auto steady = [] (float level)
            {
                const auto length = static_cast<size_t> (example_hit::hitSpacingSeconds * rate);
                return example_hit::HitRender { std::vector<float> (length, level), std::vector<float> (length, level) };
            };
            CompressorEngine engine;
            engine.prepare (rate);
            juce::AudioBuffer<float> block (2, blockSize);
            const auto firstSample = [&]
            {
                block.clear();
                engine.process (block);
                return block.getSample (0, 0);
            };

            engine.playTestHit (steady (0.1f));
            expectWithinAbsoluteError (firstSample(), 0.1f, 1.0e-6f);
            engine.playTestHit (steady (0.2f));
            engine.playTestHit (steady (0.3f));
            expectWithinAbsoluteError (firstSample(), 0.3f, 1.0e-6f);
            engine.playTestHit (steady (0.4f));
            expectWithinAbsoluteError (firstSample(), 0.4f, 1.0e-6f);

            engine.playTestHit (steady (0.5f));
            engine.prepare (rate);
            expectEquals (firstSample(), 0.0f);
        }
    }
};

static EngineTests engineTests;

} // namespace lucky
