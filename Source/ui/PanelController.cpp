#include "ui/PanelController.h"

#include "ParameterIds.h"

#include "ui/LcdFont.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <span>

namespace bokehwash::ui::panel
{

namespace
{
// The plugin's own parameter IDs (ParameterIds.h), so they cannot drift from the layout.
constexpr std::string_view compOn = params::compOn, eqOn = params::eqOn, symOn = params::symOn,
                           revOn = params::revOn;
constexpr std::string_view order = params::order, output = params::output, inputLevel = params::inputLevel;

constexpr std::array<std::string_view, 4> compParams{ params::compThreshold, params::compRatio, params::compAttack,
                                                      params::compLevel };
constexpr std::array<std::string_view, 4> eqParams{ params::eqLow, params::eqMid, params::eqMidFreq, params::eqHigh };
constexpr std::array<std::string_view, 3> symParams{ params::symSpeed, params::symDepth, params::symMix };
constexpr std::array<std::string_view, 8> revParams{ params::reverbTime,    params::reverbHf,   params::reverbPreDelay,
                                                     params::reverbMix,     params::delayLeft,  params::delayRight,
                                                     params::delayFeedback, params::delayMix };

std::span<const std::string_view> parametersOf(Block block) noexcept
{
    switch (block)
    {
        case Block::comp: return compParams;
        case Block::eq: return eqParams;
        case Block::sym: return symParams;
        case Block::rev: break;
    }
    return revParams;
}

std::string_view onParameterOf(Block block) noexcept
{
    switch (block)
    {
        case Block::comp: return compOn;
        case Block::eq: return eqOn;
        case Block::sym: return symOn;
        case Block::rev: break;
    }
    return revOn;
}

std::u32string_view blockName(Block block) noexcept
{
    switch (block)
    {
        case Block::comp: return U"Compressor";
        case Block::eq: return U"Equalizer";
        case Block::sym: return U"Symphonic";
        case Block::rev: break;
    }
    return U"Reverb/Delay";
}

/** The LCD heading for a parameter: its group, then its name, in the unit's mixed case. */
std::u32string_view headingOf(std::string_view id) noexcept
{
    struct Entry
    {
        std::string_view id;
        std::u32string_view heading;
    };
    static constexpr Entry headings[] = {
        { params::compThreshold, U"Comp Threshold" }, { params::compRatio, U"Comp Ratio" },
        { params::compAttack, U"Comp Attack" },       { params::compLevel, U"Comp Level" },
        { params::eqLow, U"EQ Low" },                 { params::eqMid, U"EQ Mid" },
        { params::eqMidFreq, U"EQ Mid Freq" },        { params::eqHigh, U"EQ High" },
        { params::symSpeed, U"Sym Speed" },           { params::symDepth, U"Sym Depth" },
        { params::symMix, U"Sym Mix" },               { params::reverbTime, U"Rev Time" },
        { params::reverbHf, U"Rev HF" },              { params::reverbPreDelay, U"Rev Predelay" },
        { params::reverbMix, U"Rev Mix" },            { params::delayLeft, U"Dly Left" },
        { params::delayRight, U"Dly Right" },         { params::delayFeedback, U"Dly Feedback" },
        { params::delayMix, U"Dly Mix" },             { params::output, U"Output" },
        { params::inputLevel, U"Input Level" },       { params::order, U"Block Order" },
        { params::compOn, U"Compressor" },            { params::eqOn, U"Equalizer" },
        { params::symOn, U"Symphonic" },              { params::revOn, U"Reverb/Delay" },
    };
    for (const auto& e : headings)
        if (e.id == id)
            return e.heading;
    return U"";
}

bool isBlockSwitch(std::string_view id) noexcept
{
    return id == compOn || id == eqOn || id == symOn || id == revOn;
}

/** Decodes UTF-8 (the value texts are ASCII today, but a non-ASCII unit must not turn into two junk
    characters). A malformed sequence becomes U+FFFD, which the LCD font lacks, so the glyph tests catch it. */
std::u32string widen(std::string_view text)
{
    std::u32string out;
    out.reserve(text.size());
    for (std::size_t i = 0; i < text.size();)
    {
        const auto lead = static_cast<unsigned char>(text[i]);
        const auto length = lead < 0x80 ? 1u : (lead >> 5) == 0x6 ? 2u : (lead >> 4) == 0xE ? 3u : (lead >> 3) == 0x1E ? 4u : 0u;
        if (length == 0 || i + length > text.size())
        {
            out.push_back(U'\uFFFD');
            ++i;
            continue;
        }

        auto code = static_cast<char32_t>(length == 1 ? lead : lead & (0xFFu >> (length + 1)));
        auto valid = true;
        for (auto k = 1u; k < length; ++k)
        {
            const auto next = static_cast<unsigned char>(text[i + k]);
            valid = valid && (next >> 6) == 0x2;
            code = (code << 6) | (next & 0x3Fu);
        }
        out.push_back(valid ? code : U'\uFFFD');
        i += valid ? length : 1u;
    }
    return out;
}

/** Pads with spaces (or cuts) to a full line. */
Line padded(std::u32string text)
{
    text.resize(columns, U' ');
    return text;
}

Line centred(std::u32string_view text)
{
    const auto pad = text.size() < columns ? (columns - text.size()) / 2 : 0;
    return padded(std::u32string(pad, U' ') + std::u32string{ text });
}

/** `left` at the start of the line, `right` at its end, at least one space between them. */
Line leftRight(std::u32string_view left, std::u32string_view right)
{
    const auto used = left.size() + right.size();
    const auto gap = used < columns ? columns - used : 1;
    return padded(std::u32string{ left } + std::u32string(gap, U' ') + std::u32string{ right });
}

/** A 5-cell bar graph, 25 steps from empty to full. */
std::u32string bar(float proportion)
{
    const auto steps = static_cast<int>(std::lround(std::clamp(proportion, 0.0f, 1.0f) * 25.0f));
    std::u32string cells;
    for (auto i = 0; i < 5; ++i)
        cells.push_back(lcd::barCell + static_cast<char32_t>(std::clamp(steps - i * 5, 0, 5)));
    return cells;
}

struct UtilityItem
{
    enum Kind
    {
        output,
        order,
        display,
        factory
    } kind;
};
constexpr std::array<UtilityItem::Kind, 4> utilityItems{ UtilityItem::output, UtilityItem::order, UtilityItem::display,
                                                         UtilityItem::factory };
} // namespace

Controller::Controller(Host& h) : host(h) {}

std::string_view Controller::currentParameter() const noexcept
{
    const auto params = parametersOf(currentBlock);
    return params[std::min(parameterIndex, params.size() - 1)];
}

bool Controller::repeats(Key key) const noexcept
{
    if (key != Key::up && key != Key::down)
        return false;
    if (currentMode == Mode::utility && utilityItems[utilityIndex] == UtilityItem::factory)
        return false;
    return currentMode != Mode::memory && host.isPowered();
}

void Controller::flash(std::u32string_view first, std::u32string_view second, double now, double seconds)
{
    message = Message{ { padded(std::u32string{ first }), padded(std::u32string{ second }) }, now + seconds };
}

std::optional<Block> Controller::blockOf(Key key) const
{
    const auto revFirst = host.value(order) >= 0.5f;
    switch (key)
    {
        case Key::comp: return Block::comp;
        case Key::eq: return Block::eq;
        case Key::modRevFirst: return revFirst ? Block::rev : Block::sym;
        case Key::modRevSecond: return revFirst ? Block::sym : Block::rev;
        default: return std::nullopt;
    }
}

void Controller::press(Key key, double now)
{
    if (!host.isPowered())
        return;

    // Any key takes the display back from a message or readout, and any key but UP cancels a pending reset.
    message.reset();
    readout.reset();
    if (key != Key::up)
        factoryArmedUntil = 0.0;

    switch (key)
    {
        case Key::comp:
        case Key::eq:
        case Key::modRevFirst:
        case Key::modRevSecond:
        {
            const auto block = *blockOf(key);
            if (currentMode == Mode::param)
            {
                currentBlock = block;
                parameterIndex = 0;
            }
            else
                toggleBlock(block, now);
            break;
        }
        case Key::dist: flash(U"Dist", U"Not in plugin", now, 1.2); break;
        case Key::down: adjust(-1, now); break;
        case Key::up: adjust(1, now); break;
        case Key::sel:
            if (currentMode == Mode::param)
                parameterIndex = (parameterIndex + 1) % parametersOf(currentBlock).size();
            else if (currentMode == Mode::utility)
                utilityIndex = (utilityIndex + 1) % utilityItems.size();
            else
            {
                host.setValue(order, host.value(order) >= 0.5f ? 0.0f : 1.0f);
                flash(U"Block Order", orderText(), now, 1.3);
            }
            break;
        case Key::bypass:
            host.setBypassed(!host.isBypassed());
            flash(U"Bypass", host.isBypassed() ? U"ON" : U"OFF", now, 1.1);
            break;
        case Key::store:
            host.store();
            flash(U"Bokeh Wash", U"Stored!", now, 1.2);
            break;
        case Key::recall:
            host.recall();
            flash(U"Bokeh Wash", U"Recalled", now, 1.1);
            break;
        case Key::memory: currentMode = Mode::memory; break;
        case Key::param: currentMode = Mode::param; break;
        case Key::utility: currentMode = Mode::utility; break;
    }
}

void Controller::toggleBlock(Block block, double now)
{
    const auto id = onParameterOf(block);
    const auto on = host.value(id) < 0.5f;
    host.setValue(id, on ? 1.0f : 0.0f);
    flash(blockName(block), on ? U"ON" : U"OFF", now, 1.1);
}

void Controller::adjust(int direction, double now)
{
    switch (currentMode)
    {
        case Mode::param: nudge(currentParameter(), direction); break;
        case Mode::utility:
            switch (utilityItems[utilityIndex])
            {
                case UtilityItem::output: nudge(output, direction); break;
                case UtilityItem::order: host.setValue(order, direction > 0 ? 1.0f : 0.0f); break;
                case UtilityItem::display: host.setGreenDisplay(direction < 0); break;
                case UtilityItem::factory:
                    // Clears the STORED program too, which host undo can't bring back: ask first.
                    if (direction <= 0)
                        break;
                    if (now < factoryArmedUntil)
                    {
                        factoryArmedUntil = 0.0;
                        host.resetToFactory();
                        flash(U"Factory", U"Reset Done", now);
                    }
                    else
                    {
                        factoryArmedUntil = now + factoryConfirmSeconds;
                        flash(U"Reset All?", U"Up = Confirm", now, factoryConfirmSeconds);
                    }
                    break;
            }
            break;
        case Mode::memory: flash(U"Bokeh Wash", U"Single Program", now); break;
    }
}

void Controller::nudge(std::string_view id, int direction)
{
    if (const auto choices = host.choiceCount(id); choices > 0)
    {
        const auto index = static_cast<int>(std::lround(host.value(id))) + direction;
        host.setValue(id, static_cast<float>(std::clamp(index, 0, choices - 1)));
        return;
    }

    // 1 % of the travel per press, as the drawer's knobs; never stuck on a coarse step or a steep skew.
    const auto before = host.value(id);
    const auto position = host.normalised(id) + static_cast<float>(direction) * 0.01f;
    auto next = host.fromNormalised(id, position);
    if (next == before)
        next = host.fromNormalised(id, position + static_cast<float>(direction) * 0.004f);
    if (next == before)
        next = std::clamp(before + static_cast<float>(direction) * host.interval(id), host.fromNormalised(id, 0.0f),
                          host.fromNormalised(id, 1.0f));
    host.setValue(id, next);
}

void Controller::touched(std::string_view id, double now)
{
    if (!host.isPowered() || headingOf(id).empty())
        return;
    message.reset();
    readout = Readout{ std::string{ id }, now + readoutSeconds };
}

std::u32string Controller::orderText() const
{
    return host.value(order) >= 0.5f ? U"Rev > Mod" : U"Mod > Rev";
}

std::array<Line, 2> Controller::parameterLines(std::string_view id) const
{
    const auto heading = padded(std::u32string{ headingOf(id) });
    if (isBlockSwitch(id))
        return { heading, padded(host.value(id) >= 0.5f ? U"ON" : U"OFF") };
    const auto value = id == order ? orderText() : widen(host.text(id));
    return { heading, leftRight(value, bar(host.normalised(id))) };
}

std::array<Line, 2> Controller::readoutLines(std::string_view id) const
{
    if (id == inputLevel)
    {
        // The dial's printed 0-10 position on the left, the level in dB on the right.
        char dial[8];
        std::snprintf(dial, sizeof dial, "%.1f", static_cast<double>(host.normalised(id) * 10.0f));
        return { padded(U"Input Level"), leftRight(widen(dial), widen(host.text(id))) };
    }
    return parameterLines(id);
}

std::array<Line, 2> Controller::programLines() const
{
    // The original's second line names the chain after the EQ ("R>D > Sym"); dry when both blocks are off.
    const auto sym = host.value(symOn) >= 0.5f, rev = host.value(revOn) >= 0.5f;
    const std::u32string symText = U"Sym", revText = U"R\U00002192D";
    std::u32string chain;
    if (sym && rev)
        chain = host.value(order) >= 0.5f ? revText + U" \U00002192 " + symText : symText + U" \U00002192 " + revText;
    else
        chain = sym ? symText : rev ? revText : U"Dry";
    return { centred(U"Bokeh Wash"), centred(chain) };
}

std::array<Line, 2> Controller::utilityLines() const
{
    switch (utilityItems[utilityIndex])
    {
        case UtilityItem::output: return { padded(U"Util Output"), parameterLines(output)[1] };
        case UtilityItem::order: return { padded(U"Util Order"), padded(orderText()) };
        case UtilityItem::display:
            return { padded(U"Util Display"), padded(host.isGreenDisplay() ? U"Green" : U"LCD") };
        case UtilityItem::factory: break;
    }
    return { padded(U"Util Factory"), padded(U"Up = Reset All") };
}

void Controller::powerChanged(bool powered, double now)
{
    message.reset();
    readout.reset();
    currentMode = Mode::memory;
    factoryArmedUntil = 0.0;
    lampTestUntil = powered ? now + lampTestSeconds : 0.0;
}

Display Controller::display(double now) const
{
    Display d;
    if (!host.isPowered())
    {
        d.lines = { padded({}), padded({}) };
        return d;
    }

    if (now < lampTestUntil)
    {
        const Line full(static_cast<std::size_t>(columns), U'\U000025A0');
        d.lines = { full, full };
        d.number = "88";
        d.dot = true;
        d.bypass = true;
        return d;
    }

    d.number = "40";
    d.dot = host.isEdited();
    d.bypass = host.isBypassed();

    if (message && now < message->until)
        d.lines = message->lines;
    else if (readout && now < readout->until)
        d.lines = readoutLines(readout->id);
    else if (currentMode == Mode::param)
        d.lines = parameterLines(currentParameter());
    else if (currentMode == Mode::utility)
        d.lines = utilityLines();
    else
        d.lines = programLines();
    return d;
}

} // namespace bokehwash::ui::panel
