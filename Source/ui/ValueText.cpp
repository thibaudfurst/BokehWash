#include "ui/ValueText.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <iterator>

namespace bokehwash::ui
{

namespace
{
/** Lower case, whitespace removed, comma decimal point turned into a dot. */
std::string normalise(std::string_view text)
{
    std::string out;
    out.reserve(text.size());
    for (const auto c : text)
    {
        const auto u = static_cast<unsigned char>(c);
        if (std::isspace(u) != 0)
            continue;
        out.push_back(c == ',' ? '.' : static_cast<char>(std::tolower(u)));
    }
    return out;
}

std::string beforeColon(const std::string& s)
{
    return s.substr(0, s.find(':'));
}

std::string fixed(double value, int decimals)
{
    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), "%.*f", std::max(0, decimals), value);
    std::string text{ buffer };
    // No "-0.0": a value that rounds to zero shows unsigned.
    if (text.front() == '-' && text.find_first_not_of("-0.") == std::string::npos)
        text.erase(0, 1);
    return text;
}

std::optional<double> parseChoice(const ValueFormat& format, const std::string& typed)
{
    if (typed.empty())
        return std::nullopt;

    for (std::size_t i = 0; i < format.choices.size(); ++i)
        if (normalise(format.choices[i]) == typed)
            return static_cast<double>(i);

    // "4" or "4:1" for "4:1", "inf" for "INF:1".
    const auto typedHead = beforeColon(typed);
    for (std::size_t i = 0; i < format.choices.size(); ++i)
        if (!typedHead.empty() && beforeColon(normalise(format.choices[i])) == typedHead)
            return static_cast<double>(i);

    return std::nullopt;
}

/** The leading number of `s` ("+1.5", "-.5", "3."): its value and how many characters it used. */
std::optional<std::pair<double, std::size_t>> leadingNumber(const std::string& s)
{
    std::size_t pos = 0;
    auto negative = false;
    if (pos < s.size() && (s[pos] == '+' || s[pos] == '-'))
        negative = s[pos++] == '-';

    const auto start = pos;
    auto digits = 0;
    auto dot = false;
    while (pos < s.size() && (std::isdigit(static_cast<unsigned char>(s[pos])) != 0 || (s[pos] == '.' && !dot)))
    {
        if (s[pos] == '.')
            dot = true;
        else
            ++digits;
        ++pos;
    }
    if (digits == 0)
        return std::nullopt;

    // Hand-rolled instead of the floating-point std::from_chars, which Apple's libc++ only
    // offers from macOS 26, and std::strtod, which follows the C locale's decimal point.
    // All digits go into one integer mantissa, divided by a power of ten. Both are exact for
    // up to 15 digits, so the division rounds correctly, as from_chars would.
    static constexpr double powersOfTen[] = { 1e0,  1e1,  1e2,  1e3,  1e4,  1e5,  1e6,  1e7,
                                              1e8,  1e9,  1e10, 1e11, 1e12, 1e13, 1e14, 1e15,
                                              1e16, 1e17, 1e18, 1e19, 1e20, 1e21, 1e22 };
    double mantissa = 0.0;
    std::size_t fractionDigits = 0;
    auto afterDot = false;
    for (auto i = start; i < pos; ++i)
    {
        if (s[i] == '.')
        {
            afterDot = true;
            continue;
        }
        mantissa = mantissa * 10.0 + static_cast<double>(s[i] - '0');
        if (afterDot)
            ++fractionDigits;
    }
    const auto scale = fractionDigits < std::size(powersOfTen)
                           ? powersOfTen[fractionDigits]
                           : std::pow(10.0, static_cast<double>(fractionDigits));
    const auto value = mantissa / scale;

    return std::pair{ negative ? -value : value, pos };
}
} // namespace

int decimalsForStep(double step) noexcept
{
    if (step >= 1.0)
        return 0;
    if (step >= 0.1 - 1e-9)
        return 1;
    return 2;
}

std::string formatValue(const ValueFormat& format, double value, bool longForm)
{
    if (format.isChoice())
    {
        const auto last = static_cast<long>(format.choices.size()) - 1;
        const auto index = std::clamp(std::lround(value), 0L, last);
        return format.choices[static_cast<std::size_t>(index)];
    }

    const auto space = longForm ? " " : "";

    if (format.unit == "Hz")
    {
        // Switch to kHz on the value as shown (999.6 Hz shows as 1 kHz, not "1000Hz"), keeping the step visible:
        // a 1 Hz step needs three kHz decimals ("1.234kHz"). Never fewer than two.
        const auto scale = std::pow(10.0, std::max(0, format.decimals));
        if (std::abs(std::round(value * scale) / scale) >= 1000.0)
            return fixed(value / 1000.0, std::max(2, format.decimals + 3)) + space + "kHz";
    }

    auto text = fixed(value, format.decimals);
    if (format.showPlusSign && text.find_first_not_of("0.") != std::string::npos && text.front() != '-')
        text.insert(text.begin(), '+');

    if (!format.unit.empty())
        text += space + format.unit;
    return text;
}

std::optional<double> parseValue(const ValueFormat& format, std::string_view text)
{
    const auto typed = normalise(text);

    if (format.isChoice())
        return parseChoice(format, typed);

    const auto number = leadingNumber(typed);
    if (!number)
        return std::nullopt;

    auto [value, used] = *number;
    const auto rest = std::string_view{ typed }.substr(used);

    if (!rest.empty() && rest.front() == 'k')
        value *= 1000.0;
    else if (format.unit == "s" && rest == "ms")
        value /= 1000.0;
    else if (format.unit == "ms" && rest == "s")
        value *= 1000.0;

    if (!std::isfinite(value))
        return std::nullopt;

    return std::clamp(value, format.min, format.max);
}

} // namespace bokehwash::ui
