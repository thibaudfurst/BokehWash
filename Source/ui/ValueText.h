#pragma once

// Plain C++20, no JUCE: the plugin's readouts use it and the Catch2 tests link it directly.

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace bokehwash::ui
{

/** How one parameter's value is shown in a readout and read back from typed text. */
struct ValueFormat
{
    double min = 0.0;
    double max = 1.0;
    int decimals = 1;
    std::string unit;          ///< "dB", "ms", "Hz", "s", "%" or empty
    bool showPlusSign = false; ///< "+1.0dB" for gains that can go either way
    /** Non-empty for a choice parameter: the value is then an index into this list. */
    std::vector<std::string> choices;

    [[nodiscard]] bool isChoice() const noexcept { return !choices.empty(); }
};

/** Decimal places for a parameter's step size: 1 or more → 0, 0.1 → 1, finer → 2. */
[[nodiscard]] int decimalsForStep(double step) noexcept;

/** The readout text. Short form "-40.0dB"; long form adds a space before the unit ("-40.0 dB").
    Frequencies that show as 1000 Hz or more switch to kHz, with enough decimals for the step and at least two
    ("1.234kHz" for a 1 Hz step, "1.00kHz" for a 10 Hz step). Choices show their name. */
[[nodiscard]] std::string formatValue(const ValueFormat& format, double value, bool longForm = false);

/** Reads typed text back into a value, clamped to the range. Returns nothing if the text holds no value.
    - Numbers: units are optional and ignored ("-3 dB", "-3"); a "k" multiplies by 1000 ("1.2k" → 1200);
      a comma works as the decimal point ("1,5"); "800ms" typed into a time in seconds gives 0.8, and "0.5s"
      typed into a time in milliseconds gives 500.
    - Choices: the name in any case and spacing ("rev>mod"), or the part before ':' ("4" or "inf" → "4:1",
      "INF:1"). The result is the choice index. */
[[nodiscard]] std::optional<double> parseValue(const ValueFormat& format, std::string_view text);

} // namespace bokehwash::ui
