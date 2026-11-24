#include "ui/LcdFont.h"
#include "ui/PanelController.h"
#include "ui/ValueText.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

using namespace bokehwash::ui::panel;

namespace
{
/** Parameters with linear ranges, enough to drive the controller. Their text comes from the real formatValue, with
    the units, signs and choice names of Source/Parameters.cpp and Source/ui/ParameterInfo.cpp, so the LCD tests
    see what the plugin prints. */
class FakeHost final : public Host
{
public:
    struct Param
    {
        float min, max, interval, value;
        int choices = 0;
    };

    FakeHost()
    {
        params = {
            { "comp_on", { 0, 1, 1, 1, 2 } },          { "eq_on", { 0, 1, 1, 1, 2 } },
            { "sym_on", { 0, 1, 1, 1, 2 } },           { "rev_on", { 0, 1, 1, 1, 2 } },
            { "comp_threshold", { -60, 0, 0.1f, -40 } }, { "comp_ratio", { 0, 3, 1, 0, 4 } },
            { "comp_attack", { 1, 20, 0.1f, 1.1f } },  { "comp_level", { -41, 24, 0.1f, 15 } },
            { "eq_low", { -15, 15, 0.1f, 1 } },        { "eq_mid", { -15, 15, 0.1f, -5 } },
            { "eq_mid_freq", { 400, 6300, 1, 1000 } }, { "eq_high", { -15, 15, 0.1f, 0 } },
            { "sym_speed", { 0.1f, 20, 0.01f, 1.6f } }, { "sym_depth", { 0, 100, 1, 75 } },
            { "sym_mix", { 0, 100, 1, 55 } },          { "rev_time", { 0.3f, 40, 0.1f, 3.4f } },
            { "rev_hf", { 1, 10, 1, 6 } },             { "rev_predelay", { 0, 200, 0.1f, 20 } },
            { "rev_mix", { 0, 100, 1, 100 } },         { "dly_left", { 0.1f, 740, 0.1f, 250 } },
            { "dly_right", { 0.1f, 740, 0.1f, 380 } }, { "dly_feedback", { 0, 100, 1, 72 } },
            { "dly_mix", { 0, 100, 1, 70 } },          { "input_level", { -24, 12, 0.1f, 0 } },
            { "order", { 0, 1, 1, 1, 2 } },            { "output", { -24, 6, 0.1f, 0 } },
        };
        factory = params;

        // Units as Parameters.cpp labels them; "+" as ParameterInfo.cpp prints them.
        const std::map<std::string, std::pair<std::string, bool>> units{
            { "comp_threshold", { "dB", false } }, { "comp_attack", { "ms", false } },
            { "comp_level", { "dB", true } },      { "eq_low", { "dB", true } },
            { "eq_mid", { "dB", true } },          { "eq_mid_freq", { "Hz", false } },
            { "eq_high", { "dB", true } },         { "sym_speed", { "Hz", false } },
            { "sym_depth", { "%", false } },       { "sym_mix", { "%", false } },
            { "rev_time", { "s", false } },        { "rev_hf", { "", false } },
            { "rev_predelay", { "ms", false } },   { "rev_mix", { "%", false } },
            { "dly_left", { "ms", false } },       { "dly_right", { "ms", false } },
            { "dly_feedback", { "%", false } },    { "dly_mix", { "%", false } },
            { "input_level", { "dB", true } },     { "output", { "dB", true } },
        };
        const std::map<std::string, std::vector<std::string>> choices{
            { "comp_ratio", { "2:1", "4:1", "8:1", "INF:1" } },
            { "order", { "MOD > REV", "REV > MOD" } },
        };
        for (const auto& [id, p] : params)
        {
            bokehwash::ui::ValueFormat f;
            f.min = p.min;
            f.max = p.max;
            if (const auto c = choices.find(id); c != choices.end())
            {
                f.choices = c->second;
                f.decimals = 0;
            }
            else
            {
                f.decimals = bokehwash::ui::decimalsForStep(p.interval);
                if (const auto u = units.find(id); u != units.end())
                {
                    f.unit = u->second.first;
                    f.showPlusSign = u->second.second;
                }
            }
            formats[id] = f;
        }
    }

    float value(std::string_view id) const override { return at(id).value; }
    void setValue(std::string_view id, float v) override
    {
        auto& p = params.at(std::string{ id });
        p.value = std::clamp(v, p.min, p.max);
        ++sets;
    }
    float normalised(std::string_view id) const override
    {
        const auto& p = at(id);
        return (p.value - p.min) / (p.max - p.min);
    }
    float fromNormalised(std::string_view id, float proportion) const override
    {
        const auto& p = at(id);
        const auto v = p.min + std::clamp(proportion, 0.0f, 1.0f) * (p.max - p.min);
        return std::clamp(p.min + std::round((v - p.min) / p.interval) * p.interval, p.min, p.max);
    }
    float interval(std::string_view id) const override { return at(id).interval; }
    int choiceCount(std::string_view id) const override { return at(id).choices; }
    std::string text(std::string_view id) const override
    {
        return bokehwash::ui::formatValue(formats.at(std::string{ id }), static_cast<double>(value(id)));
    }

    bool isEdited() const override
    {
        const auto& base = stored ? *stored : factory;
        return std::any_of(params.begin(), params.end(),
                           [&](const auto& kv) { return kv.second.value != base.at(kv.first).value; });
    }
    void store() override { stored = params; }
    void recall() override { params = stored ? *stored : factory; }
    void resetToFactory() override
    {
        params = factory;
        stored.reset();
    }

    bool isGreenDisplay() const override { return green; }
    void setGreenDisplay(bool g) override { green = g; }
    bool isPowered() const override { return powered; }
    bool isBypassed() const override { return bypassed; }
    void setBypassed(bool b) override { bypassed = b; }

    std::map<std::string, Param> params, factory;
    std::map<std::string, bokehwash::ui::ValueFormat> formats;
    std::optional<std::map<std::string, Param>> stored;
    bool green = false, powered = true, bypassed = false;
    int sets = 0;

private:
    const Param& at(std::string_view id) const { return params.at(std::string{ id }); }
};

std::string narrow(const Line& line)
{
    std::string s;
    for (const auto c : line)
        s += c < 0x80 ? static_cast<char>(c) : '#';
    return s;
}

std::string trimmed(const Line& line)
{
    auto s = narrow(line);
    s.erase(s.find_last_not_of(' ') + 1);
    s.erase(0, s.find_first_not_of(' '));
    return s;
}

void checkDrawable(const Display& d)
{
    for (const auto& line : d.lines)
    {
        CHECK(line.size() == static_cast<std::size_t>(columns));
        for (const auto c : line)
        {
            INFO("character U+" << std::hex << static_cast<unsigned>(c) << " in \"" << narrow(line) << "\"");
            CHECK(bokehwash::ui::lcd::glyphFor(c).has_value());
        }
    }
}
} // namespace

TEST_CASE("Panel: the program screen names the chain", "[ui][panel]")
{
    FakeHost host;
    Controller panel{ host };

    auto d = panel.display(0.0);
    CHECK(trimmed(d.lines[0]) == "Bokeh Wash");
    CHECK(trimmed(d.lines[1]) == "R#D # Sym"); // reverb first (order 1), arrows drawn as '#'
    CHECK(d.number == "40");
    CHECK_FALSE(d.dot);

    host.setValue("sym_on", 0);
    CHECK(trimmed(panel.display(0.0).lines[1]) == "R#D");
    host.setValue("rev_on", 0);
    CHECK(trimmed(panel.display(0.0).lines[1]) == "Dry");
    CHECK(panel.display(0.0).dot); // edited, nothing stored
}

TEST_CASE("Panel: on the program screen, effect keys switch blocks and SEL swaps the order", "[ui][panel]")
{
    FakeHost host;
    Controller panel{ host };

    panel.press(Key::comp, 0.0);
    CHECK(host.value("comp_on") == 0.0f);
    CHECK(trimmed(panel.display(0.5).lines[0]) == "Compressor");
    CHECK(trimmed(panel.display(0.5).lines[1]) == "OFF");
    CHECK(trimmed(panel.display(2.0).lines[0]) == "Bokeh Wash"); // the message has gone

    panel.press(Key::sel, 3.0);
    CHECK(host.value("order") == 0.0f);
    CHECK(trimmed(panel.display(3.5).lines[1]) == "Mod > Rev");

    const auto before = host.sets;
    panel.press(Key::up, 5.0); // no value to change here
    CHECK(host.sets == before);
    CHECK(trimmed(panel.display(5.1).lines[1]) == "Single Program");
    CHECK_FALSE(panel.repeats(Key::up));
}

TEST_CASE("Panel: the 4th and 5th keys follow the MOD / REV order", "[ui][panel]")
{
    FakeHost host;
    Controller panel{ host };

    // REV > MOD (the factory order): REV sits over the 4th key, MOD over the 5th.
    REQUIRE(host.value("order") == 1.0f);
    CHECK(panel.blockOf(Key::modRevFirst) == Block::rev);
    CHECK(panel.blockOf(Key::modRevSecond) == Block::sym);
    panel.press(Key::modRevFirst, 0.0);
    CHECK(host.value("rev_on") == 0.0f);
    CHECK(host.value("sym_on") == 1.0f);
    panel.press(Key::modRevSecond, 0.0);
    CHECK(host.value("sym_on") == 0.0f);

    // MOD > REV: they swap.
    host.setValue("order", 0.0f);
    host.setValue("rev_on", 1.0f);
    host.setValue("sym_on", 1.0f);
    CHECK(panel.blockOf(Key::modRevFirst) == Block::sym);
    CHECK(panel.blockOf(Key::modRevSecond) == Block::rev);
    panel.press(Key::modRevFirst, 0.0);
    CHECK(host.value("sym_on") == 0.0f);
    CHECK(host.value("rev_on") == 1.0f);

    // In PARAM they pick the block printed around them.
    panel.press(Key::param, 0.0);
    panel.press(Key::modRevSecond, 0.0);
    CHECK(panel.block() == Block::rev);
    host.setValue("order", 1.0f);
    panel.press(Key::modRevSecond, 0.0);
    CHECK(panel.block() == Block::sym);

    CHECK_FALSE(panel.blockOf(Key::dist).has_value());
    CHECK_FALSE(panel.blockOf(Key::sel).has_value());
}

TEST_CASE("Panel: PARAM mode edits the selected block's parameters", "[ui][panel]")
{
    FakeHost host;
    Controller panel{ host };

    panel.press(Key::param, 0.0);
    CHECK(panel.mode() == Mode::param);
    CHECK(panel.repeats(Key::up));
    CHECK(panel.currentParameter() == "comp_threshold");
    CHECK(trimmed(panel.display(0.0).lines[0]) == "Comp Threshold");

    panel.press(Key::up, 0.0); // 1 % of 60 dB
    CHECK(host.value("comp_threshold") == Catch::Approx(-39.4f));
    panel.press(Key::down, 0.0);
    panel.press(Key::down, 0.0);
    CHECK(host.value("comp_threshold") == Catch::Approx(-40.6f));

    panel.press(Key::sel, 0.0); // ratio: a choice, one step per press, clamped
    CHECK(panel.currentParameter() == "comp_ratio");
    for (auto i = 0; i < 6; ++i)
        panel.press(Key::up, 0.0);
    CHECK(host.value("comp_ratio") == 3.0f);

    panel.press(Key::modRevFirst, 0.0); // REV > MOD: the 4th key is REV; picks the block, does not switch it
    CHECK(panel.block() == Block::rev);
    CHECK(host.value("rev_on") == 1.0f);
    for (auto i = 0; i < 4; ++i)
        panel.press(Key::sel, 0.0);
    CHECK(panel.currentParameter() == "dly_left");
    for (auto i = 0; i < 4; ++i)
        panel.press(Key::sel, 0.0);
    CHECK(panel.currentParameter() == "rev_time"); // wraps around

    // Never stuck: the smallest step still moves at the end of a coarse range.
    panel.press(Key::eq, 0.0);
    for (auto i = 0; i < 2; ++i)
        panel.press(Key::sel, 0.0);
    CHECK(panel.currentParameter() == "eq_mid_freq");
    panel.press(Key::up, 0.0);
    CHECK(host.value("eq_mid_freq") > 1000.0f);
}

TEST_CASE("Panel: UTILITY mode", "[ui][panel]")
{
    FakeHost host;
    Controller panel{ host };
    panel.press(Key::utility, 0.0);

    CHECK(trimmed(panel.display(0.0).lines[0]) == "Util Output");
    panel.press(Key::up, 0.0);
    CHECK(host.value("output") == Catch::Approx(0.3f));

    panel.press(Key::sel, 0.0);
    CHECK(trimmed(panel.display(0.0).lines[0]) == "Util Order");
    panel.press(Key::down, 0.0);
    CHECK(host.value("order") == 0.0f);

    panel.press(Key::sel, 0.0);
    panel.press(Key::down, 0.0);
    CHECK(host.green);
    CHECK(trimmed(panel.display(0.0).lines[1]) == "Green");
    panel.press(Key::up, 0.0);
    CHECK_FALSE(host.green);

    panel.press(Key::sel, 0.0);
    CHECK(trimmed(panel.display(0.0).lines[1]) == "Up = Reset All");
    CHECK_FALSE(panel.repeats(Key::up)); // a held key never resets twice
    panel.press(Key::down, 0.0); // down does nothing here
    CHECK(host.value("order") == 0.0f);
    panel.press(Key::up, 0.0); // the first press only asks
    CHECK(host.value("order") == 0.0f);
    CHECK(trimmed(panel.display(0.1).lines[0]) == "Reset All?");
    panel.press(Key::up, 1.0);
    CHECK(host.value("order") == 1.0f);
    CHECK(host.value("output") == 0.0f);
    CHECK(trimmed(panel.display(1.1).lines[1]) == "Reset Done");
}

TEST_CASE("Panel: a factory reset needs a second UP in time", "[ui][panel]")
{
    FakeHost host;
    Controller panel{ host };
    panel.press(Key::utility, 0.0);
    for (auto i = 0; i < 3; ++i)
        panel.press(Key::sel, 0.0);
    host.setValue("eq_low", 6.0f);
    panel.press(Key::store, 0.0);

    const auto resets = [&] { return host.value("eq_low") != 6.0f; };

    SECTION("too late: the second press asks again")
    {
        panel.press(Key::up, 0.0);
        panel.press(Key::up, Controller::factoryConfirmSeconds + 0.1);
        CHECK_FALSE(resets());
        CHECK(trimmed(panel.display(Controller::factoryConfirmSeconds + 0.2).lines[0]) == "Reset All?");
    }
    SECTION("another key cancels")
    {
        panel.press(Key::up, 0.0);
        panel.press(Key::down, 0.5);
        panel.press(Key::up, 1.0);
        CHECK_FALSE(resets());
    }
    SECTION("POWER cycling cancels")
    {
        panel.press(Key::up, 0.0);
        panel.powerChanged(true, 0.5);
        panel.press(Key::utility, 1.0);
        for (auto i = 0; i < 3; ++i)
            panel.press(Key::sel, 1.0);
        panel.press(Key::up, 1.5); // UTILITY / SEL cancelled it: asks again
        CHECK_FALSE(resets());
    }
    SECTION("in time: resets and clears the memory")
    {
        panel.press(Key::up, 0.0);
        panel.press(Key::up, 2.0);
        CHECK(resets());
        CHECK(panel.display(2.1).dot == false);
        panel.press(Key::recall, 3.0); // nothing stored: back to factory, not to 6 dB
        CHECK(resets());
    }
}

TEST_CASE("Panel: STORE, RECALL and the edited dot", "[ui][panel]")
{
    FakeHost host;
    Controller panel{ host };

    host.setValue("eq_low", 6.0f);
    CHECK(panel.display(0.0).dot);
    panel.press(Key::store, 0.0);
    CHECK_FALSE(panel.display(0.0).dot);
    CHECK(trimmed(panel.display(0.1).lines[1]) == "Stored!");

    host.setValue("eq_low", -3.0f);
    panel.press(Key::recall, 1.0);
    CHECK(host.value("eq_low") == 6.0f);
}

TEST_CASE("Panel: a control moved elsewhere shows a readout", "[ui][panel]")
{
    FakeHost host;
    Controller panel{ host };

    panel.touched("dly_feedback", 0.0);
    auto d = panel.display(0.5);
    CHECK(trimmed(d.lines[0]) == "Dly Feedback");
    CHECK(narrow(d.lines[1]).substr(0, 3) == "72%");
    CHECK(trimmed(panel.display(2.0).lines[0]) == "Bokeh Wash");

    panel.touched("input_level", 3.0);
    CHECK(trimmed(panel.display(3.1).lines[0]) == "Input Level");
    CHECK(narrow(panel.display(3.1).lines[1]).substr(0, 3) == "6.7"); // 0 dB of -24..12 on a linear fake

    panel.press(Key::memory, 3.2); // a key takes the display back
    CHECK(trimmed(panel.display(3.3).lines[0]) == "Bokeh Wash");

    panel.touched("not_a_parameter", 4.0);
    CHECK(trimmed(panel.display(4.1).lines[0]) == "Bokeh Wash");
}

TEST_CASE("Panel: bypass and power", "[ui][panel]")
{
    FakeHost host;
    Controller panel{ host };

    panel.press(Key::bypass, 0.0);
    CHECK(host.bypassed);
    CHECK(panel.display(0.0).bypass);

    host.powered = false;
    const auto off = panel.display(0.0);
    CHECK(off.number.empty());
    CHECK(trimmed(off.lines[0]).empty());
    panel.press(Key::bypass, 0.0); // keys do nothing while off
    CHECK(host.bypassed);
}

TEST_CASE("Panel: powering up runs the lamp test, then the program screen", "[ui][panel]")
{
    FakeHost host;
    Controller panel{ host };
    panel.press(Key::param, 0.0);
    REQUIRE(panel.mode() == Mode::param);

    host.powered = false;
    panel.powerChanged(false, 1.0);
    CHECK(panel.mode() == Mode::memory);

    host.powered = true;
    panel.powerChanged(true, 2.0);
    const auto lamp = panel.display(2.1);
    CHECK(lamp.number == "88");
    CHECK(lamp.dot);
    CHECK(lamp.bypass);
    for (const auto& line : lamp.lines)
        CHECK(line == Line(static_cast<std::size_t>(columns), U'\U000025A0'));
    checkDrawable(lamp);

    const auto after = panel.display(2.0 + Controller::lampTestSeconds + 0.01);
    CHECK(after.number == "40");
    CHECK(trimmed(after.lines[0]) == "Bokeh Wash");
}

TEST_CASE("Panel: every screen uses only characters the LCD has", "[ui][panel]")
{
    FakeHost host;
    Controller panel{ host };
    auto t = 0.0;
    const auto check = [&] {
        checkDrawable(panel.display(t));
        t += 10.0;
    };

    check();
    for (const auto key : { Key::comp, Key::dist, Key::eq, Key::modRevFirst, Key::modRevSecond, Key::sel, Key::bypass, Key::store,
                            Key::recall, Key::up })
    {
        panel.press(key, t);
        checkDrawable(panel.display(t + 0.1));
        check();
    }

    panel.press(Key::param, t);
    for (const auto key : { Key::comp, Key::eq, Key::modRevFirst, Key::modRevSecond })
    {
        panel.press(key, t);
        for (auto i = 0; i < 8; ++i)
        {
            check();
            panel.press(Key::sel, t);
        }
    }

    panel.press(Key::utility, t);
    for (auto i = 0; i < 4; ++i)
    {
        check();
        panel.press(Key::sel, t);
    }

    for (const auto& [id, param] : host.params)
    {
        panel.touched(id, t);
        checkDrawable(panel.display(t + 0.1));
    }
}

TEST_CASE("Panel: every parameter's value text fits the LCD and its font", "[ui][panel]")
{
    FakeHost host;
    Controller panel{ host };
    auto t = 0.0;

    // Each value at the ends and across the range, as a readout: the longest texts ("6.300kHz", "-41.0dB",
    // "INF:1") and every unit and sign the plugin prints.
    for (const auto& [id, param] : host.params)
        for (auto i = 0; i <= 10; ++i)
        {
            host.setValue(id, host.fromNormalised(id, static_cast<float>(i) / 10.0f));
            panel.touched(id, t);
            const auto d = panel.display(t + 0.1);
            INFO(id << " = " << host.text(id));
            checkDrawable(d);
            // The value is shown whole: the bar graph never cuts it.
            if (id != "input_level" && param.choices != 2)
                CHECK(narrow(d.lines[1]).rfind(host.text(id), 0) == 0);
            t += 10.0;
        }
}
