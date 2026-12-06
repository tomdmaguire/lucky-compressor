#pragma once

#include "Modes.h"

namespace lucky
{

/** The detector and gain computer: turns a level into gain reduction, smoothed the way the mode behaves.
    Holds no audio; the engine and the Lab's simulation both drive it one sample at a time. */
class Compressor
{
public:
    void prepare (double sampleRate);
    void reset() noexcept;
    void setSettings (const DetectorSettings&) noexcept;
    const DetectorSettings& getSettings() const noexcept { return settings; }

    /** Takes the larger absolute sample of the channels and returns the gain reduction in dB (0 or more). */
    float process (float absoluteLevel) noexcept;

    /** Gain reduction the gain computer asks for at a steady level, before any smoothing. */
    float staticReduction (float levelDb) const noexcept;

    /** Opto: the slow stage's current release time. VCA Auto: how long the current reduction takes to recover 90%.
        Fixed: the release time constant. In seconds. */
    float getReleaseSeconds() const noexcept;

private:
    void updateSlowStage() noexcept;
    float processAutomatic (float target) noexcept;
    float autoRecoverySeconds() const noexcept;
    float coefficient (float milliseconds) const noexcept;

    DetectorSettings settings;
    double sampleRate = 48000.0;
    float attackCoefficient = 0.0f, releaseCoefficient = 0.0f, fastCoefficient = 0.0f, slowCoefficient = 0.0f;
    float memoryRate = 0.0f;
    float fast = 0.0f, slow = 0.0f, memory = 0.0f, slowSeconds = 0.4f;
    float shareRate = 0.0f, fillRate = 0.0f, leakRate = 0.0f;
    float charge = 0.0f, held = 0.0f, autoSeconds = 0.0f;
    int samplesUntilUpdate = 0;
};

} // namespace lucky
