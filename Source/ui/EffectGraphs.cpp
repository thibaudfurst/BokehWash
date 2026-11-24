#include "ui/EffectGraphs.h"

#include "Parameters.h"
#include "ui/Fonts.h"
#include "ui/GraphMath.h"
#include "ui/LedBar.h"
#include "ui/Theme.h"

#include <array>
#include <cmath>

namespace bokehwash::ui
{

namespace
{
// Shared by every graph: the baseline (axis or time line) sits `baseOffset` above the
// bottom edge and the label row `labelOffset` above it, so the graphs line up across the drawer.
constexpr float baseOffset = 28.0f;
constexpr float labelOffset = 13.0f;
constexpr float pi = juce::MathConstants<float>::pi;

const juce::Colour& ink() { return theme::colours::plateInk; }
const juce::Colour& inkDim() { return theme::colours::plateInkDim; }

juce::Font graphFont() { return juce::Font{ labelFont(10.5f, Weight::semiBold) }; }

float textWidth(const juce::Font& font, const juce::String& text)
{
    return juce::GlyphArrangement::getStringWidth(font, text);
}

void segment(juce::Graphics& g, float x1, float y1, float x2, float y2, float thickness)
{
    g.drawLine(x1, y1, x2, y2, thickness);
}

void dashed(juce::Graphics& g, float x1, float y1, float x2, float y2)
{
    static constexpr float dashes[] = { 2.0f, 3.0f };
    g.drawDashedLine({ x1, y1, x2, y2 }, dashes, 2, 1.0f);
}

enum class Align
{
    left,
    centre,
    right
};

/** Text with its middle on `y` (canvas textBaseline "middle"). */
void text(juce::Graphics& g, const juce::String& s, float x, float y, Align align = Align::centre, bool dim = false,
          const juce::Font& font = graphFont())
{
    const auto width = textWidth(font, s);
    const auto left = align == Align::left ? x : align == Align::centre ? x - width / 2.0f : x - width;
    g.setColour(dim ? inkDim() : ink());
    g.setFont(font);
    g.drawSingleLineText(s, juce::roundToInt(left), juce::roundToInt(y + (font.getAscent() - font.getDescent()) / 2.0f));
}

enum class Direction
{
    left,
    right,
    up,
    down
};

/** A small filled triangle with its tip on (x, y). */
void arrow(juce::Graphics& g, float x, float y, Direction direction, float size = 2.8f)
{
    const auto [dx, dy] = direction == Direction::left    ? std::pair{ 1.0f, 0.0f }
                          : direction == Direction::right ? std::pair{ -1.0f, 0.0f }
                          : direction == Direction::up    ? std::pair{ 0.0f, 1.0f }
                                                          : std::pair{ 0.0f, -1.0f };
    const auto length = size * 1.5f;
    juce::Path p;
    p.addTriangle(x, y, x + dx * length - dy * size, y + dy * length - dx * size, x + dx * length + dy * size,
                  y + dy * length + dx * size);
    g.setColour(ink());
    g.fillPath(p);
}

/** <-LABEL->, or a compact <LABEL> when the span is short. `minLeft` keeps a compact label clear of what was drawn
    to its left; returns the right edge of what was drawn. */
float dimensionLine(juce::Graphics& g, float x1, float x2, float y, const juce::String& label, float graphWidth,
                    float minLeft = 0.0f)
{
    const auto font = graphFont();
    const auto tw = textWidth(font, label);
    auto mid = (x1 + x2) / 2.0f;
    g.setColour(ink());
    if (x2 - x1 >= tw + 22.0f)
    {
        segment(g, x1 + 2.0f, y, mid - tw / 2.0f - 3.0f, y, 1.0f);
        segment(g, mid + tw / 2.0f + 3.0f, y, x2 - 2.0f, y, 1.0f);
        arrow(g, x1, y, Direction::left);
        arrow(g, x2, y, Direction::right);
        text(g, label, mid, y + 0.5f);
        return x2;
    }
    mid = juce::jlimit(std::max(minLeft, 0.0f) + tw / 2.0f + 11.0f, graphWidth - tw / 2.0f - 11.0f, mid);
    arrow(g, mid - tw / 2.0f - 6.0f, y, Direction::left);
    arrow(g, mid + tw / 2.0f + 6.0f, y, Direction::right);
    text(g, label, mid, y + 0.5f);
    return mid + tw / 2.0f + 10.0f;
}

/** The infinity sign as a small lemniscate, so it matches the printed lines. */
void infinity(juce::Graphics& g, float x, float y, bool dim)
{
    juce::Path p;
    for (auto i = 0; i <= 40; ++i)
    {
        const auto t = static_cast<float>(i) / 40.0f * 2.0f * pi;
        const auto d = 1.0f + std::sin(t) * std::sin(t);
        const juce::Point<float> point{ x + 4.2f * std::cos(t) / d, y + 4.2f * std::sin(t) * std::cos(t) / d };
        if (i == 0)
            p.startNewSubPath(point);
        else
            p.lineTo(point);
    }
    g.setColour(dim ? inkDim() : ink());
    g.strokePath(p, juce::PathStrokeType{ 1.3f, juce::PathStrokeType::curved });
}

void strokeCurve(juce::Graphics& g, const juce::Path& p, float thickness, juce::Colour colour)
{
    g.setColour(colour);
    g.strokePath(p, juce::PathStrokeType{ thickness, juce::PathStrokeType::curved, juce::PathStrokeType::butt });
}

/** Adds a polyline point; the first one starts the line. (Path::isEmpty() can't tell: a lone move counts as empty.) */
void addPoint(juce::Path& p, bool first, float x, float y)
{
    if (first)
        p.startNewSubPath(x, y);
    else
        p.lineTo(x, y);
}

} // namespace

// ---------------------------------------------------------------------------------------------------------------

EffectGraph::EffectGraph(juce::AudioProcessorValueTreeState& state, std::initializer_list<const char*> parameterIds)
{
    setInterceptsMouseClicks(false, false);
    setPaintingIsUnclipped(false);
    setAccessible(false); // a picture of the knobs next to it, which screen readers already reach
    for (const auto* id : parameterIds)
    {
        auto* source = state.getRawParameterValue(id);
        jassert(source != nullptr);
        sources.push_back(source);
        values.push_back(source->load());
    }
}

void EffectGraph::poll()
{
    auto changed = false;
    for (std::size_t i = 0; i < sources.size(); ++i)
    {
        const auto v = sources[i]->load();
        changed = changed || !juce::exactlyEqual(v, values[i]);
        values[i] = v;
    }
    if (changed)
        repaint();
}

// ---------------------------------------------------------------------------------------------------------------
// COMPRESSOR

namespace
{
enum CompValue
{
    compThreshold,
    compRatio,
    compLevel
};
constexpr int grLedCount = 8;
constexpr float grDbPerLed = 3.0f;
constexpr float meterWidth = 11.0f;
} // namespace

CompressorGraph::CompressorGraph(juce::AudioProcessorValueTreeState& state)
    : EffectGraph(state, { params::compThreshold, params::compRatio, params::compLevel })
{
}

juce::Rectangle<float> CompressorGraph::meterSlot() const
{
    const auto w = static_cast<float>(getWidth());
    return { w - meterWidth, 4.0f, meterWidth, static_cast<float>(getHeight()) - 4.0f - baseOffset };
}

void CompressorGraph::setGainReduction(float decibels)
{
    // An LED lights half a dB into its 3 dB step, so the meter rests dark at no reduction.
    const auto lit = graph::litLeds(decibels, 0.5, grDbPerLed, grLedCount);
    if (lit != litLeds)
    {
        litLeds = lit;
        repaint(meterSlot().expanded(4.0f).getSmallestIntegerContainer());
    }
}

void CompressorGraph::paint(juce::Graphics& g)
{
    const auto w = static_cast<float>(getWidth());
    const auto h = static_cast<float>(getHeight());
    const auto threshold = value(compThreshold);
    const auto ratio = juce::roundToInt(value(compRatio));
    const auto level = value(compLevel);
    const auto out = [&](float in) {
        return static_cast<float>(graph::compressorOutputDb(in, threshold, ratio, level));
    };

    const auto x0 = 4.0f, y0 = 16.0f, pw = w - 80.0f, ph = h - baseOffset - 0.5f - y0;
    const auto X = [&](float db) { return x0 + (db + 60.0f) / 60.0f * pw; };
    const auto Y = [&](float db) { return y0 + ph - (juce::jlimit(-60.0f, 24.0f, db) + 60.0f) / 84.0f * ph; };

    // OUTPUT / INPUT axes.
    juce::Path axes;
    axes.startNewSubPath(x0 + 0.5f, y0 - 4.0f);
    axes.lineTo(x0 + 0.5f, y0 + ph + 0.5f);
    axes.lineTo(x0 + pw + 4.0f, y0 + ph + 0.5f);
    strokeCurve(g, axes, 1.2f, ink());
    text(g, "OUTPUT", x0, 6.0f, Align::left);

    // Unity line, then the threshold up to the curve, both dotted.
    g.setColour(inkDim());
    dashed(g, X(-60.0f), Y(-60.0f), X(0.0f), Y(0.0f));
    const auto tx = X(threshold);
    dashed(g, tx, y0 + ph, tx, Y(out(threshold)));

    juce::Path curve;
    for (auto i = 0; i <= 120; ++i)
    {
        const auto in = -60.0f + static_cast<float>(i) / 2.0f;
        addPoint(curve, i == 0, X(in), Y(out(in)));
    }
    g.saveState();
    g.reduceClipRegion(juce::Rectangle<float>{ 0.0f, 0.0f, x0 + pw + 4.0f, h }.getSmallestIntegerContainer());
    strokeCurve(g, curve, 1.6f, ink());
    g.restoreState();

    // INPUT under the end of its axis; THR follows the threshold but stops short of INPUT.
    const auto font = graphFont();
    const auto inputWidth = textWidth(font, "INPUT"), thrWidth = textWidth(font, "THR");
    text(g, "INPUT", x0 + pw + 4.0f, h - labelOffset, Align::right);
    text(g, "THR", juce::jlimit(x0 + 10.0f, x0 + pw + 4.0f - inputWidth - 5.0f - thrWidth / 2.0f, tx), h - labelOffset);

    // RAT list, the current ratio in full ink.
    const auto rx = w - 44.0f;
    const char* const ratios[] = { "1:2", "1:4", "1:8", "1:" };
    for (auto i = 0; i < 4; ++i)
    {
        const auto y = y0 + 4.0f + static_cast<float>(i) * 16.0f;
        const auto dim = i != ratio;
        if (i < 3)
        {
            text(g, ratios[i], rx, y, Align::centre, dim);
            continue;
        }
        const auto cw = textWidth(font, ratios[i]), total = cw + 9.5f;
        text(g, ratios[i], rx - total / 2.0f, y, Align::left, dim);
        infinity(g, rx - total / 2.0f + cw + 5.0f, y + 0.5f, dim);
    }
    text(g, "RAT", rx, h - labelOffset);

    // Rule before the GR meter and its scale.
    g.setColour(inkDim());
    segment(g, w - 25.5f, 2.0f, w - 25.5f, h - 4.0f, 1.0f);

    // GR meter: 8 amber LEDs, marked 24 / 12 / 3 dB.
    const auto slot = meterSlot();
    static constexpr std::array<LedColour, grLedCount> amber{ LedColour::amber, LedColour::amber, LedColour::amber,
                                                             LedColour::amber, LedColour::amber, LedColour::amber,
                                                             LedColour::amber, LedColour::amber };
    drawLedBar(g, slot, amber, litLeds);
    const juce::Font scaleFont{ labelFont(9.0f, Weight::semiBold) };
    for (const auto& [index, label] : { std::pair{ 0, "24" }, std::pair{ 4, "12" }, std::pair{ 7, "3" } })
        text(g, label, slot.getRight() - 14.0f, ledBounds(slot, grLedCount, index).getCentreY(), Align::right, false,
             scaleFont);
    text(g, "GR", w, h - labelOffset, Align::right);
}

// ---------------------------------------------------------------------------------------------------------------
// EQUALIZER

namespace
{
enum EqValue
{
    eqLow,
    eqMid,
    eqMidFreq,
    eqHigh
};
} // namespace

EqGraph::EqGraph(juce::AudioProcessorValueTreeState& state)
    : EffectGraph(state, { params::eqLow, params::eqMid, params::eqMidFreq, params::eqHigh })
{
}

void EqGraph::setSampleRate(double newSampleRate)
{
    if (newSampleRate > 0.0 && !juce::exactlyEqual(newSampleRate, sampleRate))
    {
        sampleRate = newSampleRate;
        repaint();
    }
}

void EqGraph::paint(juce::Graphics& g)
{
    const auto w = static_cast<float>(getWidth());
    const auto h = static_cast<float>(getHeight());
    const auto low = value(eqLow), mid = value(eqMid), midHz = value(eqMidFreq), high = value(eqHigh);

    const auto x0 = 4.0f, x1 = w - 4.0f;
    const auto fx = [&](double hz) {
        return x0 + static_cast<float>((std::log10(hz) - std::log10(20.0)) / 3.0) * (x1 - x0);
    };
    const auto top = 17.0f, bottom = h - baseOffset - 5.0f;
    const auto dy = [&](double db) { return (top + bottom) / 2.0f - static_cast<float>(db) / 15.0f * (bottom - top) / 2.0f; };
    const auto axisY = h - baseOffset - 0.5f, labelY = h - labelOffset;
    const auto mx = fx(midHz), a = fx(400.0), b = fx(6300.0);

    // Gain labels in fixed spots, a triangle showing each gain's sign (none when flat).
    const auto font = graphFont();
    const auto gainLabel = [&](const juce::String& label, float x, Align align, float gain) {
        const auto tw = textWidth(font, label);
        const auto left = align == Align::left ? x + 7.0f : align == Align::right ? x - tw : x - tw / 2.0f + 4.0f;
        text(g, label, left, 7.0f, Align::left);
        if (std::abs(gain) >= 0.05f)
            arrow(g, left - 6.0f, gain > 0.0f ? 3.5f : 10.5f, gain > 0.0f ? Direction::up : Direction::down, 2.6f);
    };
    gainLabel("LoG", x0, Align::left, low);
    gainLabel("MiG", w / 2.0f, Align::centre, mid);
    gainLabel("HiG", x1, Align::right, high);

    // 0 dB reference and the response.
    g.setColour(inkDim());
    dashed(g, x0, dy(0.0), x1, dy(0.0));
    juce::Path curve;
    for (auto i = 0; i <= 160; ++i)
    {
        const auto hz = 20.0 * std::pow(1000.0, i / 160.0);
        addPoint(curve, i == 0, fx(hz), dy(graph::eqResponseDb(hz, low, mid, midHz, high, sampleRate)));
    }
    strokeCurve(g, curve, 1.6f, ink());

    // Frequency axis: the MiF range bracketed, a marker under the current mid frequency.
    g.setColour(ink());
    segment(g, x0, axisY + 0.5f, x1, axisY + 0.5f, 1.0f);
    segment(g, a, axisY + 0.5f, b, axisY + 0.5f, 2.4f);
    segment(g, a + 0.5f, axisY - 3.0f, a + 0.5f, axisY + 3.0f, 1.0f);
    segment(g, b - 0.5f, axisY - 3.0f, b - 0.5f, axisY + 3.0f, 1.0f);
    arrow(g, mx, axisY + 3.0f, Direction::up, 2.6f);

    const auto w400 = textWidth(font, "400Hz"), w6k3 = textWidth(font, "6.3kHz"), wMiF = textWidth(font, "MiF");
    text(g, "400Hz", a, labelY);
    text(g, "6.3kHz", b, labelY);
    text(g, "MiF", juce::jlimit(a + w400 / 2.0f + wMiF / 2.0f + 5.0f, b - w6k3 / 2.0f - wMiF / 2.0f - 5.0f, mx), labelY);
}

// ---------------------------------------------------------------------------------------------------------------
// SYMPHONIC

namespace
{
enum SymValue
{
    symSpeed,
    symDepth,
    symMix,
    symOn
};
} // namespace

SymphonicGraph::SymphonicGraph(juce::AudioProcessorValueTreeState& state)
    : EffectGraph(state, { params::symSpeed, params::symDepth, params::symMix, params::symOn })
{
}

void SymphonicGraph::advance(double seconds)
{
    // A switched-off block shows its waves still (dimmed), so no repaint each frame.
    if (value(symOn) < 0.5f)
        return;

    phase = std::fmod(phase + seconds * graph::symphonicDisplayRateHz(value(symSpeed)), 3.0);
    repaint();
}

void SymphonicGraph::paint(juce::Graphics& g)
{
    const auto w = static_cast<float>(getWidth());
    const auto h = static_cast<float>(getHeight());
    const auto depth = value(symDepth) / 100.0f, mix = value(symMix) / 100.0f;

    const auto xr = w - 4.0f, cycle = (xr - 4.0f) / 2.0f; // two cycles across the graph
    const auto mid = (16.0f + h - baseOffset) / 2.0f, full = (h - baseOffset - 16.0f) / 2.0f;
    const auto amplitude = full * (0.12f + 0.88f * depth);

    text(g, juce::String::fromUTF8("LFO \xc3\x97 3"), 4.0f, 7.0f, Align::left);
    g.setColour(inkDim());
    dashed(g, 4.0f, mid, xr, mid);

    g.saveState();
    g.reduceClipRegion(juce::Rectangle<float>{ 4.0f, 0.0f, xr - 4.0f, h }.getSmallestIntegerContainer());
    const float strengths[] = { 1.0f, 0.6f, 0.35f };
    for (auto voice = 0; voice < 3; ++voice)
    {
        juce::Path wave;
        for (auto i = 0; 4.0f + 2.0f * static_cast<float>(i) <= xr; ++i)
        {
            const auto x = 4.0f + 2.0f * static_cast<float>(i);
            const auto turns = (x - 4.0f) / cycle - static_cast<float>(phase) + static_cast<float>(voice) / 3.0f;
            addPoint(wave, i == 0, x, mid - std::sin(2.0f * pi * turns) * amplitude);
        }
        strokeCurve(g, wave, 1.4f, ink().withMultipliedAlpha(strengths[voice] * (0.45f + 0.55f * mix)));
    }
    g.restoreState();
}

// ---------------------------------------------------------------------------------------------------------------
// REVERBERATION

namespace
{
enum RevValue
{
    revTime,
    revHf,
    revPreDelay,
    revMix
};
} // namespace

ReverbGraph::ReverbGraph(juce::AudioProcessorValueTreeState& state)
    : EffectGraph(state, { params::reverbTime, params::reverbHf, params::reverbPreDelay, params::reverbMix })
{
}

void ReverbGraph::paint(juce::Graphics& g)
{
    // Schematic, on fixed scales so the knobs visibly move things: pre-delay is linear (0-200 ms -> 0-30 px after
    // a 4 px gap), decay length logarithmic up to 10 s (the HF decay on the same scale). Longer times run into the
    // right edge, where a triangle shows the tail goes on.
    const auto w = static_cast<float>(getWidth());
    const auto h = static_cast<float>(getHeight());
    const auto time = value(revTime), preDelay = value(revPreDelay);
    const auto hfTime = static_cast<float>(graph::reverbHfDecaySeconds(time, value(revHf)));

    const auto base = h - baseOffset - 0.5f, top = 6.0f, x0 = 6.0f;
    const auto xs = x0 + 4.0f + preDelay / 200.0f * 30.0f, span = w - 6.0f - xs;
    constexpr auto maxTime = 10.0f;
    const auto L = [&](float t) {
        return xs + std::min(1.0f, std::log1p(t / 0.5f) / std::log1p(maxTime / 0.5f)) * span;
    };

    // MIX is a linear crossfade in FdnReverb: the direct line and the triangle's height follow it exactly. A dim
    // outline keeps TIME / PRE-DELAY readable at low mix.
    const auto wet = value(revMix) / 100.0f, dry = 1.0f - wet;
    const auto xe = L(time), xh = L(hfTime), full = (base - top) * 0.9f;
    const auto yTop = base - std::max(wet * full, 1.0f), H = base - yTop;

    g.setColour(ink());
    segment(g, 2.0f, base + 0.5f, w - 2.0f, base + 0.5f, 1.2f);
    if (dry > 0.005f)
        segment(g, x0, base, x0, base - dry * (base - top), 1.6f);

    if (wet < 0.25f)
    {
        g.setColour(inkDim());
        dashed(g, xs, base, xs, base - full);
        dashed(g, xs, base - full, xe, base);
    }
    juce::Path triangle;
    triangle.startNewSubPath(xs, base);
    triangle.lineTo(xs, yTop);
    triangle.lineTo(xe, base);
    strokeCurve(g, triangle, 1.6f, ink());
    if (hfTime < time * 0.97f)
    {
        g.setColour(inkDim());
        dashed(g, xs, yTop, xh, base);
    }

    // RV inside the triangle when it is wide enough, otherwise just right of its tail.
    const auto labelHeight = wet < 0.25f ? full : H;
    if (xe - xs > 44.0f)
        text(g, "RV", xs + (xe - xs) * 0.38f, base - labelHeight * 0.3f);
    else
        text(g, "RV", xe + 4.0f, base - labelHeight * 0.4f, Align::left);

    // HF by the foot of its dashed line, while it fits under the triangle's slope.
    const auto hx = xh + 3.0f;
    if (hfTime < time * 0.85f && xe - xs > 44.0f && H * (xe - hx - 14.0f) / (xe - xs) > 12.0f)
        text(g, "HF", hx, base - 6.0f, Align::left, true);

    const auto dlyEnd = dimensionLine(g, x0, xs, h - labelOffset, "DLY", w);
    dimensionLine(g, std::max(xs, dlyEnd), xe, h - labelOffset, "RVT", w, dlyEnd);
    if (time > maxTime)
        arrow(g, w - 1.0f, base - 5.0f, Direction::right, 3.0f);
}

// ---------------------------------------------------------------------------------------------------------------
// DELAY

namespace
{
enum DelayValue
{
    delayLeft,
    delayRight,
    delayFeedback,
    delayMix
};
} // namespace

DelayGraph::DelayGraph(juce::AudioProcessorValueTreeState& state)
    : EffectGraph(state, { params::delayLeft, params::delayRight, params::delayFeedback, params::delayMix })
{
}

void DelayGraph::paint(juce::Graphics& g)
{
    // A fixed square-root time axis over 3 x the 740 ms maximum: short delays spread apart, later echoes bunch up
    // like the cover's shrinking taps.
    const auto w = static_cast<float>(getWidth());
    const auto h = static_cast<float>(getHeight());
    const auto left = value(delayLeft), right = value(delayRight);
    const auto feedback = value(delayFeedback) / 100.0f, mix = value(delayMix) / 100.0f;

    constexpr auto span = 2220.0f;
    const auto X = [&](float ms) { return 6.0f + std::sqrt(ms / span) * (w - 12.0f); };
    const auto base = h - baseOffset - 0.5f, top = 6.0f;

    g.setColour(ink());
    segment(g, 2.0f, base + 0.5f, w - 2.0f, base + 0.5f, 1.2f);
    const auto dry = 1.0f - mix; // StereoDelay's mix is a linear crossfade too
    if (dry > 0.005f)
        segment(g, X(0.0f), base, X(0.0f), base - dry * (base - top), 1.6f);

    // Both channels' taps sit exactly at their times (equal delays overlap): R dim, L over it.
    const auto taps = [&](float time, float alpha) {
        g.setColour(ink().withMultipliedAlpha(alpha));
        for (auto k = 1; k < 40; ++k)
        {
            const auto t = time * static_cast<float>(k);
            const auto amplitude = mix * std::pow(feedback, static_cast<float>(k - 1));
            if (t > span || amplitude < 0.03f)
                break;
            segment(g, X(t), base, X(t), base - amplitude * (base - top), 1.4f);
        }
    };
    taps(right, 0.45f);
    taps(left, 1.0f);

    // FB: a bracket from the first left echo to the second, which feedback makes, over their tops.
    const auto font = graphFont();
    const auto x1 = X(left), x2 = X(left * 2.0f), second = mix * feedback;
    if (feedback > 0.0f && second >= 0.03f && left * 2.0f <= span)
    {
        const auto yb = std::max(top + 12.0f, base - mix * (base - top) - 6.0f);
        g.setColour(ink());
        segment(g, x1 + 0.5f, yb + 4.0f, x1 + 0.5f, yb, 1.0f);
        segment(g, x1, yb + 0.5f, x2 - 3.0f, yb + 0.5f, 1.0f);
        arrow(g, x2 + 0.5f, yb + 0.5f, Direction::right, 2.4f);
        if (x2 - x1 >= textWidth(font, "FB") + 6.0f)
            text(g, "FB", (x1 + x2) / 2.0f, yb - 6.0f);
        else
            text(g, "FB", x2 + 5.0f, yb, Align::left);
    }

    // Dimension from the input to the first tap. When it is too short for the label inside, the line still ends
    // on the tap and the label follows it, so equal delays draw identical dimensions.
    const auto dimension = [&](float xEnd, float y, const juce::String& label) {
        const auto xStart = X(0.0f);
        if (xEnd - xStart >= textWidth(font, label) + 22.0f)
        {
            dimensionLine(g, xStart, xEnd, y, label, w);
            return;
        }
        g.setColour(ink());
        segment(g, xStart, y, xEnd, y, 1.0f);
        segment(g, xStart + 0.5f, y - 3.0f, xStart + 0.5f, y + 3.0f, 1.0f);
        segment(g, xEnd - 0.5f, y - 3.0f, xEnd - 0.5f, y + 3.0f, 1.0f);
        text(g, label, xEnd + 5.0f, y + 0.5f, Align::left);
    };
    dimension(X(left), h - labelOffset - 6.0f, "L-DLY");
    dimension(X(right), h - labelOffset + 6.0f, "R-DLY");
}

// ---------------------------------------------------------------------------------------------------------------
// OUTPUT METER

namespace
{
constexpr int outputLedCount = 8;
constexpr float outputColumnWidth = 12.0f; // 8 px LEDs in a 2 px padded slot
constexpr float outputColumnGap = 3.0f;
constexpr float outputSlotTop = 2.0f;
constexpr float outputSlotHeight = 62.0f;
constexpr std::array<LedColour, outputLedCount> outputColours{ LedColour::red,   LedColour::amber, LedColour::amber,
                                                               LedColour::green, LedColour::green, LedColour::green,
                                                               LedColour::green, LedColour::green };
} // namespace

OutputMeter::OutputMeter()
{
    setInterceptsMouseClicks(true, false);
    setTooltip("Output level\nLeft and right, 6 dB per segment, red at 0 dBFS");
    setTitle("Output meter");
    setAccessible(false);
}

void OutputMeter::setLevels(float leftDb, float rightDb)
{
    const auto left = graph::outputMeterLitLeds(leftDb);
    const auto right = graph::outputMeterLitLeds(rightDb);
    if (left != litLeft || right != litRight)
    {
        litLeft = left;
        litRight = right;
        repaint();
    }
}

void OutputMeter::paint(juce::Graphics& g)
{
    const juce::Rectangle<float> leftSlot{ 0.0f, outputSlotTop, outputColumnWidth, outputSlotHeight };
    const auto rightSlot = leftSlot.translated(outputColumnWidth + outputColumnGap, 0.0f);
    drawLedBar(g, leftSlot, outputColours, litLeft);
    drawLedBar(g, rightSlot, outputColours, litRight);

    const juce::Font channelFont{ labelFont(9.5f, Weight::semiBold) };
    const auto channelY = leftSlot.getBottom() + 3.0f + 5.0f;
    text(g, "L", leftSlot.getCentreX(), channelY, Align::centre, false, channelFont);
    text(g, "R", rightSlot.getCentreX(), channelY, Align::centre, false, channelFont);
    const juce::Font outFont{ labelFont(10.5f, Weight::semiBold, 0.8f) };
    text(g, "OUT", static_cast<float>(width) / 2.0f + 0.4f, channelY + 5.0f + 3.0f + 5.25f, Align::centre, false,
         outFont);
}

} // namespace bokehwash::ui
