#include "ui/Fonts.h"

#include "BokehWashFonts.h"

namespace bokehwash::ui
{

namespace
{
juce::Typeface::Ptr load(const char* data, int size)
{
    auto typeface = juce::Typeface::createSystemTypefaceFor(data, static_cast<size_t>(size));
    jassert(typeface != nullptr);
    return typeface;
}

juce::FontOptions withSize(juce::Typeface::Ptr typeface, float sizePx, float letterSpacingPx)
{
    // CSS font-size is the em size, which JUCE calls the point height.
    const auto options = juce::FontOptions{ std::move(typeface) }.withPointHeight(sizePx);
    if (juce::exactlyEqual(letterSpacingPx, 0.0f))
        return options;

    // JUCE applies tracking as factor * font height (ascent + descent), not the em size.
    const auto height = juce::Font{ options }.getHeight();
    return options.withKerningFactor(height > 0.0f ? letterSpacingPx / height : 0.0f);
}
} // namespace

Typefaces::Typefaces()
    : medium(load(fonts::BarlowCondensedMedium_ttf, fonts::BarlowCondensedMedium_ttfSize)),
      semiBold(load(fonts::BarlowCondensedSemiBold_ttf, fonts::BarlowCondensedSemiBold_ttfSize)),
      bold(load(fonts::BarlowCondensedBold_ttf, fonts::BarlowCondensedBold_ttfSize)),
      extraBold(load(fonts::BarlowCondensedExtraBold_ttf, fonts::BarlowCondensedExtraBold_ttfSize)),
      orbitronBlack(load(fonts::OrbitronBlack_ttf, fonts::OrbitronBlack_ttfSize))
{
}

juce::Typeface::Ptr Typefaces::label(Weight weight) const
{
    switch (weight)
    {
        case Weight::medium: return medium;
        case Weight::semiBold: return semiBold;
        case Weight::bold: return bold;
        case Weight::extraBold: return extraBold;
    }
    return semiBold;
}

juce::FontOptions labelFont(float sizePx, Weight weight, float letterSpacingPx)
{
    const juce::SharedResourcePointer<Typefaces> typefaces;
    return withSize(typefaces->label(weight), sizePx, letterSpacingPx);
}

juce::FontOptions logoFont(float sizePx, float letterSpacingPx)
{
    const juce::SharedResourcePointer<Typefaces> typefaces;
    return withSize(typefaces->logo(), sizePx, letterSpacingPx);
}

} // namespace bokehwash::ui
