#include "ui/Surfaces.h"

#include <cmath>
#include <cstdint>
#include <list>
#include <unordered_map>

namespace bokehwash::ui::surfaces
{

namespace
{
/** 256 x 256 mid-grey noise with random alpha. */
juce::Image makeGrain()
{
    juce::Image image{ juce::Image::ARGB, 256, 256, true };
    juce::Random random{ 7 };
    const juce::Image::BitmapData pixels{ image, juce::Image::BitmapData::writeOnly };

    for (auto y = 0; y < image.getHeight(); ++y)
        for (auto x = 0; x < image.getWidth(); ++x)
            pixels.setPixelColour(x, y, juce::Colour::greyLevel(0.5f).withAlpha(random.nextFloat()));
    return image;
}

/** A shadow mask's identity: the path moved so its integer bounds start at the origin, plus the blur's radius
    and offset. The mask is rendered in the path's own (logical) pixels, as DropShadow does, so it doesn't depend
    on the editor's scale. */
struct ShadowKey
{
    juce::Path shape;
    int radius = 0;
    juce::Point<int> offset;

    bool operator==(const ShadowKey& other) const
    {
        return radius == other.radius && offset == other.offset && shape == other.shape;
    }
};

struct ShadowKeyHash
{
    std::size_t operator()(const ShadowKey& key) const
    {
        // FNV-1a over the blur settings and the path's elements.
        std::uint64_t h = 1469598103934665603ull;
        const auto mix = [&h](const void* data, std::size_t size)
        {
            for (auto* b = static_cast<const unsigned char*>(data); size-- > 0; ++b)
                h = (h ^ *b) * 1099511628211ull;
        };
        mix(&key.radius, sizeof key.radius);
        mix(&key.offset.x, sizeof key.offset.x);
        mix(&key.offset.y, sizeof key.offset.y);
        for (juce::Path::Iterator it{ key.shape }; it.next();)
        {
            const auto type = static_cast<int>(it.elementType);
            mix(&type, sizeof type);
            for (const auto* v : { &it.x1, &it.y1, &it.x2, &it.y2, &it.x3, &it.y3 })
                mix(v, sizeof *v);
        }
        return static_cast<std::size_t>(h);
    }
};

/** The blurred single-channel mask, and where its top-left goes relative to the path's integer origin. */
struct ShadowMask
{
    juce::Image image;
    juce::Point<int> position;
};
} // namespace

struct PaintCache::Impl
{
    /** Enough for every static shape of a couple of open editors; the turning INPUT LEVEL bar adds one per angle,
        and the least recently drawn masks make room. */
    static constexpr std::size_t maxShadows = 400;

    juce::Image grain = makeGrain();

    const ShadowMask& shadow(const juce::Path& path, juce::Point<int> origin, int radius, juce::Point<int> offset)
    {
        ShadowKey key{ path, radius, offset };
        key.shape.applyTransform(juce::AffineTransform::translation(-origin.toFloat()));

        if (const auto found = shadows.find(key); found != shadows.end())
        {
            recent.splice(recent.begin(), recent, found->second.second);
            return found->second.first;
        }

        if (shadows.size() >= maxShadows)
        {
            shadows.erase(recent.back());
            recent.pop_back();
        }

        auto mask = render(key);
        recent.push_front(key);
        return shadows.emplace(std::move(key), Entry{ std::move(mask), recent.begin() }).first->second.first;
    }

private:
    /** As DropShadow::drawForPath, but over the whole shape rather than only the part inside the clip, so the mask
        can be drawn again under any clip. */
    static ShadowMask render(const ShadowKey& key)
    {
        const auto area = (key.shape.getBounds().getSmallestIntegerContainer() + key.offset).expanded(key.radius + 1);
        if (area.getWidth() <= 2 || area.getHeight() <= 2)
            return {};

        juce::Image image{ juce::Image::SingleChannel, area.getWidth(), area.getHeight(), true };
        image.setBackupEnabled(false);
        {
            juce::Graphics g{ image };
            g.setColour(juce::Colours::white);
            g.fillPath(key.shape, juce::AffineTransform::translation(static_cast<float>(key.offset.x - area.getX()),
                                                                     static_cast<float>(key.offset.y - area.getY())));
        }
        if (key.radius > 0)
            image.getPixelData()->applySingleChannelBoxBlurEffect(key.radius);
        return { image, area.getPosition() };
    }

    using Recent = std::list<ShadowKey>;
    using Entry = std::pair<ShadowMask, Recent::iterator>;
    Recent recent; ///< most recently drawn first
    std::unordered_map<ShadowKey, Entry, ShadowKeyHash> shadows;
};

PaintCache::PaintCache() : impl(std::make_unique<Impl>()) {}
PaintCache::~PaintCache() = default;

namespace
{
void drawShadow(juce::Graphics& g, const juce::Path& path, juce::Colour colour, int radius, juce::Point<int> offset)
{
    const juce::SharedResourcePointer<PaintCache> cache;
    const auto origin = path.getBounds().getSmallestIntegerContainer().getPosition();
    const auto& mask = cache->impl->shadow(path, origin, radius, offset);
    if (!mask.image.isValid())
        return;

    g.setColour(colour);
    g.drawImageAt(mask.image, origin.x + mask.position.x, origin.y + mask.position.y, true);
}

juce::ColourGradient withStops(juce::ColourGradient gradient, Stops stops)
{
    gradient.clearColours();
    for (const auto& [proportion, colour] : stops)
        gradient.addColour(proportion, colour);
    return gradient;
}

juce::Path invertedWithin(const juce::Path& shape, float margin)
{
    juce::Path inverse;
    inverse.addRectangle(shape.getBounds().expanded(margin));
    inverse.addPath(shape);
    inverse.setUsingNonZeroWinding(false);
    return inverse;
}
} // namespace

juce::ColourGradient vertical(juce::Rectangle<float> area, Stops stops)
{
    const auto first = stops.begin()->second;
    return withStops({ first, area.getX(), area.getY(), first, area.getX(), area.getBottom(), false }, stops);
}

juce::ColourGradient horizontal(juce::Rectangle<float> area, Stops stops)
{
    const auto first = stops.begin()->second;
    return withStops({ first, area.getX(), area.getY(), first, area.getRight(), area.getY(), false }, stops);
}

void fillGrain(juce::Graphics& g, const juce::Path& area, float opacity)
{
    const juce::SharedResourcePointer<PaintCache> cache;
    juce::Graphics::ScopedSaveState state{ g };
    g.setTiledImageFill(cache->impl->grain, 0, 0, opacity);
    g.fillPath(area);
}

void drawInnerShadow(juce::Graphics& g, const juce::Path& shape, juce::Colour colour, int blurRadius,
                     juce::Point<int> offset)
{
    juce::Graphics::ScopedSaveState state{ g };
    g.reduceClipRegion(shape);
    const auto margin = static_cast<float>(blurRadius * 2 + std::abs(offset.x) + std::abs(offset.y));
    drawShadow(g, invertedWithin(shape, margin), colour, blurRadius, offset);
}

void drawOuterShadow(juce::Graphics& g, const juce::Path& shape, juce::Colour colour, int blurRadius,
                     juce::Point<int> offset)
{
    drawShadow(g, shape, colour, blurRadius, offset);
}

void drawGrille(juce::Graphics& g, juce::Rectangle<float> area, bool litFromBelow)
{
    juce::Graphics::ScopedSaveState state{ g };
    g.reduceClipRegion(area.toNearestIntEdges());

    g.setColour(juce::Colour{ 0xff0f1011 });
    g.fillRoundedRectangle(area, 1.5f);

    // Each rib is a small cylinder: dark edges, a highlight just left of centre.
    constexpr auto pitch = 4.0f;
    for (auto x = area.getX(); x < area.getRight(); x += pitch)
    {
        const juce::Rectangle<float> rib{ x, area.getY(), pitch, area.getHeight() };
        g.setGradientFill(horizontal(rib, { { 0.0, juce::Colour{ 0xff0f1011 } },
                                            { 0.22, juce::Colour{ 0xff3b3e42 } },
                                            { 0.42, juce::Colour{ 0xff8d9197 } },
                                            { 0.6, juce::Colour{ 0xff6a6e73 } },
                                            { 0.8, juce::Colour{ 0xff3a3d41 } },
                                            { 1.0, juce::Colour{ 0xff17181a } } }));
        g.fillRect(rib);
    }

    // The ribs catch light towards the glass and fall into shadow away from it.
    const auto deep = juce::Colours::black.withAlpha(0.62f);
    const auto soft = juce::Colours::black.withAlpha(0.18f);
    const auto lit = juce::Colours::white.withAlpha(0.07f);
    const auto rim = juce::Colours::black.withAlpha(0.28f);
    g.setGradientFill(litFromBelow
                          ? vertical(area, { { 0.0, deep }, { 0.35, soft }, { 0.78, lit }, { 1.0, rim } })
                          : vertical(area, { { 0.0, rim }, { 0.22, lit }, { 0.65, soft }, { 1.0, deep } }));
    g.fillRect(area);

    g.setColour(juce::Colours::black.withAlpha(0.55f));
    g.drawRoundedRectangle(area.reduced(0.5f), 1.5f, 1.0f);
}

} // namespace bokehwash::ui::surfaces
