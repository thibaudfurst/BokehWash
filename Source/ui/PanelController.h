#pragma once

// Plain C++20, no JUCE: the front panel's keys and LCD run on it, and the Catch2 tests drive it through a fake
// Host. Times are in seconds on any steady clock the caller likes.

#include <array>
#include <optional>
#include <string>
#include <string_view>

namespace bokehwash::ui::panel
{

/** Characters per LCD line (a 15 x 2 HD44780-style dot matrix). */
inline constexpr int columns = 15;

/** One LCD line: exactly `columns` characters (see LcdFont.h for the ones the display has). */
using Line = std::u32string;

/** Everything the LCD shows. */
struct Display
{
    std::array<Line, 2> lines;
    std::string number; ///< the 7-segment program number ("40"), empty when the unit is off
    bool dot = false;   ///< the number's decimal point: the program is edited and not stored
    bool bypass = false;

    bool operator==(const Display&) const = default;
};

enum class Key
{
    comp,
    dist,
    eq,
    modRevFirst,  ///< the 4th effect key: whichever of MOD / REV comes first in the lit order row
    modRevSecond, ///< the 5th effect key: whichever comes second
    down,
    up,
    sel,
    bypass,
    store,
    memory,
    recall,
    param,
    utility
};

enum class Mode
{
    memory,  ///< the program screen; effect keys switch blocks, SEL swaps MOD / REV
    param,   ///< editing one block's parameters; effect keys pick the block, SEL steps through them
    utility, ///< output, order, display style, factory reset
};

enum class Block
{
    comp,
    eq,
    sym,
    rev
};

/** What the controller needs from the plugin. Values are plain (in the parameter's own units); IDs are the
    APVTS parameter IDs. */
class Host
{
public:
    virtual ~Host() = default;

    [[nodiscard]] virtual float value(std::string_view id) const = 0;
    /** Sets a parameter as one complete gesture. */
    virtual void setValue(std::string_view id, float plainValue) = 0;
    [[nodiscard]] virtual float normalised(std::string_view id) const = 0;
    /** The plain value at a 0..1 position, snapped to the parameter's interval. */
    [[nodiscard]] virtual float fromNormalised(std::string_view id, float proportion) const = 0;
    /** The parameter's smallest step in plain units. */
    [[nodiscard]] virtual float interval(std::string_view id) const = 0;
    /** Number of choices for a choice or bool parameter, 0 for a continuous one. */
    [[nodiscard]] virtual int choiceCount(std::string_view id) const = 0;
    /** The value as the drawer's readout prints it ("-40.0dB"). */
    [[nodiscard]] virtual std::string text(std::string_view id) const = 0;

    /** The program differs from the stored one (or from the factory values when nothing is stored). */
    [[nodiscard]] virtual bool isEdited() const = 0;
    virtual void store() = 0;
    virtual void recall() = 0;
    virtual void resetToFactory() = 0;

    [[nodiscard]] virtual bool isGreenDisplay() const = 0;
    virtual void setGreenDisplay(bool green) = 0;

    [[nodiscard]] virtual bool isPowered() const = 0;
    [[nodiscard]] virtual bool isBypassed() const = 0;
    virtual void setBypassed(bool bypassed) = 0;
};

/** The front panel's menu logic, after the original unit: MEMORY / PARAM / UTILITY modes, the effect keys,
    SEL/ASN, the up / down keys, STORE / RECALL, and what the LCD shows (including short messages after a key
    press and a readout while a control elsewhere is being moved). */
class Controller
{
public:
    explicit Controller(Host& host);

    void press(Key key, double now);

    /** Up / down repeat while held, except on the program screen (where they only show a message) and on
        UTILITY > Factory (one reset per confirmed press, never a held key). */
    [[nodiscard]] bool repeats(Key key) const noexcept;

    /** A control outside the panel (drawer knob, INPUT LEVEL) moved `id`: show it for a moment. */
    void touched(std::string_view id, double now);

    /** POWER switched (from the panel or the host's bypass), or the panel just opened powered: back to the
        program screen, and on power-up a short lamp test first (every dot, "88", the point and BYPASS lit). */
    void powerChanged(bool powered, double now);

    [[nodiscard]] Display display(double now) const;

    [[nodiscard]] Mode mode() const noexcept { return currentMode; }
    [[nodiscard]] Block block() const noexcept { return currentBlock; }
    /** The block an effect key acts on, nothing for the other keys. The 4th and 5th keys follow the order: with
        REV > MOD the 4th is REV and the 5th MOD, as the lit row of labels around them shows. */
    [[nodiscard]] std::optional<Block> blockOf(Key key) const;
    /** The parameter PARAM mode is editing. */
    [[nodiscard]] std::string_view currentParameter() const noexcept;

    static constexpr double flashSeconds = 1.5;
    static constexpr double readoutSeconds = 1.6;
    static constexpr double lampTestSeconds = 0.65;
    /** UTILITY > Factory: the first UP asks, a second UP within this time resets (any other key cancels). */
    static constexpr double factoryConfirmSeconds = 3.0;

private:
    struct Message
    {
        std::array<Line, 2> lines;
        double until = 0.0;
    };
    struct Readout
    {
        std::string id;
        double until = 0.0;
    };

    void flash(std::u32string_view first, std::u32string_view second, double now, double seconds = flashSeconds);
    void adjust(int direction, double now);
    void nudge(std::string_view id, int direction);
    void toggleBlock(Block block, double now);

    [[nodiscard]] std::array<Line, 2> parameterLines(std::string_view id) const;
    [[nodiscard]] std::array<Line, 2> readoutLines(std::string_view id) const;
    [[nodiscard]] std::array<Line, 2> programLines() const;
    [[nodiscard]] std::array<Line, 2> utilityLines() const;
    [[nodiscard]] std::u32string orderText() const;

    Host& host;
    Mode currentMode = Mode::memory;
    Block currentBlock = Block::comp;
    std::size_t parameterIndex = 0;
    std::size_t utilityIndex = 0;
    std::optional<Message> message;
    std::optional<Readout> readout;
    double lampTestUntil = 0.0;
    double factoryArmedUntil = 0.0; ///< the first UP on Factory asked for confirmation until then
};

} // namespace bokehwash::ui::panel
