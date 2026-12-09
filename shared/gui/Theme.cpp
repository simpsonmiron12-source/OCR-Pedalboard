#include "Theme.h"
#include "OCRFXData.h"

namespace ocrui::theme
{
static const char* resource(const char* originalFileName, int& sizeOut)
{
    sizeOut = 0;
    for (int i = 0; i < OCRFXData::namedResourceListSize; ++i)
        if (juce::String(OCRFXData::getNamedResourceOriginalFilename(OCRFXData::namedResourceList[i])) == originalFileName)
            return OCRFXData::getNamedResource(OCRFXData::namedResourceList[i], sizeOut);
    return nullptr;
}

juce::Colour accentForCategory(const juce::String& cat)
{
    if (cat == "Dynamics")    return juce::Colour(0xffffa920);   // amber
    if (cat == "EQ")          return juce::Colour(0xff35d6ff);   // ice blue
    if (cat == "Filter")      return juce::Colour(0xff9dff3a);   // acid green
    if (cat == "Distortion")  return juce::Colour(0xffff5a2c);   // hot orange-red
    if (cat == "Reverb")      return juce::Colour(0xffb36bff);   // OCR purple
    if (cat == "Delay")       return juce::Colour(0xffe066ff);   // violet-magenta
    if (cat == "Modulation")  return juce::Colour(0xffff5aa8);   // pink
    if (cat == "Spatial")     return juce::Colour(0xff4dffc3);   // mint
    if (cat == "Pitch Shift") return juce::Colour(0xff3df2ff);   // aqua
    if (cat == "Mastering")   return juce::Colour(0xffffd75a);   // gold
    if (cat == "Saturation")  return juce::Colour(0xffff8a3d);   // warm orange
    if (cat == "Rhythm")      return juce::Colour(0xff5a8cff);   // electric blue
    if (cat == "Rack")        return juce::Colour(0xffc77dff);   // OCR lilac
    if (cat == "Guitar")      return juce::Colour(0xffb36bff);   // OCR purple
    return juce::Colour(0xffa960ff);
}

void setAccent(juce::Colour c)
{
    accent = c;
    accentHot = c.interpolatedWith(juce::Colours::white, 0.62f);
    // bloom: slightly deeper and more saturated, like real neon gas
    accentGlow = c.withMultipliedSaturation(1.15f).withMultipliedBrightness(0.92f).withRotatedHue(-0.015f);
    accentDim = c.withMultipliedBrightness(0.24f).withMultipliedSaturation(0.85f);
}

Fonts::Fonts()
{
    static const char* files[5] = { "BarlowSemiCondensed-Medium.ttf", "BarlowSemiCondensed-SemiBold.ttf",
                                    "BarlowSemiCondensed-Bold.ttf", "BarlowSemiCondensed-Black.ttf",
                                    "BarlowSemiCondensed-BlackItalic.ttf" };
    for (int i = 0; i < 5; ++i)
    {
        int size = 0;
        if (const auto* data = resource(files[i], size))
            faces[i] = juce::Typeface::createSystemTypefaceFor(data, (size_t) size);
    }
}

juce::Typeface::Ptr typeface(Weight w)
{
    juce::SharedResourcePointer<Fonts> fonts;
    return fonts->faces[(int) w];
}

juce::Font font(float height, Weight w)
{
    if (auto tf = typeface(w))
        return juce::Font(juce::FontOptions(tf).withHeight(height));
    return juce::Font(juce::FontOptions(height, w == Weight::Medium ? juce::Font::plain : juce::Font::bold));
}

juce::Image crown(juce::Colour tint)
{
    int size = 0;
    const auto* data = resource("ocr_crown_mask.png", size);
    if (data == nullptr) return {};
    const auto key = (juce::int64) 0x0c40000000ll + (juce::int64) tint.getARGB();
    auto cached = juce::ImageCache::getFromHashCode(key);
    if (cached.isValid()) return cached;
    auto mask = juce::ImageCache::getFromMemory(data, size);
    if (! mask.isValid()) return {};
    juce::Image out(juce::Image::ARGB, mask.getWidth(), mask.getHeight(), true);
    for (int y = 0; y < mask.getHeight(); ++y)
        for (int x = 0; x < mask.getWidth(); ++x)
        {
            const auto m = mask.getPixelAt(x, y);
            const float a = m.getFloatAlpha() * m.getBrightness();
            out.setPixelAt(x, y, tint.withAlpha(a));
        }
    juce::ImageCache::addImageToCache(out, key);
    return out;
}
}
