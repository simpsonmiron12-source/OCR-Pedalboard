#include "PedalArt.h"
#include "Theme.h"
#include "Neon.h"
#include "HardwareLookAndFeel.h"

namespace ocrui::pedalart {

using namespace juce;
namespace theme = ocrui::theme;

Colour paint(const PedalInfo& p) { return Colour(p.colour); }
Colour ink(const PedalInfo& p) { return Colour(p.ink); }

namespace
{
uint32 seedOf(const PedalInfo& p)
{
    uint32 h = 2166136261u;
    for (const char* c = p.id; *c; ++c) { h ^= (uint8) *c; h *= 16777619u; }
    return h;
}

void finishTexture(Graphics& g, const Path& shape, Rectangle<float> r, const PedalInfo& p)
{
    Graphics::ScopedSaveState ss(g);
    g.reduceClipRegion(shape);
    const auto base = paint(p);
    Random rnd((int64) seedOf(p));
    switch (p.finish)
    {
        case Finish::Sparkle:
        {
            // metal-flake: tiny bright and dark flakes in the clear coat
            const int n = (int) (r.getWidth() * r.getHeight() / 26.0f);
            for (int i = 0; i < n; ++i)
            {
                const float x = r.getX() + rnd.nextFloat() * r.getWidth(), y = r.getY() + rnd.nextFloat() * r.getHeight();
                const float s = 0.6f + rnd.nextFloat() * 0.9f;
                const bool bright = rnd.nextFloat() < 0.6f;
                g.setColour(bright ? base.brighter(0.9f).withAlpha(0.22f + rnd.nextFloat() * 0.35f) : base.darker(0.8f).withAlpha(0.35f));
                g.fillRect(x, y, s, s);
            }
            break;
        }
        case Finish::Hammertone:
        {
            // hammered paint: overlapping soft craters, lighter rims
            const int n = (int) (r.getWidth() * r.getHeight() / 160.0f);
            for (int i = 0; i < n; ++i)
            {
                const float x = r.getX() + rnd.nextFloat() * r.getWidth(), y = r.getY() + rnd.nextFloat() * r.getHeight();
                const float s = 3.0f + rnd.nextFloat() * 7.0f;
                g.setGradientFill(ColourGradient(base.darker(0.5f).withAlpha(0.35f), x, y, base.brighter(0.5f).withAlpha(0.0f), x + s, y + s, true));
                g.fillEllipse(x - s, y - s, s * 2.0f, s * 2.0f);
            }
            break;
        }
        case Finish::Brushed:
        {
            for (float y = r.getY(); y < r.getBottom(); y += 1.0f)
            {
                g.setColour((rnd.nextFloat() < 0.5f ? Colours::white : Colours::black).withAlpha(0.025f + rnd.nextFloat() * 0.05f));
                g.fillRect(r.getX(), y, r.getWidth(), 0.6f);
            }
            break;
        }
        case Finish::Matte:
        {
            const int n = (int) (r.getWidth() * r.getHeight() / 9.0f);
            for (int i = 0; i < n; ++i)
            {
                g.setColour((rnd.nextBool() ? Colours::white : Colours::black).withAlpha(0.035f));
                g.fillRect(r.getX() + rnd.nextFloat() * r.getWidth(), r.getY() + rnd.nextFloat() * r.getHeight(), 1.0f, 1.0f);
            }
            break;
        }
        case Finish::Tolex:
        {
            for (float y = r.getY(); y < r.getBottom(); y += 2.0f)
                for (float x = r.getX() + (((int) y / 2) % 2) * 1.5f; x < r.getRight(); x += 3.0f)
                {
                    g.setColour(Colours::white.withAlpha(0.03f + rnd.nextFloat() * 0.03f));
                    g.fillRect(x, y, 1.2f, 1.0f);
                }
            break;
        }
        case Finish::Gloss: break;
    }
}
} // namespace

void enclosure(Graphics& g, Rectangle<float> b, const PedalInfo& p, bool selected, Colour accent)
{
    const float corner = 9.0f;
    const auto base = paint(p);
    // contact shadow on the board
    neon::dropShadow(g, b, corner, 9.0f, { 0.0f, 5.0f }, 0.85f);
    // die-cast side wall (darker, visible at the bottom)
    g.setColour(base.darker(1.4f));
    g.fillRoundedRectangle(b, corner);
    // the top face
    auto top = b.withTrimmedBottom(4.0f);
    Path face;
    face.addRoundedRectangle(top, corner);
    g.setGradientFill(ColourGradient(base.brighter(0.18f), top.getX(), top.getY(), base.darker(0.35f), top.getX(), top.getBottom(), false));
    g.fillPath(face);
    finishTexture(g, face, top, p);
    // clear-coat highlight: broad diagonal sheen + edge bevel
    {
        Graphics::ScopedSaveState ss(g);
        g.reduceClipRegion(face);
        const float sheen = p.finish == Finish::Matte || p.finish == Finish::Tolex ? 0.05f : (p.finish == Finish::Gloss || p.finish == Finish::Sparkle ? 0.22f : 0.12f);
        g.setGradientFill(ColourGradient(Colours::white.withAlpha(sheen), top.getX(), top.getY(), Colours::white.withAlpha(0.0f),
                                         top.getX() + top.getWidth() * 0.55f, top.getY() + top.getHeight() * 0.35f, false));
        g.fillRect(top);
        g.setGradientFill(ColourGradient(Colours::transparentBlack, top.getX(), top.getBottom() - 30.0f, Colours::black.withAlpha(0.22f),
                                         top.getX(), top.getBottom(), false));
        g.fillRect(top);
    }
    g.setColour(Colours::white.withAlpha(0.28f));
    g.drawRoundedRectangle(top.reduced(1.0f), corner - 1.0f, 1.0f);
    g.setColour(Colours::black.withAlpha(0.75f));
    g.drawRoundedRectangle(b, corner, 1.2f);
    // four bottom-plate screws peeking at the corners
    for (auto pt : { top.getTopLeft().translated(7.0f, 7.0f), top.getTopRight().translated(-7.0f, 7.0f),
                     top.getBottomLeft().translated(7.0f, -7.0f), top.getBottomRight().translated(-7.0f, -7.0f) })
        HardwareLookAndFeel::drawScrew(g, pt, 2.4f, pt.x * 0.05f + pt.y * 0.03f);
    if (selected)
    {
        neon::blurred(g, b.expanded(8.0f), 6.0f, 0.9f, [&](Graphics& lg) { lg.setColour(accent); lg.drawRoundedRectangle(b.expanded(2.0f), corner + 2.0f, 3.0f); });
        g.setColour(accent.interpolatedWith(Colours::white, 0.4f));
        g.drawRoundedRectangle(b.expanded(2.0f), corner + 2.0f, 1.4f);
    }
}

void sideJacks(Graphics& g, Rectangle<float> b)
{
    // 1/4" jacks on both sides and the 9 V barrel on top
    for (int side = 0; side < 2; ++side)
    {
        const float x = side == 0 ? b.getX() - 4.0f : b.getRight() - 3.0f;
        auto j = Rectangle<float>(x, b.getY() + 30.0f, 7.0f, 18.0f);
        g.setGradientFill(ColourGradient(Colour(0xffd8d8d6), j.getX(), j.getY(), Colour(0xff4a4a48), j.getX(), j.getBottom(), false));
        g.fillRoundedRectangle(j, 2.0f);
        g.setColour(Colours::black.withAlpha(0.7f));
        g.drawRoundedRectangle(j, 2.0f, 0.8f);
    }
    auto dc = Rectangle<float>(10.0f, 6.0f).withCentre({ b.getCentreX(), b.getY() - 1.0f });
    g.setColour(Colour(0xff151515));
    g.fillRoundedRectangle(dc, 2.0f);
    g.setColour(Colour(0xff6a6a68));
    g.fillEllipse(Rectangle<float>(3.0f, 3.0f).withCentre(dc.getCentre()));
}

void knob(Graphics& g, Point<float> c, float r, float v, KnobStyle style, Colour inkCol, Colour paintCol)
{
    const float a = MathConstants<float>::pi * (-0.75f + 1.5f * jlimit(0.0f, 1.0f, v));
    // skirt shadow
    g.setColour(Colours::black.withAlpha(0.55f));
    g.fillEllipse(Rectangle<float>(r * 2.3f, r * 2.3f).withCentre(c.translated(0.0f, r * 0.22f)));
    auto body = Rectangle<float>(r * 2.0f, r * 2.0f).withCentre(c);
    auto pointer = [&](Colour col, float from, float to, float w) {
        Path pt;
        pt.addRoundedRectangle(-w * 0.5f, -r * to, w, r * (to - from), w * 0.5f);
        g.setColour(col);
        g.fillPath(pt, AffineTransform::rotation(a).translated(c));
    };
    switch (style)
    {
        case KnobStyle::Chrome:
        {
            g.setGradientFill(ColourGradient(Colour(0xfff4f4f2), body.getX(), body.getY(), Colour(0xff55585c), body.getRight(), body.getBottom(), false));
            g.fillEllipse(body);
            for (int i = 0; i < 28; ++i)       // knurled edge
            {
                const float t = MathConstants<float>::twoPi * (float) i / 28.0f;
                g.setColour(Colours::black.withAlpha(0.25f));
                g.drawLine(c.x + std::cos(t) * r * 0.82f, c.y + std::sin(t) * r * 0.82f, c.x + std::cos(t) * r, c.y + std::sin(t) * r, 0.8f);
            }
            auto cap = body.reduced(r * 0.22f);
            g.setGradientFill(ColourGradient(Colour(0xffffffff), cap.getX(), cap.getY(), Colour(0xff8d9096), cap.getRight(), cap.getBottom(), false));
            g.fillEllipse(cap);
            pointer(Colour(0xff111111), 0.15f, 0.92f, std::max(1.6f, r * 0.12f));
            break;
        }
        case KnobStyle::Cream:
        {
            g.setGradientFill(ColourGradient(Colour(0xfff6eedb), body.getX(), body.getY(), Colour(0xffa79a7a), body.getRight(), body.getBottom(), false));
            g.fillEllipse(body);
            auto cap = body.reduced(r * 0.18f);
            g.setGradientFill(ColourGradient(Colour(0xfffffbf0), cap.getX(), cap.getY(), Colour(0xffd8ccb0), cap.getRight(), cap.getBottom(), false));
            g.fillEllipse(cap);
            pointer(Colour(0xff1a1610), 0.2f, 0.95f, std::max(1.6f, r * 0.13f));
            break;
        }
        case KnobStyle::Chicken:
        {
            g.setGradientFill(ColourGradient(Colour(0xff3a3a3a), body.getX(), body.getY(), Colour(0xff0a0a0a), body.getRight(), body.getBottom(), false));
            g.fillEllipse(body.reduced(r * 0.15f));
            Path head;           // the tapered "chicken head" pointer
            head.startNewSubPath(0.0f, -r * 1.12f);
            head.quadraticTo(r * 0.45f, -r * 0.2f, r * 0.42f, r * 0.55f);
            head.quadraticTo(0.0f, r * 0.8f, -r * 0.42f, r * 0.55f);
            head.quadraticTo(-r * 0.45f, -r * 0.2f, 0.0f, -r * 1.12f);
            head.closeSubPath();
            g.setColour(Colours::black.withAlpha(0.5f));
            g.fillPath(head, AffineTransform::rotation(a).translated(c.translated(0.5f, 1.2f)));
            g.setGradientFill(ColourGradient(Colour(0xff4a4a4a), c.x - r, c.y - r, Colour(0xff080808), c.x + r, c.y + r, false));
            g.fillPath(head, AffineTransform::rotation(a).translated(c));
            pointer(Colour(0xfff2efe8), 0.35f, 1.0f, std::max(1.4f, r * 0.1f));
            break;
        }
        case KnobStyle::Cap:
        case KnobStyle::Black:
        {
            g.setGradientFill(ColourGradient(Colour(0xff444444), body.getX(), body.getY(), Colour(0xff050505), body.getRight(), body.getBottom(), false));
            g.fillEllipse(body);
            for (int i = 0; i < 24; ++i)       // ribbed skirt
            {
                const float t = MathConstants<float>::twoPi * (float) i / 24.0f + a;
                g.setColour(Colours::white.withAlpha(0.07f));
                g.drawLine(c.x + std::cos(t) * r * 0.78f, c.y + std::sin(t) * r * 0.78f, c.x + std::cos(t) * r * 0.98f, c.y + std::sin(t) * r * 0.98f, 1.0f);
            }
            auto cap = body.reduced(r * 0.24f);
            if (style == KnobStyle::Cap)
            {
                const auto cc = inkCol.getPerceivedBrightness() > 0.5f ? inkCol : paintCol.brighter(0.6f);
                g.setGradientFill(ColourGradient(cc.brighter(0.4f), cap.getX(), cap.getY(), cc.darker(0.6f), cap.getRight(), cap.getBottom(), false));
            }
            else g.setGradientFill(ColourGradient(Colour(0xff3c3c3c), cap.getX(), cap.getY(), Colour(0xff111111), cap.getRight(), cap.getBottom(), false));
            g.fillEllipse(cap);
            g.setColour(Colours::white.withAlpha(0.12f));
            g.drawEllipse(cap, 0.8f);
            pointer(style == KnobStyle::Cap ? Colour(0xff0c0c0c) : Colour(0xfff4f1ea), 0.18f, 0.96f, std::max(1.5f, r * 0.11f));
            break;
        }
    }
    // specular spot
    g.setColour(Colours::white.withAlpha(0.22f));
    g.fillEllipse(Rectangle<float>(r * 0.7f, r * 0.42f).withCentre(c.translated(-r * 0.32f, -r * 0.46f)));
}

void footswitch(Graphics& g, Point<float> c, float r, bool pressed)
{
    // hex nut
    Path hex;
    for (int i = 0; i < 6; ++i)
    {
        const float t = MathConstants<float>::pi / 3.0f * (float) i + 0.5236f;
        const Point<float> pt(c.x + std::cos(t) * r * 1.25f, c.y + std::sin(t) * r * 1.25f);
        if (i == 0) hex.startNewSubPath(pt); else hex.lineTo(pt);
    }
    hex.closeSubPath();
    g.setColour(Colours::black.withAlpha(0.5f));
    g.fillPath(hex, AffineTransform::translation(0.0f, 1.5f));
    g.setGradientFill(ColourGradient(Colour(0xffe6e6e4), c.x - r, c.y - r, Colour(0xff5a5a58), c.x + r, c.y + r, false));
    g.fillPath(hex);
    g.setColour(Colours::black.withAlpha(0.5f));
    g.strokePath(hex, PathStrokeType(0.8f));
    // the chrome button (sits lower when pressed)
    const float br = r * (pressed ? 0.78f : 0.84f);
    auto b = Rectangle<float>(br * 2.0f, br * 2.0f).withCentre(c.translated(0.0f, pressed ? 0.8f : 0.0f));
    g.setGradientFill(ColourGradient(Colour(0xffffffff), b.getX(), b.getY(), Colour(0xff6f7276), b.getRight(), b.getBottom(), true));
    g.fillEllipse(b);
    g.setGradientFill(ColourGradient(Colour(0xff9da1a6), b.getCentreX(), b.getY(), Colour(0xfff9f9f9), b.getCentreX(), b.getBottom(), false));
    g.fillEllipse(b.reduced(br * 0.2f));
    g.setColour(Colours::black.withAlpha(0.45f));
    g.drawEllipse(b, 0.9f);
    g.setColour(Colours::white.withAlpha(0.7f));
    g.fillEllipse(Rectangle<float>(br * 0.6f, br * 0.35f).withCentre(b.getCentre().translated(-br * 0.25f, -br * 0.45f)));
}

void led(Graphics& g, Point<float> c, float r, bool on, Colour colour) { HardwareLookAndFeel::drawLED(g, c, r, on, colour); }

void miniToggle(Graphics& g, Rectangle<float> r, bool up)
{
    auto nut = Rectangle<float>(r.getHeight() * 0.62f, r.getHeight() * 0.62f).withCentre(r.getCentre());
    g.setGradientFill(ColourGradient(Colour(0xffe0e0de), nut.getX(), nut.getY(), Colour(0xff4f4f4d), nut.getRight(), nut.getBottom(), false));
    g.fillEllipse(nut);
    const auto c = nut.getCentre();
    const Point<float> tip(c.x, up ? r.getY() + 1.0f : r.getBottom() - 1.0f);
    g.setColour(Colours::black.withAlpha(0.45f));
    g.drawLine(c.x + 0.8f, c.y + 0.8f, tip.x + 0.8f, tip.y + 0.8f, 3.2f);
    g.setGradientFill(ColourGradient(Colour(0xffffffff), tip.x - 2.0f, tip.y, Colour(0xff7a7c80), tip.x + 2.0f, tip.y, false));
    g.drawLine(c.x, c.y, tip.x, tip.y, 2.6f);
    g.fillEllipse(Rectangle<float>(4.4f, 4.4f).withCentre(tip));
}

void miniFader(Graphics& g, Rectangle<float> t, float v, Colour inkCol)
{
    auto slot = t.withSizeKeepingCentre(3.0f, t.getHeight());
    g.setColour(Colours::black.withAlpha(0.8f));
    g.fillRoundedRectangle(slot, 1.5f);
    g.setColour(inkCol.withAlpha(0.5f));
    g.drawHorizontalLine((int) t.getCentreY(), t.getX(), t.getRight());
    const float y = t.getBottom() - jlimit(0.0f, 1.0f, v) * t.getHeight();
    auto cap = Rectangle<float>(t.getWidth(), 7.0f).withCentre({ t.getCentreX(), y });
    g.setColour(Colours::black.withAlpha(0.5f));
    g.fillRoundedRectangle(cap.translated(0.0f, 1.2f), 1.5f);
    g.setGradientFill(ColourGradient(Colour(0xfff0f0ee), cap.getX(), cap.getY(), Colour(0xff6c6e72), cap.getX(), cap.getBottom(), false));
    g.fillRoundedRectangle(cap, 1.5f);
    g.setColour(Colour(0xff111111));
    g.fillRect(cap.withSizeKeepingCentre(cap.getWidth() - 2.0f, 1.2f));
}

void treadle(Graphics& g, Rectangle<float> r, float pos)
{
    // perspective: the rocker's toe end rises as the pedal goes back (heel down = 0)
    const float lift = (1.0f - jlimit(0.0f, 1.0f, pos)) * r.getHeight() * 0.10f;
    Path t;
    const float inset = r.getWidth() * 0.06f;
    t.startNewSubPath(r.getX() + inset, r.getY() + lift);
    t.lineTo(r.getRight() - inset, r.getY() + lift);
    t.lineTo(r.getRight(), r.getBottom());
    t.lineTo(r.getX(), r.getBottom());
    t.closeSubPath();
    g.setColour(Colours::black.withAlpha(0.6f));
    g.fillPath(t, AffineTransform::translation(0.0f, 3.0f));
    g.setGradientFill(ColourGradient(Colour(0xff2c2c2c), r.getX(), r.getY(), Colour(0xff0b0b0b), r.getX(), r.getBottom(), false));
    g.fillPath(t);
    // rubber grip ribs
    {
        Graphics::ScopedSaveState ss(g);
        g.reduceClipRegion(t);
        for (float y = r.getY() + lift + 6.0f; y < r.getBottom() - 4.0f; y += 5.0f)
        {
            g.setColour(Colours::white.withAlpha(0.06f));
            g.fillRect(r.getX(), y, r.getWidth(), 1.2f);
            g.setColour(Colours::black.withAlpha(0.6f));
            g.fillRect(r.getX(), y + 1.2f, r.getWidth(), 1.0f);
        }
    }
    g.setColour(Colours::white.withAlpha(0.18f));
    g.strokePath(t, PathStrokeType(1.0f));
}

void logo(Graphics& g, Rectangle<float> r, const PedalInfo& p)
{
    const auto col = ink(p);
    String name(p.name);
    const float h = jmin(r.getHeight() * 0.62f, r.getWidth() / jmax(4.0f, (float) name.length() * 0.62f));
    GlyphArrangement ga;
    ga.addFittedText(theme::font(h, theme::Weight::BlackItalic), name, r.getX(), r.getY(), r.getWidth(), r.getHeight() * 0.7f,
                     Justification::centred, 1, 0.8f);
    Path path;
    ga.createPath(path);
    g.setColour(Colours::black.withAlpha(col.getPerceivedBrightness() > 0.5f ? 0.45f : 0.15f));
    g.fillPath(path, AffineTransform::translation(0.0f, 1.2f));
    g.setColour(col);
    g.fillPath(path);
    // small print: what it's modelled on, or the OCR mark
    const String sub = fx::pedal::isReal(p) ? String("after ") + p.basedOn : String("OCR AUDIO ORIGINAL");
    g.setFont(theme::font(8.0f, theme::Weight::Bold));
    g.setColour(col.withAlpha(0.85f));
    g.drawFittedText(sub.toUpperCase(), r.withTrimmedTop(r.getHeight() * 0.68f).toNearestInt(), Justification::centredTop, 2, 0.7f);
}

void ampHead(Graphics& g, Rectangle<float> b, const PedalInfo& p, bool selected, Colour accent)
{
    enclosure(g, b, p, selected, accent);
    auto top = b.withTrimmedBottom(4.0f).reduced(7.0f);
    // brushed gold control strip
    auto strip = top.withHeight(top.getHeight() * 0.42f);
    g.setGradientFill(ColourGradient(Colour(0xffe8d6a0), strip.getX(), strip.getY(), Colour(0xff9b8452), strip.getX(), strip.getBottom(), false));
    g.fillRoundedRectangle(strip, 3.0f);
    Random rnd(7);
    for (float y = strip.getY(); y < strip.getBottom(); y += 1.0f)
    {
        g.setColour(Colours::white.withAlpha(0.03f + rnd.nextFloat() * 0.05f));
        g.fillRect(strip.getX(), y, strip.getWidth(), 0.6f);
    }
    g.setColour(Colours::black.withAlpha(0.6f));
    g.drawRoundedRectangle(strip, 3.0f, 1.0f);
    // grille cloth
    auto grille = top.withTrimmedTop(strip.getHeight() + 6.0f).withTrimmedBottom(top.getHeight() * 0.28f);
    g.setColour(Colour(0xff3b3226));
    g.fillRoundedRectangle(grille, 3.0f);
    {
        Graphics::ScopedSaveState ss(g);
        g.reduceClipRegion(grille.toNearestInt());
        for (float x = grille.getX() - grille.getHeight(); x < grille.getRight(); x += 3.0f)
        {
            g.setColour(Colour(0xffc8b48a).withAlpha(0.22f));
            g.drawLine(x, grille.getBottom(), x + grille.getHeight(), grille.getY(), 0.8f);
        }
    }
    g.setColour(Colours::black.withAlpha(0.7f));
    g.drawRoundedRectangle(grille, 3.0f, 1.2f);
    // script logo on the grille
    auto badge = Rectangle<float>(grille.getWidth() * 0.7f, 16.0f).withCentre(grille.getCentre());
    g.setColour(Colour(0xff111111).withAlpha(0.85f));
    g.fillRoundedRectangle(badge, 3.0f);
    g.setFont(theme::font(11.0f, theme::Weight::BlackItalic));
    g.setColour(Colour(0xffe9dcc2));
    g.drawText("OCR AMP", badge, Justification::centred);
}

void cable(Graphics& g, Point<float> a, Point<float> b, Point<float> ca, Point<float> cb, Colour jacket)
{
    Path p;
    p.startNewSubPath(a);
    p.cubicTo(ca, cb, b);
    g.setColour(Colours::black.withAlpha(0.45f));
    g.strokePath(p, PathStrokeType(6.5f, PathStrokeType::curved, PathStrokeType::rounded), AffineTransform::translation(1.0f, 4.0f));
    g.setColour(jacket.darker(0.6f));
    g.strokePath(p, PathStrokeType(5.5f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour(jacket);
    g.strokePath(p, PathStrokeType(4.0f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour(Colours::white.withAlpha(0.22f));
    g.strokePath(p, PathStrokeType(1.0f, PathStrokeType::curved, PathStrokeType::rounded), AffineTransform::translation(-0.6f, -1.0f));
    // right-angle plugs
    for (auto [pt, dir] : { std::pair<Point<float>, float> { a, 1.0f }, std::pair<Point<float>, float> { b, -1.0f } })
    {
        auto plug = Rectangle<float>(12.0f, 9.0f).withCentre(pt.translated(dir * 6.0f, 0.0f));
        g.setGradientFill(ColourGradient(Colour(0xffe9e9e7), plug.getX(), plug.getY(), Colour(0xff55575a), plug.getX(), plug.getBottom(), false));
        g.fillRoundedRectangle(plug, 2.0f);
        g.setColour(Colours::black.withAlpha(0.55f));
        g.drawRoundedRectangle(plug, 2.0f, 0.8f);
    }
}

} // namespace ocrui::pedalart
