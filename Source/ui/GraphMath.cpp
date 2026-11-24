#include "ui/GraphMath.h"

#include "dsp/Compressor.h"
#include "dsp/SvfEq.h"

#include <algorithm>
#include <cmath>

namespace bokehwash::ui::graph
{

namespace
{
/** |H(jw)| for H(s) = (n2 s^2 + n1 s + n0) / (d2 s^2 + d1 s + d0), at normalised frequency w. */
double magnitude(double n2, double n1, double n0, double d2, double d1, double d0, double w) noexcept
{
    return std::hypot(n0 - n2 * w * w, n1 * w) / std::hypot(d0 - d2 * w * w, d1 * w);
}

double toDb(double gain) noexcept
{
    return 20.0 * std::log10(std::max(gain, 1.0e-9));
}

/** The frequency a TPT SVF tuned to `cutoffHz` treats `hz` as, relative to its cutoff (the bilinear warp). */
double warped(double hz, double cutoffHz, double sampleRate) noexcept
{
    constexpr double pi = 3.14159265358979323846;
    const auto limit = sampleRate * 0.49; // the filters clamp their cutoff here too
    return std::tan(pi * std::min(hz, limit) / sampleRate) / std::tan(pi * std::clamp(cutoffHz, 10.0, limit) / sampleRate);
}

CompressorRatio ratioFor(int index) noexcept
{
    return static_cast<CompressorRatio>(std::clamp(index, 0, 3));
}
} // namespace

double eqResponseDb(double hz, double lowDb, double midDb, double midHz, double highDb, double sampleRate) noexcept
{
    const auto shelfQ = static_cast<double>(ThreeBandEq::shelfQ);
    const auto midQ = static_cast<double>(ThreeBandEq::midQ);

    // Low shelf: A (s^2 + sqrt(A)/Q s + A) / (A s^2 + sqrt(A)/Q s + 1).
    const auto aLow = std::pow(10.0, lowDb / 40.0);
    const auto kLow = std::sqrt(aLow) / shelfQ;
    const auto low = aLow * magnitude(1.0, kLow, aLow, aLow, kLow, 1.0, warped(hz, ThreeBandEq::lowShelfHz, sampleRate));

    // Mid bell: (s^2 + A/Q s + 1) / (s^2 + 1/(A Q) s + 1).
    const auto aMid = std::pow(10.0, midDb / 40.0);
    const auto mid = magnitude(1.0, aMid / midQ, 1.0, 1.0, 1.0 / (aMid * midQ), 1.0, warped(hz, midHz, sampleRate));

    // High shelf: A (A s^2 + sqrt(A)/Q s + 1) / (s^2 + sqrt(A)/Q s + A).
    const auto aHigh = std::pow(10.0, highDb / 40.0);
    const auto kHigh = std::sqrt(aHigh) / shelfQ;
    const auto high = aHigh * magnitude(aHigh, kHigh, 1.0, 1.0, kHigh, aHigh, warped(hz, ThreeBandEq::highShelfHz, sampleRate));

    return toDb(low) + toDb(mid) + toDb(high);
}

double compressorGainReductionDb(double inputDb, double thresholdDb, int ratioIndex) noexcept
{
    return static_cast<double>(Compressor::staticGainReductionDb(
        static_cast<float>(inputDb), static_cast<float>(thresholdDb), Compressor::slopeFor(ratioFor(ratioIndex))));
}

double compressorOutputDb(double inputDb, double thresholdDb, int ratioIndex, double levelDb) noexcept
{
    return inputDb - compressorGainReductionDb(inputDb, thresholdDb, ratioIndex) + levelDb;
}

double reverbHfDecaySeconds(double rt60Seconds, double hfRatio) noexcept
{
    return rt60Seconds * std::clamp(hfRatio, 1.0, 10.0) / 10.0;
}

double symphonicDisplayRateHz(double speedHz) noexcept
{
    return speedHz <= 3.0 ? speedHz : 3.0 + std::log2(speedHz / 3.0);
}

int litLeds(double levelDb, double firstDb, double stepDb, int count) noexcept
{
    auto lit = 0;
    while (lit < count && levelDb > firstDb + lit * stepDb)
        ++lit;
    return lit;
}

int outputMeterLitLeds(double levelDb) noexcept
{
    constexpr int count = 8;
    constexpr double topDb = 0.0, stepDb = 6.0;
    auto lit = 0;
    while (lit < count && levelDb >= topDb - (count - 1 - lit) * stepDb)
        ++lit;
    return lit;
}

} // namespace bokehwash::ui::graph
