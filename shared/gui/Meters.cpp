#include "Meters.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include "Neon.h"
#include "Theme.h"

namespace ocrui
{
using namespace juce;

// ============================================================================================ LED ladder
LedMeter::LedMeter(String l, std::function<float(int)> s) : label(std::move(l)), src(std::move(s)) {}

void LedMeter::tick()
{
    bool changed = false;
    for (int c = 0; c < 2; ++c)
    {
        const float db = Decibels::gainToDecibels(src ? src(c) : 0.0f, -90.0f);
        const float nl = db > level[c] ? db : jmax(db, level[c] - 1.6f);   // ~48 dB/s fall
        if (std::abs(nl - level[c]) > 0.05f) changed = true;
        level[c] = nl;
        if (db >= peak[c]) { peak[c] = db; peakHold[c] = 45; changed = true; }
        else if (--peakHold[c] < 0) { peak[c] = jmax(-90.0f, peak[c] - 0.8f); changed = true; }
    }
    if (changed) repaint();
}

void LedMeter::paint(Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    auto title = r.removeFromTop(16.0f);
    g.setFont(theme::font(11.0f, theme::Weight::Black));
    g.setColour(theme::silkDim);
    g.drawText(label, title, Justification::centred);

    const auto glass = neon::screenBezel(g, r, 5.0f);
    auto inner = glass.reduced(4.0f, 6.0f);
    const int leds = jmax(12, (int) (inner.getHeight() / 5.0f));
    const float ledH = inner.getHeight() / (float) leds;
    const float colW = (inner.getWidth() - 4.0f) * 0.5f;
    auto toFrac = [](float db) { return jlimit(0.0f, 1.0f, (db + 60.0f) / 63.0f); };   // -60 .. +3 dBFS

    for (int c = 0; c < 2; ++c)
    {
        const float x = inner.getX() + (float) c * (colW + 4.0f);
        const int lit = roundToInt(toFrac(level[c]) * (float) leds);
        const int pk = roundToInt(toFrac(peak[c]) * (float) leds) - 1;
        for (int i = 0; i < leds; ++i)
        {
            const float frac = (float) i / (float) leds;
            const Colour col = frac > 0.952f ? theme::ledRed : (frac > 0.81f ? Colour(0xffffd23a) : theme::accent);
            const auto cell = Rectangle<float>(x, inner.getBottom() - (float) (i + 1) * ledH + 0.6f, colW, ledH - 1.2f);
            const bool on = i < lit || i == pk;
            g.setColour(on ? col : col.withAlpha(0.09f));
            g.fillRect(cell);
            if (on)
            {
                g.setColour(col.withAlpha(0.22f));
                g.fillRect(cell.expanded(1.2f, 0.6f));
            }
        }
    }
    neon::glassOverlay(g, glass, 3.0f, false);
}

// ============================================================================================ VU meter
VUMeter::VUMeter(Mode m, std::function<float()> s) : mode(m), src(std::move(s)) {}

float VUMeter::valueToAngle(float v) const
{
    // sweep -41 deg (left) .. +41 deg (right)
    const float a0 = -0.72f, a1 = 0.72f;
    float t;
    if (mode == Mode::GainReduction) t = 1.0f - std::sqrt(jlimit(0.0f, 1.0f, v / 20.0f));   // 0 dB GR = right end, spread like a real GR scale
    else
    {
        // VU scale is not linear: -20..0 occupies ~72% of the arc, 0..+3 the rest
        const float vu = jlimit(-20.0f, 3.0f, v);
        t = vu <= 0.0f ? 0.72f * std::pow(Decibels::decibelsToGain(vu), 0.9f) : 0.72f + 0.28f * vu / 3.0f;
        t = jlimit(0.0f, 1.0f, t);
    }
    return a0 + t * (a1 - a0);
}

void VUMeter::tick()
{
    float target;
    if (mode == Mode::GainReduction) target = src ? src() : 0.0f;
    else
    {
        // ~300 ms VU integration of the peak signal; 0 VU = -18 dBFS
        const float pk = src ? src() : 0.0f;
        ballisticIn += (pk - ballisticIn) * 0.32f;
        target = Decibels::gainToDecibels(ballisticIn * 0.707f, -40.0f) + 18.0f;
    }
    // needle as a damped spring (slight overshoot like a real movement)
    const float goal = valueToAngle(target);
    const float accel = (goal - needle) * 0.55f - vel * 0.55f;
    vel += accel;
    const float prev = needle;
    needle += vel;
    if (std::abs(needle - prev) > 0.0005f) repaint();
}

void VUMeter::renderFace(float scale)
{
    const auto b = getLocalBounds().toFloat();
    face = Image(Image::ARGB, jmax(1, roundToInt(b.getWidth() * scale)), jmax(1, roundToInt(b.getHeight() * scale)), true, SoftwareImageType());
    Graphics g(face);
    g.addTransform(AffineTransform::scale(scale));

    // chrome bezel
    g.setGradientFill(ColourGradient(Colour(0xff8c8a88), b.getX(), b.getY(), Colour(0xff1c1b1a), b.getX(), b.getBottom(), false));
    g.fillRoundedRectangle(b, 7.0f);
    g.setGradientFill(ColourGradient(Colour(0xff2a2928), b.getX(), b.getY(), Colour(0xff6b6966), b.getX(), b.getBottom(), false));
    g.fillRoundedRectangle(b.reduced(2.0f), 6.0f);
    auto dial = b.reduced(6.0f);

    // cream scale plate with warm backlight from the bottom centre, tinted by the accent
    g.setColour(theme::vuFace.darker(0.25f));
    g.fillRoundedRectangle(dial, 4.0f);
    {
        ColourGradient light(theme::vuFace.interpolatedWith(theme::accentHot, 0.25f), dial.getCentreX(), dial.getBottom(),
                             theme::vuFace.darker(0.55f), dial.getX(), dial.getY(), true);
        g.setGradientFill(light);
        g.fillRoundedRectangle(dial, 4.0f);
    }

    const Point<float> pivot(dial.getCentreX(), dial.getBottom() + dial.getHeight() * 0.45f);
    const float R = dial.getHeight() * 1.3f;
    const Colour ink(0xff1a1612), red(0xffc22a1a);

    // arc + ticks
    auto arcAt = [&](float rr, float a) { return pivot.getPointOnCircumference(rr, a); };
    Path arc;
    arc.addCentredArc(pivot.x, pivot.y, R * 0.80f, R * 0.80f, 0.0f, valueToAngle(mode == Mode::GainReduction ? 20.0f : -20.0f),
                      valueToAngle(mode == Mode::GainReduction ? 0.0f : 3.0f), true);
    g.setColour(ink);
    g.strokePath(arc, PathStrokeType(1.3f));
    if (mode == Mode::Level)
    {
        Path redArc;
        redArc.addCentredArc(pivot.x, pivot.y, R * 0.80f, R * 0.80f, 0.0f, valueToAngle(0.0f), valueToAngle(3.0f), true);
        g.setColour(red);
        g.strokePath(redArc, PathStrokeType(4.0f));
    }
    g.setFont(theme::font(jmax(8.0f, dial.getHeight() * 0.10f), theme::Weight::Bold));
    std::vector<std::pair<float, String>> marks;
    if (mode == Mode::GainReduction) marks = { { 20.0f, "20" }, { 15.0f, "15" }, { 10.0f, "10" }, { 7.0f, "7" }, { 5.0f, "5" }, { 3.0f, "3" }, { 2.0f, "2" }, { 1.0f, "1" }, { 0.0f, "0" } };
    else marks = { { -20.0f, "20" }, { -10.0f, "10" }, { -7.0f, "7" }, { -5.0f, "5" }, { -3.0f, "3" }, { -2.0f, "2" }, { -1.0f, "1" }, { 0.0f, "0" }, { 1.0f, "1" }, { 2.0f, "2" }, { 3.0f, "3" } };
    for (auto& [v, txt] : marks)
    {
        const float a = valueToAngle(v);
        const bool hot = mode == Mode::Level && v > 0.0f;
        g.setColour(hot ? red : ink);
        g.drawLine(Line<float>(arcAt(R * 0.80f, a), arcAt(R * 0.88f, a)), 1.4f);
        const auto tp = arcAt(R * 0.95f, a);
        g.drawText(txt, Rectangle<float>(28.0f, 14.0f).withCentre(tp), Justification::centred);
    }
    g.setColour(ink);
    g.setFont(theme::font(jmax(9.0f, dial.getHeight() * 0.14f), theme::Weight::Black));
    g.drawText(mode == Mode::GainReduction ? "GAIN REDUCTION" : "VU", dial.withTrimmedTop(dial.getHeight() * 0.52f).withHeight(dial.getHeight() * 0.16f), Justification::centred);
    g.setFont(theme::font(jmax(7.0f, dial.getHeight() * 0.075f), theme::Weight::Bold));
    g.setColour(ink.withAlpha(0.55f));
    g.drawText("OCR AUDIO", dial.withTrimmedTop(dial.getHeight() * 0.70f).withHeight(dial.getHeight() * 0.12f), Justification::centred);
}

void VUMeter::paint(Graphics& g)
{
    const float scale = jlimit(0.5f, 4.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    if (! face.isValid() || face.getWidth() != roundToInt((float) getWidth() * scale)) renderFace(scale);
    const auto b = getLocalBounds().toFloat();
    g.drawImage(face, b);
    auto dial = b.reduced(6.0f);

    Graphics::ScopedSaveState ss(g);
    g.reduceClipRegion(dial.toNearestInt());
    const Point<float> pivot(dial.getCentreX(), dial.getBottom() + dial.getHeight() * 0.45f);
    const float R = dial.getHeight() * 1.3f;
    const auto tip = pivot.getPointOnCircumference(R * 0.9f, needle);
    // needle shadow then needle
    g.setColour(Colours::black.withAlpha(0.25f));
    g.drawLine(Line<float>(pivot.translated(2.5f, 1.5f), tip.translated(2.5f, 1.5f)), 1.6f);
    g.setColour(Colour(0xff151210));
    g.drawLine(Line<float>(pivot, tip), 1.4f);
    // pivot housing
    g.setGradientFill(ColourGradient(Colour(0xff3a3836), pivot.x, pivot.y - 30, Colour(0xff050505), pivot.x, pivot.y, false));
    g.fillEllipse(Rectangle<float>(dial.getHeight() * 1.1f, dial.getHeight() * 1.1f).withCentre(pivot));

    // curved glass: sheen and inner shadow
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.16f), dial.getX(), dial.getY(), Colours::white.withAlpha(0.0f),
                                     dial.getX(), dial.getY() + dial.getHeight() * 0.45f, false));
    g.fillRect(dial.withHeight(dial.getHeight() * 0.45f));
    g.setGradientFill(ColourGradient(Colours::black.withAlpha(0.45f), dial.getX(), dial.getY(), Colours::transparentBlack, dial.getX(), dial.getY() + 8.0f, false));
    g.fillRect(dial.withHeight(8.0f));
}

// ============================================================================================ goniometer
Goniometer::Goniometer(std::function<int(float*, float*, int)> f, std::function<float()> c)
    : fill(std::move(f)), corr(std::move(c))
{
    l.resize(2048);
    r.resize(2048);
}

void Goniometer::tick()
{
    count = fill ? fill(l.data(), r.data(), (int) l.size()) : 0;
    const float c = corr ? corr() : 1.0f;
    corrShown += (c - corrShown) * 0.25f;
    repaint();
}

void Goniometer::paint(Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    auto corrArea = b.removeFromBottom(22.0f);
    const auto glass = neon::screenBezel(g, b, 6.0f);
    const auto c = glass.getCentre();
    const float rad = jmin(glass.getWidth(), glass.getHeight()) * 0.46f;

    // graticule: L/R diagonals, M vertical, circle
    g.setColour(theme::accent.withAlpha(0.13f));
    g.drawEllipse(Rectangle<float>(rad * 2, rad * 2).withCentre(c), 1.0f);
    g.drawLine(c.x, c.y - rad, c.x, c.y + rad, 1.0f);
    g.drawLine(c.x - rad, c.y, c.x + rad, c.y, 1.0f);
    g.setColour(theme::accent.withAlpha(0.08f));
    g.drawLine(c.x - rad * 0.707f, c.y - rad * 0.707f, c.x + rad * 0.707f, c.y + rad * 0.707f, 1.0f);
    g.drawLine(c.x + rad * 0.707f, c.y - rad * 0.707f, c.x - rad * 0.707f, c.y + rad * 0.707f, 1.0f);
    g.setFont(theme::font(10.0f, theme::Weight::Bold));
    g.setColour(theme::silkDim);
    g.drawText("M", Rectangle<float>(20, 12).withCentre({ c.x, c.y - rad - 2.0f }).translated(0, 8), Justification::centred);
    g.drawText("L", Rectangle<float>(16, 12).withCentre(c.translated(-rad * 0.72f, -rad * 0.72f)), Justification::centred);
    g.drawText("R", Rectangle<float>(16, 12).withCentre(c.translated(rad * 0.72f, -rad * 0.72f)), Justification::centred);

    // phosphor dots (auto-gain so quiet material still fills the scope)
    float pk = 1.0e-4f;
    for (int i = 0; i < count; ++i) pk = jmax(pk, std::abs(l[(size_t) i]), std::abs(r[(size_t) i]));
    const float gain = rad * 0.9f / jmax(0.05f, pk);
    RectangleList<float> dots;
    for (int i = 0; i < count; ++i)
    {
        const float m = (l[(size_t) i] + r[(size_t) i]) * 0.7071f, s = (l[(size_t) i] - r[(size_t) i]) * 0.7071f;
        const Point<float> p(c.x - s * gain, c.y - m * gain);
        if (glass.contains(p)) dots.addWithoutMerging(Rectangle<float>(1.4f, 1.4f).withCentre(p));
    }
    g.setColour(theme::accentGlow.withAlpha(0.18f));
    for (auto& d : dots) g.fillRect(d.expanded(1.4f));
    g.setColour(theme::accent.interpolatedWith(Colours::white, 0.25f).withAlpha(0.85f));
    g.fillRectList(dots);
    neon::glassOverlay(g, glass, 4.0f, true);

    // correlation bar
    auto bar = corrArea.reduced(10.0f, 6.0f);
    g.setColour(Colours::black);
    g.fillRoundedRectangle(bar, 3.0f);
    const float x0 = bar.getCentreX(), xv = bar.getCentreX() + corrShown * bar.getWidth() * 0.5f;
    g.setColour(corrShown < 0.0f ? theme::ledRed : theme::accent);
    g.fillRoundedRectangle(Rectangle<float>(jmin(x0, xv), bar.getY() + 1, std::abs(xv - x0), bar.getHeight() - 2), 2.0f);
    g.setColour(theme::silkDim);
    g.setFont(theme::font(9.5f, theme::Weight::Bold));
    g.drawText("-1", corrArea.withWidth(12).translated(-1, 0), Justification::centred);
    g.drawText("+1", corrArea.withTrimmedLeft(corrArea.getWidth() - 12), Justification::centred);
}
}
