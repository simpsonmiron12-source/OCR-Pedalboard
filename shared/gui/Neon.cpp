#include "Neon.h"
#include "Theme.h"

namespace ocrui::neon
{
using namespace juce;

static float physicalScale (Graphics& g)
{
    return jlimit (0.25f, 8.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
}

void blurred (Graphics& g, Rectangle<float> area, float radius, float opacity, const Painter& painter)
{
    if (area.isEmpty() || opacity <= 0.0f) return;
    area = area.expanded (radius * 1.5f);
    if (! g.clipRegionIntersects (area.getSmallestIntegerContainer()))
        return;   // nothing of it is being redrawn (e.g. the 30 Hz meters repainting the rack behind them)
    // Glows are soft, so they never need full resolution: render small enough that the blur radius is
    // ~2.5 px, blur, then let the smooth upscale do the rest. Far cheaper than a big-radius full-res blur.
    const float s = jmin (physicalScale (g), jmax (0.08f, 2.5f / jmax (0.1f, radius)));
    const int w = jmax (1, roundToInt (area.getWidth() * s)), h = jmax (1, roundToInt (area.getHeight() * s));
    if (w * h > 4096 * 4096) return;

    Image layer (Image::ARGB, w, h, true, SoftwareImageType());
    {
        Graphics lg (layer);
        lg.addTransform (AffineTransform::translation (-area.getX(), -area.getY()).scaled (s));
        painter (lg);
    }
    if (auto* pd = layer.getPixelData().get())
        pd->applyGaussianBlurEffect (jmax (0.5f, radius * s));

    Graphics::ScopedSaveState ss (g);
    g.setImageResamplingQuality (Graphics::highResamplingQuality);
    g.setOpacity (jmin (1.0f, opacity));
    g.drawImage (layer, area, RectanglePlacement::stretchToFit);
    if (opacity > 1.0f)   // stack for extra-strong bloom
    {
        g.setOpacity (jmin (1.0f, opacity - 1.0f));
        g.drawImage (layer, area, RectanglePlacement::stretchToFit);
    }
    g.setOpacity (1.0f);   // opacity isn't part of the saved state - never leak it to what's drawn next
}

void dropShadow (Graphics& g, Rectangle<float> r, float corner, float radius, Point<float> offset, float opacity)
{
    blurred (g, r.translated (offset.x, offset.y), radius, opacity, [=] (Graphics& lg)
    {
        lg.setColour (Colours::black);
        lg.fillRoundedRectangle (r.translated (offset.x, offset.y), corner);
    });
}

void innerShadow (Graphics& g, Rectangle<float> r, float corner, float depth)
{
    Graphics::ScopedSaveState ss (g);
    Path clip;
    clip.addRoundedRectangle (r, corner);
    g.reduceClipRegion (clip);
    blurred (g, r, depth, 0.95f, [=] (Graphics& lg)
    {
        Path ring;
        ring.addRectangle (r.expanded (depth * 4.0f));
        ring.addRoundedRectangle (r.translated (depth * 0.25f, depth * 0.55f), corner);
        ring.setUsingNonZeroWinding (false);
        lg.setColour (Colours::black);
        lg.fillPath (ring);
    });
}

void glowText (Graphics& g, const String& text, Rectangle<float> r, const Font& font, Colour colour,
               Justification just, float glow, float strength)
{
    if (text.isEmpty() || ! g.clipRegionIntersects (r.expanded (glow * 2.0f).getSmallestIntegerContainer())) return;
    strength *= theme::glow;
    if (strength > 0.001f)
    blurred (g, r, glow, strength, [&] (Graphics& lg)
    {
        lg.setFont (font);
        lg.setColour (colour.interpolatedWith (theme::accentGlow, 0.2f));
        lg.drawText (text, r, just, false);
    });
    g.setFont (font);
    g.setColour (colour.interpolatedWith (Colours::white, 0.06f));   // hot neon core
    g.drawText (text, r, just, false);
}

void glowStroke (Graphics& g, const Path& p, Colour colour, float width, float intensity)
{
    const auto bloom = colour.interpolatedWith (theme::accentGlow, 0.4f);
    const float core = intensity;
    intensity *= theme::glow;
    g.setColour (bloom.withAlpha (jmin (1.0f, 0.06f * intensity)));
    g.strokePath (p, PathStrokeType (width * 5.5f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour (bloom.withAlpha (jmin (1.0f, 0.12f * intensity)));
    g.strokePath (p, PathStrokeType (width * 3.2f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour (bloom.withAlpha (jmin (1.0f, 0.28f * intensity)));
    g.strokePath (p, PathStrokeType (width * 1.8f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour (colour);
    g.strokePath (p, PathStrokeType (width, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour (colour.interpolatedWith (Colours::white, 0.55f).withAlpha (0.9f * jmin (1.0f, core)));
    g.strokePath (p, PathStrokeType (jmax (0.6f, width * 0.35f), PathStrokeType::curved, PathStrokeType::rounded));
}

Rectangle<float> screenBezel (Graphics& g, Rectangle<float> r, float corner)
{
    // Outer machined lip: light on the bottom edge (it faces up toward the viewer), dark on top
    g.setGradientFill (ColourGradient (theme::bezelDark, r.getX(), r.getY(), theme::bezelLight, r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle (r, corner);
    auto inner = r.reduced (1.5f);
    g.setGradientFill (ColourGradient (Colour (0xff0c0b0a), inner.getX(), inner.getY(), Colour (0xff1b1916), inner.getX(), inner.getBottom(), false));
    g.fillRoundedRectangle (inner, corner - 1.0f);

    // Glass
    auto glass = r.reduced (4.0f);
    g.setGradientFill (ColourGradient (theme::screenTop, glass.getX(), glass.getY(), theme::screen, glass.getX(), glass.getBottom(), false));
    g.fillRoundedRectangle (glass, corner - 2.0f);
    // Faint amber backlight pooled in the middle of the tube
    g.setGradientFill (ColourGradient (theme::accentGlow.withAlpha (0.07f), glass.getCentre(), theme::accentGlow.withAlpha (0.0f),
                                       glass.getCentre().translated (glass.getWidth() * 0.6f, 0), true));
    g.fillRoundedRectangle (glass, corner - 2.0f);
    return glass;
}

void glassOverlay (Graphics& g, Rectangle<float> glass, float corner, bool scanlines)
{
    Graphics::ScopedSaveState ss (g);
    Path clip;
    clip.addRoundedRectangle (glass, corner);
    g.reduceClipRegion (clip);

    if (scanlines)
    {
        g.setColour (Colours::black.withAlpha (jlimit (0.0f, 1.0f, 0.07f * theme::scanlines)));
        for (float y = glass.getY() + 1.0f; y < glass.getBottom() && theme::scanlines > 0.0f; y += 3.0f)
            g.fillRect (glass.getX(), y, glass.getWidth(), 1.0f);
    }

    // Vignette: corners of the tube fall off
    g.setGradientFill (ColourGradient (Colours::transparentBlack, glass.getCentre(), Colours::black.withAlpha (0.12f),
                                       glass.getTopLeft(), true));
    g.fillRect (glass);

    // Curved glass reflection: a soft diagonal sheen across the top
    Path sheen;
    sheen.startNewSubPath (glass.getX(), glass.getY());
    sheen.lineTo (glass.getRight(), glass.getY());
    sheen.lineTo (glass.getRight(), glass.getY() + glass.getHeight() * 0.18f);
    sheen.quadraticTo (glass.getCentreX(), glass.getY() + glass.getHeight() * 0.42f, glass.getX(), glass.getY() + glass.getHeight() * 0.36f);
    sheen.closeSubPath();
    g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.045f), glass.getX(), glass.getY(),
                                       Colours::white.withAlpha (0.0f), glass.getX(), glass.getY() + glass.getHeight() * 0.42f, false));
    g.fillPath (sheen);

    // Recess shadow from the bezel
    g.setGradientFill (ColourGradient (Colours::black.withAlpha (0.5f), glass.getX(), glass.getY(),
                                       Colours::transparentBlack, glass.getX(), glass.getY() + 5.0f, false));
    g.fillRect (glass.withHeight (5.0f));
    g.setColour (Colours::white.withAlpha (0.05f));
    g.drawRoundedRectangle (glass.reduced (0.5f), corner, 1.0f);
}

void neonTube (Graphics& g, Point<float> a, Point<float> b, Colour colour, float thickness, float bloom)
{
    const Line<float> line (a, b);
    blurred (g, Rectangle<float> (a, b).expanded (thickness), bloom, 1.4f, [=] (Graphics& lg)
    {
        lg.setColour (colour.interpolatedWith (theme::accentGlow, 0.5f));
        lg.drawLine (line, thickness * 2.2f);
    });
    g.setColour (colour);
    g.drawLine (line, thickness);
    g.setColour (colour.interpolatedWith (Colours::white, 0.6f));
    g.drawLine (line, jmax (0.6f, thickness * 0.4f));
}

void nameplate (Graphics& g, Rectangle<float> panel, const String& title)
{
    if (title.isEmpty()) return;
    const auto font = theme::font (13.0f, theme::Weight::Black);
    const auto t = title.toUpperCase();
    const float tw = (float) GlyphArrangement::getStringWidthInt (font, t) + 22.0f;
    auto plate = Rectangle<float> (panel.getX() + 12.0f, panel.getY() + 7.0f, tw, 19.0f);

    // Recessed black plate
    g.setColour (Colours::white.withAlpha (0.07f));
    g.fillRoundedRectangle (plate.translated (0, 1.0f), 3.0f);
    g.setColour (Colour (0xff070606));
    g.fillRoundedRectangle (plate, 3.0f);
    g.setGradientFill (ColourGradient (Colours::black, plate.getX(), plate.getY(), Colour (0xff141210), plate.getX(), plate.getBottom(), false));
    g.fillRoundedRectangle (plate.reduced (1.0f), 2.5f);

    glowText (g, t, plate.translated (0, 0.5f), font, theme::accent, Justification::centred, 3.5f, 0.55f);

    // Neon rule running to the right edge of the panel
    const float y = plate.getCentreY();
    const float x0 = plate.getRight() + 10.0f, x1 = panel.getRight() - 14.0f;
    if (x1 > x0 + 10.0f)
    {
        g.setGradientFill (ColourGradient (theme::accent.withAlpha (0.55f), x0, y, theme::accent.withAlpha (0.0f), x1, y, false));
        g.fillRect (x0, y - 0.5f, x1 - x0, 1.2f);
    }
}
}
