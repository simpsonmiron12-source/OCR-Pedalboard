#include "HardwareLookAndFeel.h"
#include "Theme.h"
#include "Neon.h"

namespace ocrui
{
using namespace juce;

HardwareLookAndFeel::HardwareLookAndFeel()
{
    refreshColours();
}

void HardwareLookAndFeel::refreshColours()
{
    setColour (ComboBox::textColourId, theme::accent);
    setColour (ComboBox::backgroundColourId, theme::screen);
    setColour (ComboBox::outlineColourId, theme::edgeDark);
    setColour (ComboBox::arrowColourId, theme::accent);
    setColour (PopupMenu::backgroundColourId, theme::faceDark);
    setColour (PopupMenu::textColourId, theme::keyText);
    setColour (PopupMenu::highlightedBackgroundColourId, theme::accent);
    setColour (PopupMenu::highlightedTextColourId, Colours::black);
    setColour (PopupMenu::headerTextColourId, theme::accent);
    setColour (TextButton::textColourOffId, theme::keyText);
    setColour (TextButton::textColourOnId, theme::accent);
    setColour (ToggleButton::textColourId, theme::silk);
    setColour (TooltipWindow::backgroundColourId, theme::screen);
    setColour (TooltipWindow::textColourId, theme::accent);
    setColour (TooltipWindow::outlineColourId, theme::accentDim);
    setColour (BubbleComponent::backgroundColourId, theme::screen);
    setColour (BubbleComponent::outlineColourId, theme::accentDim);
    setColour (AlertWindow::backgroundColourId, theme::face);
    setColour (AlertWindow::textColourId, theme::keyText);
    setColour (AlertWindow::outlineColourId, theme::accent);
    setColour (TextEditor::backgroundColourId, theme::screen);
    setColour (TextEditor::textColourId, theme::accentHot);
    setColour (TextEditor::outlineColourId, theme::edgeLight);
    setColour (TextEditor::focusedOutlineColourId, theme::accent);
    setColour (TextEditor::highlightColourId, theme::accentDim);
    setColour (CaretComponent::caretColourId, theme::accent);
    setColour (Label::textColourId, theme::accent);
    setColour (ScrollBar::thumbColourId, theme::edgeLight);
}

Typeface::Ptr HardwareLookAndFeel::getTypefaceForFont (const Font& f)
{
    if (f.getTypefaceName() == Font::getDefaultSansSerifFontName())
        if (auto tf = theme::typeface (f.isBold() ? theme::Weight::Bold : theme::Weight::SemiBold))
            return tf;
    return LookAndFeel_V4::getTypefaceForFont (f);
}

// --------------------------------------------------------------------------------------------- helpers
void HardwareLookAndFeel::drawLED (Graphics& g, Point<float> c, float r, bool on, Colour colour)
{
    const auto lit = colour.isTransparent() ? theme::ledRed : colour;
    // Bezel ring
    g.setGradientFill (ColourGradient (Colours::black, c.x, c.y - r * 1.4f, Colour (0xff4a453f), c.x, c.y + r * 1.4f, false));
    g.fillEllipse (Rectangle<float> (r * 2.8f, r * 2.8f).withCentre (c));
    if (on)
    {
        g.setGradientFill (ColourGradient (lit.withAlpha (0.55f), c, lit.withAlpha (0.0f), c.translated (r * 4.0f, 0), true));
        g.fillEllipse (Rectangle<float> (r * 8.0f, r * 8.0f).withCentre (c));
    }
    const auto body = Rectangle<float> (r * 2, r * 2).withCentre (c);
    if (on)
    {
        g.setGradientFill (ColourGradient (lit.interpolatedWith (Colours::white, 0.75f), c.x, c.y,
                                           lit, c.x + r, c.y + r, true));
    }
    else
    {
        g.setGradientFill (ColourGradient (lit.darker (1.6f), body.getX(), body.getY(), lit.darker (3.5f), body.getRight(), body.getBottom(), false));
    }
    g.fillEllipse (body);
    g.setColour (Colours::white.withAlpha (on ? 0.75f : 0.18f));
    g.fillEllipse (Rectangle<float> (r * 0.75f, r * 0.5f).withCentre (c.translated (-r * 0.3f, -r * 0.45f)));
}

void HardwareLookAndFeel::drawScrew (Graphics& g, Point<float> c, float r, float angle)
{
    auto b = Rectangle<float> (r * 2, r * 2).withCentre (c);
    g.setColour (Colours::black.withAlpha (0.8f));
    g.fillEllipse (b.expanded (1.2f).translated (0.3f, 0.8f));
    g.setGradientFill (ColourGradient (Colour (0xffe2e0dc), b.getX(), b.getY(), Colour (0xff3c3b39), b.getRight(), b.getBottom(), false));
    g.fillEllipse (b);
    g.setGradientFill (ColourGradient (Colour (0xff8e8c88), c.x, c.y - r, Colour (0xff5a5956), c.x, c.y + r, false));
    g.fillEllipse (b.reduced (r * 0.18f));
    Path slot;
    slot.addRoundedRectangle (-r * 0.62f, -r * 0.13f, r * 1.24f, r * 0.26f, r * 0.1f);
    slot.addRoundedRectangle (-r * 0.13f, -r * 0.62f, r * 0.26f, r * 1.24f, r * 0.1f);
    g.setColour (Colour (0xff1a1a19));
    g.fillPath (slot, AffineTransform::rotation (angle).translated (c));
    g.setColour (Colours::white.withAlpha (0.35f));
    g.fillPath (slot, AffineTransform::rotation (angle).translated (c.translated (0.4f, 0.5f)));
    g.setColour (Colour (0xff1a1a19));
    g.fillPath (slot, AffineTransform::rotation (angle).translated (c));
}

// Panels are expensive (brushing, hammertone, carbon weave, blurred shadows) and repaint whenever a meter or
// knob inside them changes, so each one is rendered once per size / skin / display scale and cached.
void HardwareLookAndFeel::drawPanel (Graphics& g, Rectangle<float> r, const String& title)
{
    static std::map<String, Image> cache;
    const float scale = jlimit (0.5f, 4.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    const float pad = 18.0f;
    const String key = String (r.getWidth()) + "x" + String (r.getHeight()) + "@" + String (scale, 2) + "|" + title + "|"
                     + theme::face.toString() + String ((int) theme::skin.texture) + theme::accent.toString()
                     + String ((int) (r.getX() * 31 + r.getY()));
    auto it = cache.find (key);
    if (it == cache.end())
    {
        Image img (Image::ARGB, roundToInt ((r.getWidth() + 2 * pad) * scale), roundToInt ((r.getHeight() + 2 * pad) * scale), true, SoftwareImageType());
        {
            Graphics ig (img);
            ig.addTransform (AffineTransform::scale (scale));
            drawPanelUncached (ig, Rectangle<float> (pad, pad, r.getWidth(), r.getHeight()), title, r.getX() * 31 + r.getY());
        }
        if (cache.size() > 96) cache.clear();
        it = cache.emplace (key, img).first;
    }
    g.setOpacity (1.0f);    // drawImage uses the current fill's opacity
    g.drawImage (it->second, Rectangle<float> (r.getX() - pad, r.getY() - pad, r.getWidth() + 2 * pad, r.getHeight() + 2 * pad));
}

void HardwareLookAndFeel::drawPanelUncached (Graphics& g, Rectangle<float> r, const String& title, float seed)
{
    // The module sits proud of the chassis
    neon::dropShadow (g, r, 7.0f, 10.0f, { 0.0f, 6.0f }, 1.0f);
    neon::dropShadow (g, r, 7.0f, 2.5f, { 0.0f, 2.0f }, 0.9f);

    // Machined metal rim: bright top-left, dark bottom-right
    g.setGradientFill (ColourGradient (theme::rimLight, r.getX(), r.getY(), theme::rimDark, r.getRight(), r.getBottom(), false));
    g.fillRoundedRectangle (r, 7.0f);
    auto rim = r.reduced (1.0f);
    g.setGradientFill (ColourGradient (theme::rimLight.darker (0.5f), rim.getX(), rim.getY(), theme::rimDark.brighter (0.2f), rim.getX(), rim.getBottom(), false));
    g.fillRoundedRectangle (rim, 6.5f);

    // Inner step down to the face
    auto face = r.reduced (4.0f);
    g.setColour (Colours::black.withAlpha (0.85f));
    g.fillRoundedRectangle (face.expanded (0.8f), 5.0f);

    // Brushed face
    g.setGradientFill (ColourGradient (theme::face, face.getX(), face.getY(), theme::faceDark, face.getX(), face.getBottom(), false));
    g.fillRoundedRectangle (face, 4.5f);
    {
        Graphics::ScopedSaveState ss (g);
        Path clip;
        clip.addRoundedRectangle (face, 4.5f);
        g.reduceClipRegion (clip);
        Random rnd ((int64) seed);
        for (float y = face.getY(); y < face.getBottom(); y += 1.0f)
        {
            const float x0 = face.getX() + rnd.nextFloat() * face.getWidth() * 0.5f;
            g.setColour ((rnd.nextBool() ? Colours::white : Colours::black).withAlpha ((0.015f + rnd.nextFloat() * 0.045f) * theme::grain));
            g.fillRect (x0 - face.getWidth() * 0.5f, y, face.getWidth() * (0.6f + rnd.nextFloat()), 1.0f);
        }
        if (theme::skin.texture == theme::Texture::Hammertone)
        {
            // hammered paint: soft overlapping dimples
            Random hr ((int64) (r.getWidth() * 13 + seed));
            const int n = (int) (face.getWidth() * face.getHeight() / 70.0f);
            for (int k = 0; k < n; ++k)
            {
                const float d = 3.0f + hr.nextFloat() * 7.0f;
                const auto pt = Point<float> (face.getX() + hr.nextFloat() * face.getWidth(), face.getY() + hr.nextFloat() * face.getHeight());
                g.setColour ((hr.nextBool() ? Colours::white : Colours::black).withAlpha (0.035f + 0.04f * hr.nextFloat()));
                g.fillEllipse (Rectangle<float> (d, d).withCentre (pt));
            }
        }
        else if (theme::skin.texture == theme::Texture::Carbon)
        {
            // carbon-fibre twill
            const float cell = 6.0f;
            for (float y = face.getY(); y < face.getBottom(); y += cell)
                for (float x = face.getX(); x < face.getRight(); x += cell)
                {
                    const bool odd = ((int) ((x - face.getX()) / cell) + (int) ((y - face.getY()) / cell)) % 2 == 0;
                    g.setGradientFill (ColourGradient (Colours::white.withAlpha (odd ? 0.07f : 0.02f), x, y,
                                                       Colours::black.withAlpha (odd ? 0.10f : 0.18f), odd ? x + cell : x, odd ? y : y + cell, false));
                    g.fillRect (x, y, cell - 0.6f, cell - 0.6f);
                }
        }
        // light falling from the top-left
        g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.06f), face.getX(), face.getY(),
                                           Colours::transparentWhite, face.getX() + face.getWidth() * 0.5f, face.getBottom(), false));
        g.fillRect (face);
        // inner shadow under the rim
        g.setGradientFill (ColourGradient (Colours::black.withAlpha (0.5f), 0, face.getY(), Colours::transparentBlack, 0, face.getY() + 6.0f, false));
        g.fillRect (face.withHeight (6.0f));
    }
    g.setColour (Colours::white.withAlpha (0.06f));
    g.drawLine (face.getX() + 5, face.getBottom() + 0.5f, face.getRight() - 5, face.getBottom() + 0.5f, 1.0f);

    // Corner screws on the rim
    const float i = 6.5f;
    for (auto pt : { r.getTopLeft().translated (i, i), r.getTopRight().translated (-i, i),
                     r.getBottomLeft().translated (i, -i), r.getBottomRight().translated (-i, -i) })
        drawScrew (g, pt, 3.6f, pt.x * 0.037f + pt.y * 0.011f + seed * 0.001f);

    neon::nameplate (g, face.withTrimmedLeft (8.0f), title);
}

// --------------------------------------------------------------------------------------------- knobs
// The static part of a knob - everything the light doesn't change when it turns: contact shadow, scale ticks,
// the groove the neon runs in, the cylinder wall, the knurled grip ring and the brushed aluminium cap with its
// fixed reflections. Rendered once per size and display scale, then reused.
Image HardwareLookAndFeel::knobBody (float arcR, float knobR, float arcW, bool big, float startAngle, float endAngle, float scale)
{
    const int style = (int) theme::skin.knob;
    const int key = style * 100000000 + (int) (theme::accent.getHue() * 90.0f) * 1000000
                  + roundToInt (knobR * scale * 4.0f) * 1000 + roundToInt (arcR * scale) * 2 + (big ? 1 : 0);
    if (auto it = knobCache.find (key); it != knobCache.end())
        return it->second;

    const float half = arcR + arcW + 7.0f;
    const int px = jmax (8, roundToInt (half * 2.0f * scale));
    Image img (Image::ARGB, px, px, true, SoftwareImageType());
    Graphics g (img);
    g.addTransform (AffineTransform::scale (scale));
    const Point<float> c (half, half);
    const float wall = jmax (2.0f, knobR * 0.17f);          // visible height of the knob's side
    const float pi2 = MathConstants<float>::twoPi;

    // ---- printed scale: tick marks outside the neon groove
    {
        const int ticks = big ? 21 : 11;
        for (int i = 0; i < ticks; ++i)
        {
            const float a = startAngle + (endAngle - startAngle) * (float) i / (float) (ticks - 1);
            const bool major = i == 0 || i == ticks - 1 || i == ticks / 2;
            const float r0 = arcR + arcW * 0.5f + 2.6f, r1 = r0 + (major ? 3.6f : 2.2f);
            g.setColour (Colours::black.withAlpha (0.7f));
            g.drawLine (Line<float> (c.getPointOnCircumference (r0, a), c.getPointOnCircumference (r1, a)).withShortenedStart (0).toFloat(), 1.6f);
            g.setColour (theme::silk.withAlpha (major ? 0.55f : 0.28f));
            g.drawLine (Line<float> (c.getPointOnCircumference (r0, a), c.getPointOnCircumference (r1, a)), 1.0f);
        }
    }

    // ---- groove for the neon: a recessed channel, dark at the top lip, lit at the bottom lip
    {
        Path track;
        track.addCentredArc (c.x, c.y, arcR, arcR, 0, startAngle, endAngle, true);
        g.setColour (Colours::black);
        g.strokePath (track, PathStrokeType (arcW + 3.4f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour (theme::knobGroove);
        g.strokePath (track, PathStrokeType (arcW, PathStrokeType::curved, PathStrokeType::rounded));
        Path lip;
        lip.addCentredArc (c.x, c.y + 0.8f, arcR + arcW * 0.5f + 1.2f, arcR + arcW * 0.5f + 1.2f, 0, startAngle, endAngle, true);
        g.setColour (Colours::white.withAlpha (0.07f));
        g.strokePath (lip, PathStrokeType (0.9f));
    }

    // ---- contact shadow + ambient occlusion (real blur)
    neon::blurred (g, Rectangle<float> (knobR * 2.6f, knobR * 2.6f).withCentre (c), knobR * 0.28f, 1.0f, [&] (Graphics& lg)
    {
        lg.setColour (Colours::black.withAlpha (0.95f));
        lg.fillEllipse (Rectangle<float> (knobR * 2.15f, knobR * 2.05f).withCentre (c.translated (knobR * 0.08f, wall + knobR * 0.18f)));
    });
    g.setColour (Colours::black.withAlpha (0.9f));
    g.fillEllipse (Rectangle<float> (knobR * 2.0f + 2.0f, knobR * 2.0f + 2.0f).withCentre (c.translated (0, wall * 0.5f + 0.5f)));

    // ---- cylinder wall: the side of the knob, seen because we look slightly from above
    {
        const auto top = Rectangle<float> (knobR * 2, knobR * 2).withCentre (c);
        const auto bottom = top.translated (0, wall);
        Path side;
        side.addEllipse (bottom);
        side.addRectangle (top.getX(), c.y, top.getWidth(), wall);
        ColourGradient sideGrad (Colour (0xff3a3632), top.getX(), 0, Colour (0xff0a0908), top.getRight(), 0, false);
        sideGrad.addColour (0.18, Colour (0xff55504a));
        sideGrad.addColour (0.55, Colour (0xff1b1917));
        g.setGradientFill (sideGrad);
        g.fillPath (side);
        // vertical knurls on the wall
        const int ridges = big ? 64 : 44;
        for (int i = 0; i < ridges; ++i)
        {
            const float a = MathConstants<float>::pi * 0.5f + MathConstants<float>::pi * ((float) i + 0.5f) / (float) ridges;  // front half only
            const float x = c.x + std::sin (a) * knobR * -1.0f;
            const float depth = std::abs (std::cos (a));
            if (depth > 0.97f) continue;
            const float yTop = c.y + std::sqrt (jmax (0.0f, 1.0f - (x - c.x) * (x - c.x) / (knobR * knobR))) * knobR;
            g.setColour ((i % 2 == 0 ? Colours::white.withAlpha (0.10f * (1.0f - depth)) : Colours::black.withAlpha (0.35f)));
            g.drawLine (x, yTop - 0.5f, x, yTop + wall - 0.5f, 0.8f);
        }
        g.setColour (Colours::black.withAlpha (0.8f));
        g.drawEllipse (bottom, 0.8f);
    }

    // ---- top face: knurled black grip ring
    const auto face = Rectangle<float> (knobR * 2, knobR * 2).withCentre (c);
    {
        const bool creamGrip = style == (int) theme::Knob::Cream, silverGrip = style == (int) theme::Knob::Skirted;
        const Colour gTop = creamGrip ? Colour (0xffe9dec4) : (silverGrip ? Colour (0xffd0d0d2) : theme::knobGrip);
        const Colour gBot = creamGrip ? Colour (0xff8c7f63) : (silverGrip ? Colour (0xff57575a) : theme::knobGripDark);
        ColourGradient ring (gTop, face.getX(), face.getY(), gBot, face.getRight(), face.getBottom(), false);
        ring.addColour (0.45, creamGrip ? Colour (0xffc4b796) : (silverGrip ? Colour (0xff9a9a9e) : Colour (0xff1c1a18)));
        g.setGradientFill (ring);
        g.fillEllipse (face);
        const int knurls = big ? 90 : 60;
        for (int i = 0; i < knurls; ++i)
        {
            const float a = pi2 * (float) i / (float) knurls;
            const float light = 0.5f + 0.5f * std::cos (a + MathConstants<float>::pi * 0.25f);   // light from the top-left
            g.setColour (i % 2 == 0 ? Colours::white.withAlpha (0.04f + 0.16f * light) : Colours::black.withAlpha (0.45f));
            g.drawLine (Line<float> (c.getPointOnCircumference (knobR * 0.80f, a), c.getPointOnCircumference (knobR * 0.98f, a)), 0.9f);
        }
        // bevelled outer edge
        ColourGradient bevel (Colours::white.withAlpha (0.38f), face.getX(), face.getY(), Colours::black.withAlpha (0.6f), face.getRight(), face.getBottom(), false);
        g.setGradientFill (bevel);
        g.drawEllipse (face.reduced (0.6f), 1.2f);
    }

    // ---- the cap: brushed aluminium (tinted gold / anodized for those styles), glossy bakelite, cream, or the
    //      small hub of a chicken-head pointer
    const auto cap = face.reduced (knobR * (style == (int) theme::Knob::Skirted ? 0.34f : 0.24f));
    if (style == (int) theme::Knob::Bakelite || style == (int) theme::Knob::Skirted || style == (int) theme::Knob::ChickenHead
        || style == (int) theme::Knob::Cream)
    {
        const bool cream = style == (int) theme::Knob::Cream;
        const auto capArea = style == (int) theme::Knob::ChickenHead ? face.reduced (knobR * 0.45f) : cap;
        g.setColour (Colours::black.withAlpha (0.85f));
        g.fillEllipse (capArea.expanded (1.6f));
        const float cr = capArea.getWidth() * 0.5f;
        g.setGradientFill (ColourGradient (cream ? Colour (0xfff4ecd8) : Colour (0xff3a3a3e), capArea.getX(), capArea.getY(),
                                           cream ? Colour (0xffb5a888) : Colour (0xff050506), capArea.getRight(), capArea.getBottom(), false));
        g.fillEllipse (capArea);
        auto spec = Rectangle<float> (cr * 1.2f, cr * 0.7f).withCentre (c.translated (-cr * 0.2f, -cr * 0.42f));
        g.setGradientFill (ColourGradient (Colours::white.withAlpha (cream ? 0.45f : 0.30f), spec.getCentreX(), spec.getY(),
                                           Colours::white.withAlpha (0.0f), spec.getCentreX(), spec.getBottom(), false));
        g.fillEllipse (spec);
        g.setColour (Colours::black.withAlpha (0.5f));
        g.drawEllipse (capArea.reduced (0.4f), 0.9f);
    }
    else
    {
        const bool gold = style == (int) theme::Knob::Gold, anod = style == (int) theme::Knob::Colour;
        const Colour tint = gold ? Colour::fromFloatRGBA (1.0f, 0.80f, 0.42f, 1.0f)
                                 : (anod ? theme::accent.withMultipliedBrightness (0.75f).withMultipliedSaturation (0.8f) : Colour::fromFloatRGBA (0.96f, 0.95f, 0.93f, 1.0f));
        // groove between grip and cap
        g.setColour (Colours::black.withAlpha (0.85f));
        g.fillEllipse (cap.expanded (1.6f));
        const int wedges = 144;
        const float cr = cap.getWidth() * 0.5f;
        for (int i = 0; i < wedges; ++i)
        {
            const float a0 = pi2 * (float) i / (float) wedges, a1 = pi2 * (float) (i + 1) / (float) wedges + 0.01f;
            const float mid = (a0 + a1) * 0.5f;
            const float sheen = std::pow (0.5f + 0.5f * std::cos (2.0f * (mid + MathConstants<float>::pi * 0.25f)), 2.2f);
            const float tilt = 0.5f + 0.5f * std::cos (mid + MathConstants<float>::pi * 0.25f);   // brighter toward the light
            const float v = 0.22f + 0.55f * sheen + 0.15f * tilt;
            Path wedge;
            wedge.addPieSegment (cap, a0, a1, 0.0f);
            const float vv = anod ? jmin (1.0f, v * 1.25f + 0.1f) : v;
            g.setColour (Colour::fromFloatRGBA (vv * tint.getFloatRed(), vv * tint.getFloatGreen(), vv * tint.getFloatBlue(), 1.0f));
            g.fillPath (wedge);
        }
        // machining rings
        for (float rr = cr - 1.2f; rr > 1.5f; rr -= 1.25f)
        {
            g.setColour ((((int) (rr * 4.0f)) % 3 == 0 ? Colours::white.withAlpha (0.05f) : Colours::black.withAlpha (0.05f)));
            g.drawEllipse (Rectangle<float> (rr * 2, rr * 2).withCentre (c), 0.5f);
        }
        // the cap is slightly domed: darker toward the rim, soft specular on the light side
        g.setGradientFill (ColourGradient (Colours::transparentBlack, c, Colours::black.withAlpha (0.42f), c.translated (cr, 0), true));
        g.fillEllipse (cap);
        auto spec = Rectangle<float> (cr * 1.1f, cr * 0.75f).withCentre (c.translated (-cr * 0.25f, -cr * 0.38f));
        g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.32f), spec.getCentreX(), spec.getY(), Colours::white.withAlpha (0.0f), spec.getCentreX(), spec.getBottom(), false));
        g.fillEllipse (spec);
        // crisp edge: light on the bottom-right (it catches the light inside the groove), dark top-left
        ColourGradient edge (Colours::black.withAlpha (0.55f), cap.getX(), cap.getY(), Colours::white.withAlpha (0.35f), cap.getRight(), cap.getBottom(), false);
        g.setGradientFill (edge);
        g.drawEllipse (cap.reduced (0.4f), 0.9f);
    }

    knobCache[key] = img;
    if (knobCache.size() > 64) knobCache.erase (knobCache.begin());
    return img;
}

void HardwareLookAndFeel::drawBrushedCap (Graphics& g, Rectangle<float> cap)
{
    const auto c = cap.getCentre();
    const float cr = cap.getWidth() * 0.5f, pi2 = MathConstants<float>::twoPi;
    const int wedges = 144;
    for (int i = 0; i < wedges; ++i)
    {
        const float a0 = pi2 * (float) i / (float) wedges, a1 = pi2 * (float) (i + 1) / (float) wedges + 0.01f;
        const float mid = (a0 + a1) * 0.5f;
        const float sheen = std::pow (0.5f + 0.5f * std::cos (2.0f * (mid + MathConstants<float>::pi * 0.25f)), 2.2f);
        const float tilt = 0.5f + 0.5f * std::cos (mid + MathConstants<float>::pi * 0.25f);
        const float v = 0.20f + 0.52f * sheen + 0.15f * tilt;
        Path wedge;
        wedge.addPieSegment (cap, a0, a1, 0.0f);
        g.setColour (Colour::fromFloatRGBA (v * 0.96f, v * 0.95f, v * 0.93f, 1.0f));
        g.fillPath (wedge);
    }
    for (float rr = cr - 1.2f; rr > 1.5f; rr -= 1.25f)
    {
        g.setColour ((((int) (rr * 4.0f)) % 3 == 0 ? Colours::white.withAlpha (0.05f) : Colours::black.withAlpha (0.05f)));
        g.drawEllipse (Rectangle<float> (rr * 2, rr * 2).withCentre (c), 0.5f);
    }
    g.setGradientFill (ColourGradient (Colours::transparentBlack, c, Colours::black.withAlpha (0.42f), c.translated (cr, 0), true));
    g.fillEllipse (cap);
    auto spec = Rectangle<float> (cr * 1.1f, cr * 0.75f).withCentre (c.translated (-cr * 0.25f, -cr * 0.38f));
    g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.3f), spec.getCentreX(), spec.getY(), Colours::white.withAlpha (0.0f), spec.getCentreX(), spec.getBottom(), false));
    g.fillEllipse (spec);
    ColourGradient edge (Colours::black.withAlpha (0.55f), cap.getX(), cap.getY(), Colours::white.withAlpha (0.35f), cap.getRight(), cap.getBottom(), false);
    g.setGradientFill (edge);
    g.drawEllipse (cap.reduced (0.4f), 0.9f);
}

void HardwareLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                          float startAngle, float endAngle, Slider& s)
{
    const bool bipolar = s.getProperties().getWithDefault ("bipolar", false);
    const bool big     = s.getProperties().getWithDefault ("big", false);
    const bool active  = s.isMouseOverOrDragging();
    auto area = Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const float size = jmin (area.getWidth(), area.getHeight());
    const auto c = area.getCentre();
    const float arcW = big ? 4.4f : (size < 50.0f ? 3.0f : 3.6f);
    const float arcR = size * 0.5f - arcW * 0.5f - (big ? 7.5f : 6.5f);
    const float knobR = arcR - arcW * 0.5f - (big ? 6.0f : 4.0f);
    const float angle = startAngle + pos * (endAngle - startAngle);
    const float scale = jlimit (0.5f, 4.0f, g.getInternalContext().getPhysicalPixelScaleFactor());

    // static body
    const auto body = knobBody (arcR, knobR, arcW, big, startAngle, endAngle, scale);
    const float half = arcR + arcW + 7.0f;
    g.setOpacity (1.0f);
    g.drawImage (body, Rectangle<float> (half * 2.0f, half * 2.0f).withCentre (c));

    // lit neon value arc
    const float from = bipolar ? (startAngle + endAngle) * 0.5f : startAngle;
    if (std::abs (angle - from) > 0.01f)
    {
        Path val;
        val.addCentredArc (c.x, c.y, arcR, arcR, 0, jmin (from, angle), jmax (from, angle), true);
        neon::glowStroke (g, val, s.isEnabled() ? theme::accent : theme::silkDim, arcW, s.isEnabled() ? (active ? 1.6f : 1.25f) : 0.2f);
        // hot end cap
        const auto tip = c.getPointOnCircumference (arcR, angle);
        g.setColour (theme::accentHot.withAlpha (s.isEnabled() ? 0.9f : 0.2f));
        g.fillEllipse (Rectangle<float> (arcW * 0.9f, arcW * 0.9f).withCentre (tip));
    }
    if (bipolar)
    {
        g.setColour (theme::silk.withAlpha (0.7f));
        g.fillEllipse (Rectangle<float> (2.4f, 2.4f).withCentre (c.getPointOnCircumference (arcR + arcW + 3.0f, from)));
    }

    // rotating parts: an engraved, lit indicator across the grip ring onto the cap
    const float capR = knobR * 0.76f;
    if (theme::skin.knob == theme::Knob::ChickenHead)
    {
        // the classic pointer knob: a tapered bakelite beak turning with the value
        const auto tipP = c.getPointOnCircumference (knobR * 1.02f, angle);
        const auto tailP = c.getPointOnCircumference (knobR * 0.62f, angle + MathConstants<float>::pi);
        const auto l = c.getPointOnCircumference (knobR * 0.38f, angle - MathConstants<float>::halfPi);
        const auto r = c.getPointOnCircumference (knobR * 0.38f, angle + MathConstants<float>::halfPi);
        Path beak;
        beak.startNewSubPath (tipP);
        beak.quadraticTo (r.translated ((tipP.x - c.x) * 0.15f, (tipP.y - c.y) * 0.15f), r);
        beak.quadraticTo (c.getPointOnCircumference (knobR * 0.55f, angle + MathConstants<float>::pi * 0.8f), tailP);
        beak.quadraticTo (c.getPointOnCircumference (knobR * 0.55f, angle - MathConstants<float>::pi * 0.8f), l);
        beak.quadraticTo (l.translated ((tipP.x - c.x) * 0.15f, (tipP.y - c.y) * 0.15f), tipP);
        beak.closeSubPath();
        g.setColour (Colours::black.withAlpha (0.6f));
        g.fillPath (beak, AffineTransform::translation (1.0f, 2.5f));
        g.setGradientFill (ColourGradient (Colour (0xff3c3a3a), c.x - knobR, c.y - knobR, Colour (0xff070707), c.x + knobR, c.y + knobR, false));
        g.fillPath (beak);
        g.setColour (Colours::white.withAlpha (0.18f));
        g.strokePath (beak, PathStrokeType (0.8f));
    }
    {
        const auto p0 = c.getPointOnCircumference (capR * 0.30f, angle);
        const auto p1 = c.getPointOnCircumference (knobR * 0.94f, angle);
        // engraving shadow, then the light pipe
        g.setColour (Colours::black.withAlpha (0.75f));
        g.drawLine (Line<float> (p0.translated (0.4f, 0.9f), p1.translated (0.4f, 0.9f)), big ? 3.4f : 2.6f);
        Path ptr;
        ptr.startNewSubPath (p0);
        ptr.lineTo (p1);
        neon::glowStroke (g, ptr, s.isEnabled() ? theme::accent : theme::silkDim, big ? 2.2f : 1.7f, s.isEnabled() ? (active ? 1.3f : 1.0f) : 0.2f);
    }
}

// --------------------------------------------------------------------------------------------- buttons
void HardwareLookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool highlighted, bool down)
{
    if (b.getProperties().getWithDefault ("screen", false))
    {
        auto r = b.getLocalBounds().toFloat();
        const auto glass = neon::screenBezel (g, r, 5.0f);
        if (highlighted || down)
        {
            g.setColour (theme::accent.withAlpha (down ? 0.6f : 0.35f));
            g.drawRoundedRectangle (glass.reduced (0.5f), 3.0f, 1.0f);
        }
        neon::glassOverlay (g, glass, 3.0f, true);
        return;
    }
    auto r = b.getLocalBounds().toFloat().reduced (1.5f);
    const bool on = b.getToggleState();
    const bool led = b.getProperties().getWithDefault ("led", false);
    const bool backlit = on && ! led;
    const float rad = 4.0f;

    // Shadow + well
    g.setColour (Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (r.translated (0, 2.0f).expanded (1.0f), rad + 1.0f);
    g.setColour (Colours::black.withAlpha (0.7f));
    g.fillRoundedRectangle (r.translated (0, 1.0f), rad);
    g.setColour (theme::edgeDark);
    g.fillRoundedRectangle (r, rad);

    // Keycap
    auto cap = r.reduced (1.3f).translated (0, down ? 1.0f : 0.0f);
    if (down) cap = cap.withTrimmedBottom (0.6f);
    Colour top = highlighted ? Colour (0xff4a4a4a) : theme::buttonTop;
    Colour bottom = theme::buttonBottom;
    if (backlit) { top = theme::buttonLitTop(); bottom = theme::buttonLitBottom(); }
    g.setGradientFill (ColourGradient (top, cap.getX(), cap.getY(), bottom, cap.getX(), cap.getBottom(), false));
    g.fillRoundedRectangle (cap, rad - 1.0f);

    if (backlit)
    {
        // Light leaking from inside the cap
        g.setGradientFill (ColourGradient (theme::accent.withAlpha (0.35f), cap.getCentreX(), cap.getCentreY(),
                                           theme::accent.withAlpha (0.0f), cap.getRight(), cap.getCentreY(), true));
        g.fillRoundedRectangle (cap, rad - 1.0f);
        g.setColour (theme::accent.withAlpha (0.85f));
        g.drawRoundedRectangle (cap.reduced (0.5f), rad - 1.0f, 1.0f);
        g.setColour (theme::accentGlow.withAlpha (0.25f));
        g.drawRoundedRectangle (r.expanded (0.5f), rad + 0.5f, 1.6f);
    }

    // Bevelled edge: bright top/left, dark bottom/right
    {
        ColourGradient bevel (Colours::white.withAlpha (down ? 0.05f : (backlit ? 0.3f : 0.22f)), cap.getX(), cap.getY(),
                              Colours::black.withAlpha (0.5f), cap.getRight(), cap.getBottom(), false);
        g.setGradientFill (bevel);
        g.drawRoundedRectangle (cap.reduced (0.6f), rad - 1.0f, 1.2f);
    }
    g.setColour (Colours::white.withAlpha (down ? 0.04f : (backlit ? 0.25f : 0.16f)));
    g.drawLine (cap.getX() + 3, cap.getY() + 1.0f, cap.getRight() - 3, cap.getY() + 1.0f, 1.0f);
    g.setColour (Colours::black.withAlpha (0.45f));
    g.drawLine (cap.getX() + 3, cap.getBottom() - 0.5f, cap.getRight() - 3, cap.getBottom() - 0.5f, 1.0f);

    if (led)
        drawLED (g, { cap.getX() + 11.0f, cap.getCentreY() }, 3.0f, on,
                 b.getProperties().getWithDefault ("ledAmber", false) ? theme::accent : Colour());
}

Font HardwareLookAndFeel::getTextButtonFont (TextButton&, int buttonHeight)
{
    return theme::font (jmin (14.0f, (float) buttonHeight * 0.52f), theme::Weight::Bold);
}

void HardwareLookAndFeel::drawButtonText (Graphics& g, TextButton& b, bool, bool down)
{
    auto r = b.getLocalBounds().translated (0, down ? 1 : 0);
    if (b.getProperties().getWithDefault ("led", false))
        r.removeFromLeft (16);
    const auto font = getTextButtonFont (b, b.getHeight());
    const bool on = b.getToggleState() && b.isEnabled();
    auto col = ! b.isEnabled() ? theme::keyText.withAlpha (0.45f) : (on ? theme::accentHot : theme::keyText);
    const bool custom = b.getProperties().contains ("textColour");
    if (custom)
        col = Colour ((uint32) (int64) b.getProperties()["textColour"]);
    const auto t = b.getButtonText().toUpperCase();
    const auto tr = r.reduced (3, 0).toFloat();

    if (b.getProperties().getWithDefault ("screen", false))
    {
        neon::glowText (g, t, tr, theme::font (15.0f, theme::Weight::Bold), custom ? col : theme::accent, Justification::centred, 5.0f, 1.1f);
        return;
    }
    if (on || custom)
    {
        neon::glowText (g, t, tr, font, col, Justification::centred, 5.0f, on ? 0.9f : 0.7f);
        return;
    }
    // Silkscreen with a 1px emboss
    g.setFont (font);
    g.setColour (Colours::black.withAlpha (0.6f));
    g.drawFittedText (t, tr.translated (0, 1.0f).toNearestInt(), Justification::centred, 1);
    g.setColour (col);
    g.drawFittedText (t, tr.toNearestInt(), Justification::centred, 1);
}

void HardwareLookAndFeel::drawToggleButton (Graphics& g, ToggleButton& b, bool, bool)
{
    auto r = b.getLocalBounds().toFloat();
    drawLED (g, { r.getX() + 8.0f, r.getCentreY() }, 3.6f, b.getToggleState());
    const auto font = theme::font (13.0f, theme::Weight::Bold);
    const auto t = b.getButtonText().toUpperCase();
    g.setFont (font);
    g.setColour (Colours::black.withAlpha (0.6f));
    g.drawFittedText (t, b.getLocalBounds().withTrimmedLeft (18).translated (0, 1), Justification::centredLeft, 1);
    g.setColour (b.getToggleState() ? theme::silk : theme::silkDim);
    g.drawFittedText (t, b.getLocalBounds().withTrimmedLeft (18), Justification::centredLeft, 1);
}

// --------------------------------------------------------------------------------------------- combo / popup
void HardwareLookAndFeel::drawComboBox (Graphics& g, int w, int h, bool down, int, int, int, int, ComboBox& box)
{
    auto r = Rectangle<float> (0, 0, (float) w, (float) h);
    // A small screen in a bezel
    g.setGradientFill (ColourGradient (Colour (0xff040303), 0, 0, Colour (0xff3a3530), 0, (float) h, false));
    g.fillRoundedRectangle (r, 4.0f);
    auto glass = r.reduced (2.0f);
    g.setGradientFill (ColourGradient (theme::screenTop, 0, glass.getY(), theme::screen, 0, glass.getBottom(), false));
    g.fillRoundedRectangle (glass, 3.0f);
    g.setGradientFill (ColourGradient (Colours::black.withAlpha (0.8f), 0, glass.getY(), Colours::transparentBlack, 0, glass.getY() + 5.0f, false));
    g.fillRoundedRectangle (glass.withHeight (5.0f), 3.0f);
    g.setColour (Colours::black.withAlpha (jlimit (0.0f, 1.0f, 0.2f * theme::scanlines)));
    for (float yy = glass.getY() + 1.0f; yy < glass.getBottom() && theme::scanlines > 0.0f; yy += 3.0f)
        g.fillRect (glass.getX(), yy, glass.getWidth(), 1.0f);
    if (box.hasKeyboardFocus (true) || down || box.isMouseOver (true))
    {
        g.setColour (theme::accent.withAlpha (0.45f));
        g.drawRoundedRectangle (glass.reduced (0.5f), 3.0f, 1.0f);
    }
    g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.06f), 0, glass.getY(), Colours::transparentWhite, 0, glass.getCentreY(), false));
    g.fillRoundedRectangle (glass.withHeight (glass.getHeight() * 0.5f), 3.0f);

    Path arrow;
    const float ax = (float) w - 11.0f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 3);
    g.setColour (theme::accentGlow.withAlpha (0.35f));
    g.strokePath (arrow, PathStrokeType (2.5f));
    g.setColour (theme::accent);
    g.fillPath (arrow);
}

Font HardwareLookAndFeel::getComboBoxFont (ComboBox&)  { return theme::font (14.0f, theme::Weight::Bold); }
Font HardwareLookAndFeel::getPopupMenuFont()           { return theme::font (15.0f, theme::Weight::SemiBold); }
Font HardwareLookAndFeel::getAlertWindowTitleFont()    { return theme::font (20.0f, theme::Weight::Black); }
Font HardwareLookAndFeel::getAlertWindowMessageFont()  { return theme::font (15.0f, theme::Weight::Medium); }
Font HardwareLookAndFeel::getAlertWindowFont()         { return theme::font (14.0f, theme::Weight::SemiBold); }

void HardwareLookAndFeel::positionComboBoxText (ComboBox& box, Label& label)
{
    label.setBounds (7, 1, box.getWidth() - 23, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
    label.setJustificationType (Justification::centredLeft);
}

void HardwareLookAndFeel::drawPopupMenuBackground (Graphics& g, int w, int h)
{
    g.setGradientFill (ColourGradient (Colour (0xff1a1714), 0, 0, Colour (0xff0d0c0a), 0, (float) h, false));
    g.fillAll();
    g.setColour (theme::accent.withAlpha (0.18f));
    g.drawRect (0, 0, w, h, 3);
    g.setColour (theme::accent.withAlpha (0.7f));
    g.drawRect (0, 0, w, h, 1);
}

void HardwareLookAndFeel::drawPopupMenuItem (Graphics& g, const Rectangle<int>& area, bool isSeparator, bool isActive,
                                           bool isHighlighted, bool isTicked, bool hasSubMenu, const String& text,
                                           const String& shortcutKeyText, const Drawable* icon, const Colour* textColour)
{
    if (isHighlighted && isActive && ! isSeparator)
    {
        auto r = area.toFloat().reduced (3.0f, 1.0f);
        g.setGradientFill (ColourGradient (theme::accent, r.getX(), r.getY(), theme::accentGlow, r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (theme::accentHot.withAlpha (0.6f));
        g.drawLine (r.getX() + 3, r.getY() + 0.5f, r.getRight() - 3, r.getY() + 0.5f, 1.0f);
        isHighlighted = false;   // the base class must not paint its own highlight; we draw the text dark ourselves
        const auto dark = Colours::black;
        LookAndFeel_V4::drawPopupMenuItem (g, area, isSeparator, isActive, false, isTicked, hasSubMenu, text, shortcutKeyText, icon, &dark);
        return;
    }
    LookAndFeel_V4::drawPopupMenuItem (g, area, isSeparator, isActive, isHighlighted, isTicked, hasSubMenu, text, shortcutKeyText, icon, textColour);
}

Label* HardwareLookAndFeel::createSliderTextBox (Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setColour (Label::textColourId, theme::accent);
    l->setColour (Label::backgroundColourId, theme::screen);
    l->setFont (theme::font (12.0f));
    return l;
}

void HardwareLookAndFeel::drawBubble (Graphics& g, BubbleComponent&, const Point<float>&, const Rectangle<float>& body)
{
    g.setColour (theme::screen);
    g.fillRoundedRectangle (body, 4.0f);
    g.setColour (theme::accent.withAlpha (0.5f));
    g.drawRoundedRectangle (body.reduced (0.5f), 4.0f, 1.0f);
}

// --------------------------------------------------------------------------------------------- faders
// Console fader: recessed slot with a printed scale, neon fill from the centre detent, brushed metal cap.
void HardwareLookAndFeel::drawLinearSlider (Graphics& g, int x, int y, int w, int h, float sliderPos,
                                            float, float, Slider::SliderStyle style, Slider& s)
{
    if (style != Slider::LinearVertical) { LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, sliderPos, 0, 0, style, s); return; }
    const auto r = Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const float cx = r.getCentreX();
    const float capH = jmin (26.0f, r.getHeight() * 0.16f), capW = jmin (r.getWidth() - 2.0f, 20.0f);
    const float top = r.getY() + capH * 0.5f, bottom = r.getBottom() - capH * 0.5f;

    // printed scale
    const int ticks = 9;
    for (int i = 0; i < ticks; ++i)
    {
        const float ty = top + (bottom - top) * (float) i / (float) (ticks - 1);
        const bool major = i == 0 || i == ticks - 1 || i == ticks / 2;
        g.setColour (theme::silk.withAlpha (major ? 0.5f : 0.22f));
        const float len = major ? 5.0f : 3.0f;
        g.fillRect (cx - capW * 0.5f - len - 1.0f, ty - 0.5f, len, 1.0f);
        g.fillRect (cx + capW * 0.5f + 1.0f, ty - 0.5f, len, 1.0f);
    }

    // slot
    auto slot = Rectangle<float> (cx - 2.5f, top - 3.0f, 5.0f, bottom - top + 6.0f);
    g.setColour (Colours::white.withAlpha (0.06f));
    g.fillRoundedRectangle (slot.translated (0, 1.0f).expanded (0.6f), 2.5f);
    g.setColour (Colours::black);
    g.fillRoundedRectangle (slot, 2.5f);

    // neon fill from the centre (bipolar) or the bottom
    const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
    const float from = bipolar ? jmap ((float) s.valueToProportionOfLength (0.0), bottom, top) : bottom;
    const float pos = jlimit (top, bottom, sliderPos);
    if (std::abs (pos - from) > 0.5f)
    {
        Path p;
        p.startNewSubPath (cx, from);
        p.lineTo (cx, pos);
        neon::glowStroke (g, p, s.isEnabled() ? theme::accent : theme::silkDim, 2.0f, s.isMouseOverOrDragging() ? 1.4f : 1.0f);
    }
    else
    {
        g.setColour (theme::accent.withAlpha (0.35f));
        g.fillEllipse (Rectangle<float> (3.0f, 3.0f).withCentre ({ cx, from }));
    }

    // cap: shadow, body, ridges, lit index line
    auto cap = Rectangle<float> (capW, capH).withCentre ({ cx, pos });
    neon::dropShadow (g, cap, 2.5f, 3.0f, { 0.0f, 2.5f }, 0.9f);
    ColourGradient body (Colour (0xffd9d6d2), cap.getX(), cap.getY(), Colour (0xff4a4846), cap.getX(), cap.getBottom(), false);
    body.addColour (0.45, Colour (0xff9a9794));
    body.addColour (0.55, Colour (0xff6c6a67));
    g.setGradientFill (body);
    g.fillRoundedRectangle (cap, 2.5f);
    for (float yy = cap.getY() + 3.0f; yy < cap.getBottom() - 2.0f; yy += 2.0f)
    {
        g.setColour (Colours::black.withAlpha (0.22f));
        g.fillRect (cap.getX() + 2.0f, yy, cap.getWidth() - 4.0f, 0.8f);
        g.setColour (Colours::white.withAlpha (0.18f));
        g.fillRect (cap.getX() + 2.0f, yy + 0.8f, cap.getWidth() - 4.0f, 0.6f);
    }
    g.setColour (Colours::black);
    g.fillRect (cap.getX() + 1.0f, cap.getCentreY() - 1.2f, cap.getWidth() - 2.0f, 2.4f);
    g.setColour (theme::accentHot.withAlpha (s.isEnabled() ? 0.95f : 0.3f));
    g.fillRect (cap.getX() + 2.0f, cap.getCentreY() - 0.5f, cap.getWidth() - 4.0f, 1.0f);
    g.setColour (Colours::white.withAlpha (0.4f));
    g.drawRoundedRectangle (cap.reduced (0.5f), 2.5f, 0.8f);
}
}
