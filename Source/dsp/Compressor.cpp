#include "Compressor.h"
#include <algorithm>
#include <cmath>

namespace lucky
{
namespace
{
constexpr int slowUpdateInterval = 32;
constexpr float silenceDb = -120.0f;

constexpr float optoFastStageMs = 60.0f;
constexpr double optoMemorySeconds = 3.0;

/** VCA Auto, the SSL's two-capacitor release, fitted to Thompson & Heilemann's SSL Bus Compressor Control Voltage
    Dataset (CC BY 4.0, https://doi.org/10.60593/ur.d.31892026.v1). The small capacitor charges at the attack time and
    empties only into the large one; the large one fills from it and leaks away. docs/modes-and-classics.md has the fit. */
constexpr double autoShareSeconds = 0.052, autoFillSeconds = 0.77, autoLeakSeconds = 4.25;
constexpr float autoRecoveredFraction = 0.1f, autoLongestSeconds = 60.0f;
} // namespace

void Compressor::prepare (double newSampleRate)
{
    sampleRate = newSampleRate;
    setSettings (settings);
    reset();
}

void Compressor::reset() noexcept
{
    fast = slow = memory = 0.0f;
    charge = held = 0.0f;
    samplesUntilUpdate = 0;
    updateSlowStage();
    autoSeconds = autoRecoverySeconds();
}

float Compressor::coefficient (float milliseconds) const noexcept
{
    return static_cast<float> (std::exp (-1.0 / (std::max (milliseconds, 0.001f) * 0.001 * sampleRate)));
}

void Compressor::setSettings (const DetectorSettings& newSettings) noexcept
{
    settings = newSettings;
    attackCoefficient = coefficient (settings.attackMs);
    releaseCoefficient = coefficient (settings.releaseMs);
    fastCoefficient = coefficient (optoFastStageMs);
    memoryRate = static_cast<float> (1.0 - std::exp (-1.0 / (optoMemorySeconds * sampleRate)));
    shareRate = static_cast<float> (1.0 / (autoShareSeconds * sampleRate));
    fillRate = static_cast<float> (1.0 / (autoFillSeconds * sampleRate));
    leakRate = static_cast<float> (1.0 / (autoLeakSeconds * sampleRate));
    updateSlowStage();
    autoSeconds = autoRecoverySeconds();
}

void Compressor::updateSlowStage() noexcept
{
    slowSeconds = std::min (5.0f, 0.4f + 0.3f * memory);
    slowCoefficient = coefficient (slowSeconds * 1000.0f);
}

float Compressor::staticReduction (float levelDb) const noexcept
{
    const auto over = levelDb - settings.thresholdDb;
    const auto slope = 1.0f - 1.0f / settings.ratio;
    const auto knee = settings.kneeDb;

    if (2.0f * over <= -knee)
        return 0.0f;
    if (2.0f * over >= knee)
        return over * slope;

    const auto into = over + knee * 0.5f;
    return slope * into * into / (2.0f * knee);
}

float Compressor::process (float absoluteLevel) noexcept
{
    const auto levelDb = absoluteLevel > 1.0e-6f ? 20.0f * std::log10 (absoluteLevel) : silenceDb;
    const auto target = staticReduction (levelDb);

    if (settings.release == ReleaseShape::fixed)
    {
        fast = target + (target > fast ? attackCoefficient : releaseCoefficient) * (fast - target);
        return fast;
    }

    if (settings.release == ReleaseShape::automatic)
        return processAutomatic (target);

    if (--samplesUntilUpdate <= 0)
    {
        samplesUntilUpdate = slowUpdateInterval;
        updateSlowStage();
    }

    fast = target + (target > fast ? attackCoefficient : fastCoefficient) * (fast - target);
    slow = target + (target > slow ? attackCoefficient : slowCoefficient) * (slow - target);
    const auto reduction = 0.5f * (fast + slow);
    memory += (reduction - memory) * memoryRate;
    return reduction;
}

float Compressor::processAutomatic (float target) noexcept
{
    if (target > charge)
        charge = target + attackCoefficient * (charge - target);

    const auto flow = charge - held;
    charge -= flow * shareRate;
    held += flow * fillRate - held * leakRate;

    if (--samplesUntilUpdate <= 0)
    {
        samplesUntilUpdate = slowUpdateInterval;
        autoSeconds = autoRecoverySeconds();
    }
    return charge;
}

float Compressor::autoRecoverySeconds() const noexcept
{
    // Left alone, the network is linear: charge(t) = p·e^(λ1·t) + q·e^(λ2·t). With nothing held yet, it reports
    // how fast a fresh peak would let go.
    const auto fresh = charge < 1.0e-3f;
    const auto start = fresh ? 1.0 : static_cast<double> (charge);
    const auto startHeld = fresh ? 0.0 : static_cast<double> (held);

    const auto a = 1.0 / autoShareSeconds, b = 1.0 / autoFillSeconds, c = 1.0 / autoLeakSeconds;
    const auto sum = a + b + c;
    const auto root = std::sqrt (sum * sum - 4.0 * a * c);
    const auto lambda1 = 0.5 * (-sum + root), lambda2 = 0.5 * (-sum - root);
    const auto slope = -a * (start - startHeld);
    const auto p = (slope - lambda2 * start) / (lambda1 - lambda2);
    const auto q = start - p;
    const auto goal = autoRecoveredFraction * start;

    double low = 0.0, high = autoLongestSeconds;
    for (int i = 0; i < 40; ++i)
    {
        const auto t = 0.5 * (low + high);
        (p * std::exp (lambda1 * t) + q * std::exp (lambda2 * t) > goal ? low : high) = t;
    }
    return static_cast<float> (high);
}

float Compressor::getReleaseSeconds() const noexcept
{
    switch (settings.release)
    {
        case ReleaseShape::fixed: return settings.releaseMs * 0.001f;
        case ReleaseShape::automatic: return autoSeconds;
        case ReleaseShape::opto: break;
    }
    return slowSeconds;
}

} // namespace lucky
