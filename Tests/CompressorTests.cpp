#include "dsp/Compressor.h"
#include <cmath>
#include <juce_core/juce_core.h>

namespace lucky
{

class CompressorTests final : public juce::UnitTest
{
public:
    CompressorTests() : juce::UnitTest ("Compressor", "Lucky Compressor") {}

    static constexpr double rate = 48000.0;

    static float dbToGain (float db) { return std::pow (10.0f, db / 20.0f); }

    /** Runs a steady level for some seconds and returns the last reduction. */
    static float hold (Compressor& c, float levelDb, double seconds)
    {
        float r = 0.0f;
        for (int i = 0; i < static_cast<int> (seconds * rate); ++i)
            r = c.process (dbToGain (levelDb));
        return r;
    }

    /** VCA at 4:1, 0.3 ms attack and Auto, threshold -20 dB: a -4 dB burst asks for 12 dB, as in the SSL dataset's bursts. */
    static Compressor sslAuto()
    {
        Compressor c;
        c.prepare (rate);
        c.setSettings (modes::resolve (Mode::vca, { -20.0f, 4.0f, 0.3f, 300.0f, true }));
        return c;
    }

    void expectNear (float actual, float expected, float tolerance, const juce::String& what)
    {
        expectWithinAbsoluteError (actual, expected, tolerance, what + ": " + juce::String (actual, 3));
    }

    void runTest() override
    {
        beginTest ("Static curve: no reduction below the knee, exact slope above it");
        {
            Compressor c;
            c.prepare (rate);
            c.setSettings ({ -20.0f, 4.0f, 6.0f, 10.0f, 100.0f, ReleaseShape::fixed });
            expectEquals (c.staticReduction (-30.0f), 0.0f);
            expectEquals (c.staticReduction (-23.0f), 0.0f);
            expectWithinAbsoluteError (c.staticReduction (-8.0f), 12.0f * 0.75f, 1.0e-4f);
            expectWithinAbsoluteError (c.staticReduction (-20.0f), 0.75f * 9.0f / 12.0f, 1.0e-4f);
            expect (c.staticReduction (-21.0f) < c.staticReduction (-19.0f));
        }

        beginTest ("Attack reaches 63% of a step in the attack time");
        {
            Compressor c;
            c.prepare (rate);
            c.setSettings ({ -20.0f, 4.0f, 0.0001f, 10.0f, 100.0f, ReleaseShape::fixed });
            const auto full = c.staticReduction (-8.0f);
            const auto atAttack = hold (c, -8.0f, 0.010);
            expectWithinAbsoluteError (atAttack / full, 0.632f, 0.01f);
        }

        beginTest ("Release recovers 63% in the release time");
        {
            Compressor c;
            c.prepare (rate);
            c.setSettings ({ -20.0f, 4.0f, 0.0001f, 0.01f, 100.0f, ReleaseShape::fixed });
            const auto full = hold (c, -8.0f, 0.1);
            const auto after = hold (c, -60.0f, 0.1);
            expectWithinAbsoluteError (after / full, 0.368f, 0.01f);
        }

        beginTest ("Opto lets half go fast and the rest slowly");
        {
            Compressor c;
            c.prepare (rate);
            c.setSettings (modes::resolve (Mode::opto, { -30.0f, 3.0f, 10.0f, 500.0f, false }));
            const auto full = hold (c, -6.0f, 2.0);
            const auto after200ms = hold (c, -80.0f, 0.2);
            expect (after200ms < full * 0.62f, "fast stage lets go of about half");
            expect (after200ms > full * 0.4f, "slow stage still holds about half");
        }

        beginTest ("Opto holds on longer the harder it is pushed");
        {
            const auto releaseAfter = [] (float levelDb)
            {
                Compressor c;
                c.prepare (rate);
                c.setSettings (modes::resolve (Mode::opto, { -30.0f, 3.0f, 10.0f, 500.0f, false }));
                hold (c, levelDb, 4.0);
                return c.getReleaseSeconds();
            };
            const auto gentle = releaseAfter (-27.0f), hard = releaseAfter (-3.0f);
            expect (hard > gentle + 1.0f, "release " + juce::String (gentle) + " s vs " + juce::String (hard) + " s");
        }

        beginTest ("Fixed release reports its own time");
        {
            Compressor c;
            c.prepare (rate);
            c.setSettings ({ -20.0f, 4.0f, 6.0f, 10.0f, 250.0f, ReleaseShape::fixed });
            expectWithinAbsoluteError (c.getReleaseSeconds(), 0.25f, 1.0e-6f);
        }

        beginTest ("VCA Auto lets go of a short peak quickly, as the SSL does");
        {
            auto c = sslAuto();
            hold (c, -4.0f, 0.010);
            expectNear (hold (c, -80.0f, 0.1), 2.20f, 0.3f, "+0.1 s");
            expectNear (hold (c, -80.0f, 0.9), 0.72f, 0.3f, "+1 s");
            expectNear (hold (c, -80.0f, 2.0), 0.46f, 0.3f, "+3 s");
        }

        beginTest ("VCA Auto holds sustained compression for seconds, as the SSL does");
        {
            auto c = sslAuto();
            hold (c, -4.0f, 1.0);
            expectNear (hold (c, -80.0f, 0.1), 8.67f, 0.4f, "+0.1 s");
            expectNear (hold (c, -80.0f, 0.9), 6.70f, 0.4f, "+1 s");
            expectNear (hold (c, -80.0f, 2.0), 4.30f, 0.4f, "+3 s");
            expectNear (hold (c, -80.0f, 7.0), 0.93f, 0.4f, "+10 s");
        }

        beginTest ("VCA Auto reports how long it takes to recover 90%");
        {
            const auto releaseAfter = [] (double burstSeconds)
            {
                auto c = sslAuto();
                hold (c, -4.0f, burstSeconds);
                hold (c, -80.0f, 0.001);
                return c.getReleaseSeconds();
            };
            expectNear (releaseAfter (0.010), 0.17f, 0.05f, "after a 10 ms burst");
            expectNear (releaseAfter (1.0), 8.8f, 1.3f, "after a 1 s burst");
        }

        beginTest ("VCA release steps recover 90% in the time measured on the SSL");
        {
            const float labels[] { 100.0f, 300.0f, 600.0f, 1200.0f }, measuredSeconds[] { 0.225f, 0.312f, 0.619f, 1.152f };
            for (int i = 0; i < 4; ++i)
            {
                Compressor c;
                c.prepare (rate);
                c.setSettings (modes::resolve (Mode::vca, { -20.0f, 4.0f, 0.3f, labels[i], false }));
                const auto full = hold (c, -4.0f, 1.0);
                int samples = 0;
                while (c.process (dbToGain (-80.0f)) > 0.1f * full)
                    ++samples;
                expectNear (static_cast<float> (samples / rate), measuredSeconds[i], 0.1f * measuredSeconds[i], juce::String (labels[i]) + " ms step");
            }
        }
    }
};

static CompressorTests compressorTests;

} // namespace lucky
