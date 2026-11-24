#pragma once

// Plain C++20, no JUCE: the drawer's graphs use it and the Catch2 tests check it against the DSP.

namespace bokehwash::ui::graph
{

/** The EQ's magnitude response in dB at `hz`: ThreeBandEq's three TPT SVF bands (low shelf, mid bell, high
    shelf) at `sampleRate`, i.e. their analogue prototypes with the same bilinear frequency warping. */
[[nodiscard]] double eqResponseDb(double hz, double lowDb, double midDb, double midHz, double highDb,
                                  double sampleRate = 48000.0) noexcept;

/** Compressor output level for a steady input level: the DSP's own static curve (soft knee) plus LEVEL. */
[[nodiscard]] double compressorOutputDb(double inputDb, double thresholdDb, int ratioIndex, double levelDb) noexcept;

/** Compressor gain reduction in dB for a steady input level (>= 0). */
[[nodiscard]] double compressorGainReductionDb(double inputDb, double thresholdDb, int ratioIndex) noexcept;

/** Reverb decay time at the top of the spectrum: FdnReverb makes the RT60 at Nyquist RT60 x HF / 10. */
[[nodiscard]] double reverbHfDecaySeconds(double rt60Seconds, double hfRatio) noexcept;

/** How fast the symphonic graph's waves scroll, in cycles per second: the real speed up to 3 Hz, then
    compressed (log2) so fast settings still read as motion instead of a blur. */
[[nodiscard]] double symphonicDisplayRateHz(double speedHz) noexcept;

/** Number of LEDs lit in a meter of `count` LEDs whose LED i (0 = bottom) lights above firstDb + i x stepDb. */
[[nodiscard]] int litLeds(double levelDb, double firstDb, double stepDb, int count) noexcept;

/** LEDs lit in the 8-LED output meter: LED i (0 = bottom) lights at -42 + 6 i dBFS or more, so the top (red) one
    lights at 0 dBFS, a full-scale sample included. */
[[nodiscard]] int outputMeterLitLeds(double levelDb) noexcept;

} // namespace bokehwash::ui::graph
