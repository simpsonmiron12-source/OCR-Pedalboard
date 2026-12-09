#include "ArtScreen.h"
#include "Neon.h"
#include "FFT.h"

using namespace juce;

namespace ocrui {
namespace
{
constexpr float kPi = MathConstants<float>::pi, k2Pi = MathConstants<float>::twoPi;
Colour acc() { return theme::accent; }
Colour grid() { return theme::accent.withAlpha(0.12f); }
float toDb(float g, float floorDb = -100.0f) { return g > 0.0f ? jmax(floorDb, 20.0f * std::log10(g)) : floorDb; }
float toGain(float db) { return std::pow(10.0f, db * 0.05f); }

void label(Graphics& g, const String& t, Rectangle<float> r, float size, Justification j, float alpha = 0.85f)
{
    g.setFont(theme::font(size, theme::Weight::Bold));
    g.setColour(theme::accent.withAlpha(alpha));
    g.drawText(t, r, j);
}
} // namespace

ArtScreen::ArtScreen(theme::Art a, Source s) : art(a), src(std::move(s))
{
    setOpaque(false);
    buf.assign(2048, 0.0f);
    mag.assign(512, 0.0f);
    lastTime = Time::getMillisecondCounterHiRes();
    startTimerHz(30);
}

float ArtScreen::p(const char* id, float fallback) const
{
    const float v = src.param ? src.param(id) : std::numeric_limits<float>::quiet_NaN();
    return std::isfinite(v) ? v : fallback;
}

void ArtScreen::timerCallback()
{
    const double now = Time::getMillisecondCounterHiRes();
    const double dt = jlimit(0.0, 0.2, (now - lastTime) * 0.001);
    lastTime = now;
    const float lv = src.level ? src.level() : 0.0f;
    levelSm = jmax(lv, levelSm * 0.88f);
    freeBeat += dt * (src.bpm ? src.bpm() : 120.0) / 60.0;
    // spinning things: reels / records / rotors
    double rps = 0.5;
    if (art == theme::Art::Turntable)
    {
        static const double rpm[] { 33.3, 45.0, 78.0 };
        const double base = rpm[jlimit(0, 2, (int) p("rpm", 0))] / 60.0;
        const float sp = p("speed", -1.0f);               // Half Time: 1/2, 1/3, 1/4 of normal speed
        rps = sp >= 0.0f ? base / (sp + 2.0) * 1.0 : base;
    }
    else if (art == theme::Art::TapeReels)
    {
        rps = 0.35 * (src.meter && std::isfinite(p("stop", NAN)) ? jlimit(0.0f, 1.0f, src.meter()) : 1.0f);
    }
    else if (art == theme::Art::Rotor)
    {
        const bool fast = p("fast", 0) > 0.5f;
        const double target = fast ? p("fastrate", 6.7f) : p("slowrate", 0.8f);
        const double inertia = 0.2 + p("accel", 50) * 0.03;
        rotorHz += (target * 1.05 - rotorHz) * jmin(1.0, dt / (inertia * 0.35));
        drumHz += (target * 0.9 - drumHz) * jmin(1.0, dt / (inertia * 1.4));
        spin2 += drumHz * dt;
        rps = rotorHz;
    }
    spin += rps * dt;
    repaint();
}

void ArtScreen::paint(Graphics& g)
{
    auto glass = neon::screenBezel(g, getLocalBounds().toFloat(), 6.0f);
    g.saveState();
    g.reduceClipRegion(glass.toNearestInt());
    auto r = glass.reduced(10.0f, 8.0f);
    auto foot = r.removeFromBottom(18.0f);
    switch (art)
    {
        case theme::Art::TapeReels:     tapeReels(g, r); break;
        case theme::Art::Turntable:     turntable(g, r); break;
        case theme::Art::Rotor:         rotor(g, r); break;
        case theme::Art::StepGrid:      stepGrid(g, r); break;
        case theme::Art::TransferCurve: transfer(g, r); break;
        case theme::Art::Scope:         scopeView(g, r); break;
        case theme::Art::Spectrum:      spectrum(g, r); break;
        case theme::Art::EchoTaps:      echoTaps(g, r); break;
        case theme::Art::DecayTail:     decayTail(g, r, false); break;
        case theme::Art::ReverseTail:   decayTail(g, r, true); break;
        case theme::Art::LfoWave:       lfoWave(g, r); break;
        case theme::Art::Keyboard:      keyboard(g, r); break;
        case theme::Art::Tubes:         tubes(g, r); break;
        case theme::Art::None:          break;
    }
    // footer: the product name, and what the last touched control reads
    label(g, title.toUpperCase(), foot, 12.0f, Justification::centredLeft, 0.6f);
    if (hint.isNotEmpty()) neon::glowText(g, hint, foot, theme::font(13.0f, theme::Weight::Bold), acc(), Justification::centredRight, 4.0f, 0.6f);
    g.restoreState();
    neon::glassOverlay(g, glass, 4.0f, true);
}

// ------------------------------------------------------------------------------------------------ tape
void ArtScreen::tapeReels(Graphics& g, Rectangle<float> r)
{
    const float rad = jmin(r.getHeight() * 0.47f, r.getWidth() * 0.2f);
    const Point<float> a(r.getX() + r.getWidth() * 0.25f, r.getCentreY() - 4.0f), b(r.getX() + r.getWidth() * 0.75f, r.getCentreY() - 4.0f);
    const float frac = (float) std::fmod(spin * 0.02, 1.0);           // the tape slowly moves from one reel to the other
    const float packA = rad * (0.55f + 0.35f * (1.0f - frac)), packB = rad * (0.55f + 0.35f * frac);
    // tape path over the heads
    const Point<float> head(r.getCentreX(), r.getBottom() - 6.0f);
    Path tape;
    tape.startNewSubPath(a.translated(-packA * 0.2f, packA));
    tape.lineTo(head.translated(-r.getWidth() * 0.12f, 0));
    tape.lineTo(head.translated(r.getWidth() * 0.12f, 0));
    tape.lineTo(b.translated(packB * 0.2f, packB));
    g.setColour(Colour(0xff3a2a1c));
    g.strokePath(tape, PathStrokeType(2.4f));
    for (int h = -1; h <= 1; ++h)
    {
        auto hb = Rectangle<float>(14.0f, 10.0f).withCentre(head.translated(h * 26.0f, 3.0f));
        g.setColour(Colour(0xff8f8f95));
        g.fillRoundedRectangle(hb, 2.0f);
        g.setColour(acc().withAlpha(h == 0 ? 0.9f : 0.4f));
        g.fillRect(hb.withHeight(2.0f));
    }
    auto reel = [&](Point<float> c, float pack, double ang) {
        g.setColour(Colour(0xff2b1d12));
        g.fillEllipse(Rectangle<float>(pack * 2, pack * 2).withCentre(c));            // wound tape
        g.setColour(Colours::black.withAlpha(0.4f));
        for (float rr = pack * 0.45f; rr < pack; rr += 2.2f) g.drawEllipse(Rectangle<float>(rr * 2, rr * 2).withCentre(c), 0.4f);
        // metal flange with three windows
        Path flange;
        flange.addEllipse(Rectangle<float>(rad * 2, rad * 2).withCentre(c));
        for (int k = 0; k < 3; ++k)
        {
            Path win;
            win.addPieSegment(Rectangle<float>(rad * 1.7f, rad * 1.7f).withCentre(c), (float) ang + k * k2Pi / 3 + 0.25f, (float) ang + k * k2Pi / 3 + 1.55f, 0.32f);
            flange.addPath(win);
        }
        flange.setUsingNonZeroWinding(false);
        g.setGradientFill(ColourGradient(Colour(0xffd6d6da), c.x - rad, c.y - rad, Colour(0xff55555a), c.x + rad, c.y + rad, false));
        g.setOpacity(0.92f);
        g.fillPath(flange);
        g.setOpacity(1.0f);
        g.setColour(Colour(0xff1a1a1c));
        g.fillEllipse(Rectangle<float>(rad * 0.3f, rad * 0.3f).withCentre(c));
        g.setColour(acc());
        g.fillEllipse(Rectangle<float>(rad * 0.12f, rad * 0.12f).withCentre(c));
    };
    reel(a, packA, spin * k2Pi);
    reel(b, packB, spin * k2Pi * 1.1);
    // VU glow under the heads
    g.setColour(acc().withAlpha(0.15f + 0.5f * jmin(1.0f, levelSm)));
    g.fillEllipse(Rectangle<float>(40.0f, 8.0f).withCentre(head.translated(0, -10.0f)));
}

void ArtScreen::turntable(Graphics& g, Rectangle<float> r)
{
    const float rad = jmin(r.getHeight() * 0.5f, r.getWidth() * 0.28f);
    const Point<float> c(r.getX() + r.getWidth() * 0.4f, r.getCentreY());
    g.setColour(Colour(0xff0a0a0b));
    g.fillEllipse(Rectangle<float>(rad * 2, rad * 2).withCentre(c));
    for (float rr = rad * 0.38f; rr < rad * 0.97f; rr += 1.6f)
    {
        g.setColour(Colours::white.withAlpha(0.03f + 0.03f * std::sin(rr * 1.7f)));
        g.drawEllipse(Rectangle<float>(rr * 2, rr * 2).withCentre(c), 0.6f);
    }
    // light streaks that stay put while the record spins under them
    Path sheen;
    sheen.addPieSegment(Rectangle<float>(rad * 2, rad * 2).withCentre(c), -0.9f, -0.5f, 0.38f);
    sheen.addPieSegment(Rectangle<float>(rad * 2, rad * 2).withCentre(c), 2.2f, 2.6f, 0.38f);
    g.setColour(Colours::white.withAlpha(0.06f));
    g.fillPath(sheen);
    // label (turns)
    const float ang = (float) (spin * k2Pi);
    g.setColour(acc().withMultipliedBrightness(0.8f));
    g.fillEllipse(Rectangle<float>(rad * 0.72f, rad * 0.72f).withCentre(c));
    g.setColour(Colours::black.withAlpha(0.8f));
    g.setFont(theme::font(rad * 0.13f, theme::Weight::Black));
    for (int k = 0; k < 2; ++k)
    {
        Graphics::ScopedSaveState ss(g);
        g.addTransform(AffineTransform::rotation(ang + k * kPi, c.x, c.y));
        g.drawText("OCR AUDIO", Rectangle<float>(rad * 0.6f, rad * 0.16f).withCentre(c.translated(0, -rad * 0.17f)), Justification::centred);
    }
    g.setColour(Colours::white.withAlpha(0.8f));
    g.fillEllipse(Rectangle<float>(5, 5).withCentre(c));
    // tonearm resting in the groove
    const Point<float> pivot(r.getRight() - r.getWidth() * 0.14f, r.getY() + 10.0f);
    const auto needle = c.getPointOnCircumference(rad * 0.78f, 1.1f);
    g.setColour(Colour(0xffb5b5ba));
    g.drawLine(Line<float>(pivot, needle), 3.0f);
    g.fillRoundedRectangle(Rectangle<float>(16, 9).withCentre(needle), 2.0f);
    g.setColour(Colour(0xff2a2a2d));
    g.fillEllipse(Rectangle<float>(18, 18).withCentre(pivot));
    // speed readout
    static const char* rpm[] { "33", "45", "78" };
    const float sp = p("speed", -1.0f);
    const String spd = sp >= 0.0f ? String(sp < 0.5f ? "1/2" : (sp < 1.5f ? "1/3" : "1/4")) + " SPEED" : String(rpm[jlimit(0, 2, (int) p("rpm", 0))]) + " RPM";
    neon::glowText(g, spd, r.withTrimmedLeft(r.getWidth() * 0.7f).withHeight(26.0f).translated(0, r.getHeight() * 0.62f),
                   theme::font(18.0f, theme::Weight::Black), acc(), Justification::centred, 5.0f, 0.7f);
}

void ArtScreen::rotor(Graphics& g, Rectangle<float> r)
{
    const float rad = jmin(r.getHeight() * 0.48f, r.getWidth() * 0.22f);
    const Point<float> c = r.getCentre();
    // cabinet floor + louvres
    g.setColour(Colour(0xff1b120b));
    g.fillRoundedRectangle(Rectangle<float>(rad * 3.2f, rad * 2.1f).withCentre(c), 8.0f);
    g.setColour(Colours::black.withAlpha(0.5f));
    for (float x = c.x - rad * 1.5f; x < c.x + rad * 1.5f; x += 9.0f) g.drawVerticalLine((int) x, c.y - rad, c.y + rad);
    // drum (rotating scoop)
    Path drum;
    drum.addPieSegment(Rectangle<float>(rad * 1.9f, rad * 1.9f).withCentre(c), (float) (spin2 * k2Pi), (float) (spin2 * k2Pi) + 2.2f, 0.2f);
    g.setColour(Colour(0xff4a3826));
    g.fillPath(drum);
    // horn: two bells, one real, one dummy
    const float a = (float) (spin * k2Pi);
    const auto tipA = c.getPointOnCircumference(rad * 1.05f, a), tipB = c.getPointOnCircumference(rad * 1.05f, a + kPi);
    g.setColour(Colour(0xff151515));
    g.drawLine(Line<float>(tipA, tipB), 10.0f);
    for (auto tip : { tipA, tipB })
    {
        g.setColour(Colour(0xff222222));
        g.fillEllipse(Rectangle<float>(22, 22).withCentre(tip));
    }
    neon::glowStroke(g, [&] { Path pth; pth.addEllipse(Rectangle<float>(22, 22).withCentre(tipA)); return pth; }(), acc(), 2.0f, 0.9f);
    g.setColour(Colour(0xff8a8a8e));
    g.fillEllipse(Rectangle<float>(16, 16).withCentre(c));
    const bool fast = p("fast", 0) > 0.5f;
    neon::glowText(g, fast ? "FAST" : "SLOW", r.removeFromTop(22.0f), theme::font(16.0f, theme::Weight::Black), acc(), Justification::centredRight, 5.0f, 0.7f);
    label(g, String(rotorHz, 1) + " Hz", r.removeFromTop(16.0f), 12.0f, Justification::centredRight);
}

// ------------------------------------------------------------------------------------------------ rhythm
void ArtScreen::stepGrid(Graphics& g, Rectangle<float> r)
{
    const double beat = src.beat ? src.beat() : freeBeat;
    // cycle length: Beat Shaper "length" (1/2, 1, 2 bars) or Stutter "interval"
    double cycle = 4.0;
    if (std::isfinite(p("length", NAN))) { static const double l[] { 2.0, 4.0, 8.0 }; cycle = l[jlimit(0, 2, (int) p("length", 1))]; }
    if (std::isfinite(p("interval", NAN))) { static const double l[] { 1.0, 2.0, 4.0, 8.0, 16.0 }; cycle = l[jlimit(0, 4, (int) p("interval", 2))]; }
    double ph = beat / cycle; ph -= std::floor(ph);
    const int steps = 16;
    const int cur = jlimit(0, steps - 1, (int) (ph * steps));
    const float gap = 4.0f, w = (r.getWidth() - gap * (steps - 1)) / steps;
    const float off = p("offset", -1.0f), gate = p("gate", 0.0f);
    for (int i = 0; i < steps; ++i)
    {
        auto cell = Rectangle<float>(r.getX() + i * (w + gap), r.getY() + 18.0f, w, r.getHeight() - 22.0f);
        float h = 1.0f;
        char key[8];
        std::snprintf(key, sizeof key, "s%d", i + 1);
        if (std::isfinite(p(key, NAN))) h = p(key, 100) * 0.01f;            // Beat Shaper step faders
        bool lit = true;
        if (off >= 0.0f) lit = i >= (int) off && i < (int) (off + gate);    // Stutter: the repeat window
        g.setColour(Colours::white.withAlpha(0.05f));
        g.fillRoundedRectangle(cell, 3.0f);
        auto bar = cell.withTrimmedTop(cell.getHeight() * (1.0f - h));
        g.setColour(acc().withAlpha(lit ? (i == cur ? 0.95f : 0.45f) : 0.12f));
        g.fillRoundedRectangle(bar, 3.0f);
        if (i == cur) neon::glowStroke(g, [&] { Path pth; pth.addRoundedRectangle(cell, 3.0f); return pth; }(), acc(), 1.4f, 1.0f);
        if (i % 4 == 0) label(g, String(i / 4 + 1), Rectangle<float>(cell.getX(), r.getY(), w * 2, 16.0f), 11.0f, Justification::centredLeft, 0.6f);
    }
}

// ------------------------------------------------------------------------------------------------ dynamics / drive
void ArtScreen::transfer(Graphics& g, Rectangle<float> r)
{
    auto plot = r.withSizeKeepingCentre(jmin(r.getWidth(), r.getHeight() * 1.6f), r.getHeight());
    g.setColour(grid());
    for (int k = 0; k <= 6; ++k)
    {
        const float x = plot.getX() + plot.getWidth() * k / 6.0f, y = plot.getY() + plot.getHeight() * k / 6.0f;
        g.drawVerticalLine((int) x, plot.getY(), plot.getBottom());
        g.drawHorizontalLine((int) y, plot.getX(), plot.getRight());
    }
    g.setColour(acc().withAlpha(0.2f));
    g.drawLine(plot.getX(), plot.getBottom(), plot.getRight(), plot.getY(), 1.0f);
    // the curve, from whatever controls this unit has
    const float th = p("thresh", p("ceiling", -18.0f));
    float ratio = p("ratio", 4.0f);
    if (std::isfinite(p("ratio", NAN)) && p("ratio", 0) < 5.0f && ! std::isfinite(p("knee", NAN)))
    { static const float rr[] { 4, 8, 12, 20, 30 }; ratio = rr[jlimit(0, 4, (int) p("ratio", 0))]; }   // stepped ratio switches
    const float knee = p("knee", 6.0f);
    const float drive = p("drive", p("input", NAN));
    const bool isGate = std::isfinite(p("range", NAN)) && std::isfinite(p("hyst", NAN));
    const bool isDrive = ! std::isfinite(p("thresh", NAN)) && ! std::isfinite(p("ceiling", NAN)) && std::isfinite(drive);
    auto curve = [&](float inDb) -> float {
        if (isGate) return inDb < th ? inDb + p("range", -60.0f) * 0.5f : inDb;
        if (isDrive) { const float x = toGain(inDb) * (1.0f + drive * 0.05f); return toDb(std::tanh(x)); }
        const float over = inDb - th;
        if (over <= -knee * 0.5f) return inDb;
        if (over < knee * 0.5f) return inDb + (1.0f / ratio - 1.0f) * (over + knee * 0.5f) * (over + knee * 0.5f) / (2.0f * jmax(0.1f, knee));
        return th + over / ratio;
    };
    Path pth;
    for (int i = 0; i <= 120; ++i)
    {
        const float inDb = -60.0f + 60.0f * i / 120.0f;
        const float outDb = jlimit(-60.0f, 0.0f, curve(inDb));
        const Point<float> pt(plot.getX() + plot.getWidth() * i / 120.0f, plot.getBottom() - plot.getHeight() * (outDb + 60.0f) / 60.0f);
        if (i == 0) pth.startNewSubPath(pt); else pth.lineTo(pt);
    }
    neon::glowStroke(g, pth, acc(), 2.2f, 1.0f);
    // the ball rides the curve at the current level
    const float inDb = jlimit(-60.0f, 0.0f, toDb(levelSm, -60.0f));
    const float outDb = jlimit(-60.0f, 0.0f, curve(inDb));
    const Point<float> ball(plot.getX() + plot.getWidth() * (inDb + 60.0f) / 60.0f, plot.getBottom() - plot.getHeight() * (outDb + 60.0f) / 60.0f);
    g.setColour(theme::accentHot);
    g.fillEllipse(Rectangle<float>(9, 9).withCentre(ball));
    label(g, "IN", plot.removeFromBottom(14.0f), 10.0f, Justification::centredRight, 0.5f);
}

void ArtScreen::scopeView(Graphics& g, Rectangle<float> r)
{
    const int n = src.scope ? src.scope(buf.data(), 1024) : 0;
    g.setColour(grid());
    for (int k = 1; k < 8; ++k) g.drawVerticalLine((int) (r.getX() + r.getWidth() * k / 8.0f), r.getY(), r.getBottom());
    g.drawHorizontalLine((int) r.getCentreY(), r.getX(), r.getRight());
    if (n < 512) { label(g, "WAITING FOR AUDIO", r, 13.0f, Justification::centred, 0.4f); return; }
    int start = 0;                                     // trigger on a rising zero crossing
    for (int i = 1; i < n - 512; ++i) if (buf[(size_t) i - 1] <= 0.0f && buf[(size_t) i] > 0.0f) { start = i; break; }
    float pk = 0.05f;
    for (int i = 0; i < 512; ++i) pk = jmax(pk, std::abs(buf[(size_t) (start + i)]));
    Path pth;
    for (int i = 0; i < 512; ++i)
    {
        const float x = r.getX() + r.getWidth() * i / 511.0f;
        const float y = r.getCentreY() - buf[(size_t) (start + i)] / pk * r.getHeight() * 0.45f;
        if (i == 0) pth.startNewSubPath(x, y); else pth.lineTo(x, y);
    }
    neon::glowStroke(g, pth, acc(), 1.6f, 1.0f);
}

void ArtScreen::spectrum(Graphics& g, Rectangle<float> r)
{
    static fx::FFT fft(10);
    std::vector<fx::cfloat> X(1024);
    const int n = src.scope ? src.scope(buf.data(), 1024) : 0;
    for (int i = 0; i < 1024; ++i)
        X[(size_t) i] = fx::cfloat(i < n ? buf[(size_t) i] * (0.5f - 0.5f * std::cos(k2Pi * i / 1023.0f)) : 0.0f, 0.0f);
    fft.transform(X.data(), false);
    const double fs = src.sampleRate ? src.sampleRate() : 48000.0;
    const int bars = 48;
    const float gap = 2.0f, w = (r.getWidth() - gap * (bars - 1)) / bars;
    for (int b = 0; b < bars; ++b)
    {
        const double f0 = 30.0 * std::pow(18000.0 / 30.0, (double) b / bars), f1 = 30.0 * std::pow(18000.0 / 30.0, (double) (b + 1) / bars);
        const int k0 = jlimit(1, 511, (int) (f0 / fs * 1024)), k1 = jlimit(k0 + 1, 512, (int) (f1 / fs * 1024) + 1);
        float m = 0.0f;
        for (int k = k0; k < k1; ++k) m = jmax(m, std::abs(X[(size_t) k]));
        const float db = jlimit(-72.0f, 0.0f, toDb(m / 256.0f, -72.0f) + 3.0f * std::log2((float) b + 1.0f));
        mag[(size_t) b] = jmax((db + 72.0f) / 72.0f, mag[(size_t) b] * 0.86f);
        auto bar = Rectangle<float>(r.getX() + b * (w + gap), r.getY(), w, r.getHeight());
        g.setColour(Colours::white.withAlpha(0.04f));
        g.fillRect(bar);
        const float h = bar.getHeight() * mag[(size_t) b];
        g.setGradientFill(ColourGradient(theme::accentHot, 0, bar.getBottom() - h, acc().withAlpha(0.5f), 0, bar.getBottom(), false));
        g.fillRect(bar.withTop(bar.getBottom() - h));
    }
    // the focus band of this unit (exciter / bass / tamer / de-esser ranges)
    const float lo = p("low", p("freq", NAN)), hi = p("high", NAN);
    if (std::isfinite(lo))
    {
        auto xOf = [&](float f) { return r.getX() + r.getWidth() * (float) (std::log(f / 30.0) / std::log(18000.0 / 30.0)); };
        const float x0 = xOf(jlimit(30.0f, 18000.0f, lo)), x1 = std::isfinite(hi) ? xOf(jlimit(30.0f, 18000.0f, hi)) : r.getRight();
        g.setColour(acc().withAlpha(0.10f));
        g.fillRect(Rectangle<float>(x0, r.getY(), x1 - x0, r.getHeight()));
        g.setColour(acc().withAlpha(0.6f));
        g.drawVerticalLine((int) x0, r.getY(), r.getBottom());
    }
}

// ------------------------------------------------------------------------------------------------ time
void ArtScreen::echoTaps(Graphics& g, Rectangle<float> r)
{
    static const double divBeats[] { 0.125, 1.0 / 6, 0.25, 0.375, 1.0 / 3, 0.5, 0.75, 2.0 / 3, 1.0, 1.5, 4.0 / 3, 2.0, 3.0, 4.0, 8.0 };
    const double bpm = src.bpm ? src.bpm() : 120.0;
    const bool sync = p("sync", 1.0f) > 0.5f && std::isfinite(p("division", NAN));
    const double sec = sync ? divBeats[jlimit(0, 14, (int) p("division", 8))] * 60.0 / bpm : p("time", p("rate", 375.0f)) * 0.001;
    const float fb = jlimit(0.0f, 0.98f, p("feedback", p("intensity", 40.0f)) * 0.01f);
    const double span = jmax(1.0, sec * 9.0);
    g.setColour(grid());
    for (int k = 0; k <= 8; ++k) g.drawVerticalLine((int) (r.getX() + r.getWidth() * k / 8.0f), r.getY(), r.getBottom());
    auto tapAt = [&](double t, float amp, float pan) {
        const float x = r.getX() + r.getWidth() * (float) (t / span);
        const float h = r.getHeight() * 0.9f * amp;
        const float yOff = pan * r.getHeight() * 0.08f;
        g.setColour(acc().withAlpha(0.25f + 0.6f * amp));
        g.fillRoundedRectangle(Rectangle<float>(x - 2.5f, r.getBottom() - h + yOff, 5.0f, h), 2.0f);
        g.setColour(theme::accentHot.withAlpha(amp));
        g.fillEllipse(Rectangle<float>(7, 7).withCentre({ x, r.getBottom() - h + yOff }));
    };
    tapAt(0.0, 1.0f, 0.0f);
    if (std::isfinite(p("t1pos", NAN)))                 // multi-tap: show the four taps inside one master time
        for (int k = 0; k < 4; ++k)
        {
            char a[8], b[8], c[8];
            std::snprintf(a, 8, "t%dpos", k + 1); std::snprintf(b, 8, "t%dlvl", k + 1); std::snprintf(c, 8, "t%dpan", k + 1);
            tapAt(sec * p(a, 25) * 0.01 * 4.0, p(b, 50) * 0.01f, p(c, 0) * 0.01f);
        }
    else
    {
        float amp = 0.8f;
        for (int k = 1; k * sec < span && amp > 0.02f; ++k, amp *= fb) tapAt(k * sec, amp, (k % 2 ? -1.0f : 1.0f) * p("pingpong", 0) * 0.01f);
    }
    // a pulse travelling along with the music
    const double t = std::fmod((src.beat ? src.beat() : freeBeat) * 60.0 / bpm, span);
    g.setColour(theme::accentHot.withAlpha(0.5f));
    g.drawVerticalLine((int) (r.getX() + r.getWidth() * (float) (t / span)), r.getY(), r.getBottom());
    label(g, String(sec * 1000.0, 0) + " ms", r.withHeight(16.0f), 12.0f, Justification::centredRight);
}

void ArtScreen::decayTail(Graphics& g, Rectangle<float> r, bool reverse)
{
    const float pre = p("predelay", 20.0f) * 0.001f;
    const float decay = p("decay", 2.5f);
    const float size = p("size", 60.0f) * 0.01f;
    const float span = jmax(1.0f, pre + decay * 1.4f);
    Path env;
    env.startNewSubPath(r.getBottomLeft());
    Random rnd(7);
    for (int i = 0; i <= 200; ++i)
    {
        const float t = span * i / 200.0f;
        float a = 0.0f;
        if (t >= pre) a = std::exp(-6.9f * (t - pre) / jmax(0.05f, decay)) * (0.7f + 0.3f * rnd.nextFloat());
        if (reverse) a = std::exp(-6.9f * (span - t) / jmax(0.05f, decay));
        const float x = r.getX() + r.getWidth() * i / 200.0f;
        env.lineTo(x, r.getBottom() - r.getHeight() * 0.9f * a);
    }
    env.lineTo(r.getBottomRight());
    env.closeSubPath();
    g.setGradientFill(ColourGradient(acc().withAlpha(0.45f), 0, r.getY(), acc().withAlpha(0.03f), 0, r.getBottom(), false));
    g.fillPath(env);
    neon::glowStroke(g, env, acc(), 1.3f, 0.7f);
    // early reflections
    if (! reverse)
        for (int k = 0; k < 8; ++k)
        {
            const float t = pre + (0.004f + k * 0.006f) * (0.5f + size);
            const float x = r.getX() + r.getWidth() * t / span;
            g.setColour(theme::accentHot.withAlpha(0.8f - k * 0.08f));
            g.drawLine(x, r.getBottom(), x, r.getBottom() - r.getHeight() * (0.85f - k * 0.08f), 1.4f);
        }
    // live level glow at the hit
    g.setColour(theme::accentHot.withAlpha(jmin(1.0f, levelSm) * 0.8f));
    g.fillEllipse(Rectangle<float>(12, 12).withCentre({ reverse ? r.getRight() - 6.0f : r.getX() + r.getWidth() * pre / span, r.getY() + 8.0f }));
    label(g, reverse ? String("REVERSE") : String(decay, 1) + " s", r.withHeight(16.0f), 12.0f, Justification::centredRight);
}

// ------------------------------------------------------------------------------------------------ modulation
void ArtScreen::lfoWave(Graphics& g, Rectangle<float> r)
{
    const float depth = p("depth", p("lfodepth", 60.0f)) * 0.01f;
    const int shape = (int) p("shape", p("lfoshape", 0.0f));
    const double beat = src.beat ? src.beat() : freeBeat;
    const float rate = p("rate", p("lforate", 1.0f));
    const double phase = beat * 60.0 / (src.bpm ? src.bpm() : 120.0) * rate;
    g.setColour(grid());
    g.drawHorizontalLine((int) r.getCentreY(), r.getX(), r.getRight());
    auto wave = [&](double ph) -> float {
        ph -= std::floor(ph);
        switch (shape)
        {
            case 1: return (float) (ph < 0.5 ? 4 * ph - 1 : 3 - 4 * ph);
            case 2: return ph < 0.5 ? 1.0f : -1.0f;
            case 3: return (float) (2 * ph - 1);
            case 4: return (float) (1 - 2 * ph);
            case 5: { Random rr((int64) std::floor(ph * 8 + 1000)); return rr.nextFloat() * 2 - 1; }
            default: return (float) std::sin(ph * 2 * MathConstants<double>::pi);
        }
    };
    for (int layer = 0; layer < 2; ++layer)
    {
        Path pth;
        for (int i = 0; i <= 200; ++i)
        {
            const double ph = phase - 2.0 + 3.0 * i / 200.0 + layer * 0.25;
            const float y = r.getCentreY() - wave(ph) * depth * r.getHeight() * 0.42f;
            const float x = r.getX() + r.getWidth() * i / 200.0f;
            if (i == 0) pth.startNewSubPath(x, y); else pth.lineTo(x, y);
        }
        neon::glowStroke(g, pth, layer == 0 ? acc() : acc().withRotatedHue(0.12f).withAlpha(0.5f), layer == 0 ? 2.0f : 1.2f, layer == 0 ? 1.0f : 0.5f);
    }
    label(g, String(rate, 2) + " Hz", r.withHeight(16.0f), 12.0f, Justification::centredRight);
}

void ArtScreen::keyboard(Graphics& g, Rectangle<float> r)
{
    const int keys = 25;                             // two octaves around the root
    const float semis = p("pitch", 12.0f);
    const int target = jlimit(-12, 12, (int) std::round(semis));
    static const bool black[12] { false, true, false, true, false, false, true, false, true, false, true, false };
    int whites = 0;
    for (int k = 0; k < keys; ++k) whites += black[k % 12] ? 0 : 1;
    const float ww = r.getWidth() / whites;
    auto kb = r.withTrimmedTop(18.0f);
    int wi = 0;
    std::vector<Rectangle<float>> rects(keys);
    for (int k = 0; k < keys; ++k)
        if (! black[k % 12]) { rects[(size_t) k] = Rectangle<float>(kb.getX() + wi * ww, kb.getY(), ww - 1.5f, kb.getHeight()); ++wi; }
    for (int k = 0; k < keys; ++k)
        if (black[k % 12]) rects[(size_t) k] = Rectangle<float>(rects[(size_t) k - 1].getRight() - ww * 0.3f, kb.getY(), ww * 0.6f, kb.getHeight() * 0.6f);
    const int root = 12, tgt = 12 + target;
    for (int pass = 0; pass < 2; ++pass)
        for (int k = 0; k < keys; ++k)
        {
            if (black[k % 12] != (pass == 1)) continue;
            const bool isRoot = k == root, isTgt = k == tgt;
            Colour c = black[k % 12] ? Colour(0xff111113) : Colour(0xffe8e6e2);
            if (isTgt) c = acc();
            else if (isRoot) c = c.interpolatedWith(acc(), 0.3f);
            g.setColour(c);
            g.fillRoundedRectangle(rects[(size_t) k], 2.0f);
            if (isTgt) neon::glowStroke(g, [&] { Path pth; pth.addRoundedRectangle(rects[(size_t) k], 2.0f); return pth; }(), acc(), 1.2f, 1.0f);
        }
    const String iv = target == 0 ? "UNISON" : (target > 0 ? "+" : "") + String(target) + " ST";
    neon::glowText(g, iv, r.withHeight(16.0f), theme::font(14.0f, theme::Weight::Black), acc(), Justification::centredRight, 4.0f, 0.7f);
    if (std::isfinite(p("formant", NAN))) label(g, "FORMANT " + String(p("formant", 0), 1), r.withHeight(16.0f), 12.0f, Justification::centredLeft);
}

void ArtScreen::tubes(Graphics& g, Rectangle<float> r)
{
    const float drive = jlimit(0.0f, 1.0f, (std::isfinite(p("drive", NAN)) ? p("drive", 0) / 36.0f : 0.3f)
                                             + (std::isfinite(p("tube", NAN)) ? p("tube", 0) * 0.006f : 0.0f)
                                             + (std::isfinite(p("gain", NAN)) ? p("gain", 0) * 0.005f : 0.0f));
    glowSm += ((0.35f + 0.4f * drive + 0.6f * jmin(1.0f, levelSm)) - glowSm) * 0.2f;
    const int n = 3;
    const float tw = jmin(r.getWidth() / (n + 1.0f), r.getHeight() * 0.5f);
    for (int i = 0; i < n; ++i)
    {
        const float cx = r.getX() + r.getWidth() * (i + 1) / (n + 1.0f);
        auto envlp = Rectangle<float>(tw * 0.7f, r.getHeight() * 0.92f).withCentre({ cx, r.getCentreY() });
        // glass envelope
        Path glassP;
        glassP.addRoundedRectangle(envlp.withTrimmedTop(envlp.getWidth() * 0.4f), envlp.getWidth() * 0.12f);
        glassP.addEllipse(envlp.withHeight(envlp.getWidth() * 0.8f));
        g.setColour(Colours::white.withAlpha(0.06f));
        g.fillPath(glassP);
        // filament glow
        const float gl = jlimit(0.0f, 1.0f, glowSm * (0.85f + 0.15f * std::sin((float) Time::getMillisecondCounter() * 0.003f + i)));
        const auto fil = Rectangle<float>(envlp.getWidth() * 0.32f, envlp.getHeight() * 0.42f).withCentre(envlp.getCentre().translated(0, envlp.getHeight() * 0.05f));
        neon::blurred(g, fil.expanded(18.0f), 12.0f, gl, [&](Graphics& lg) { lg.setColour(Colour(0xffff8a2a)); lg.fillRoundedRectangle(fil, 4.0f); });
        g.setColour(Colour(0xffffb060).withAlpha(0.5f + 0.5f * gl));
        g.fillRoundedRectangle(fil.reduced(fil.getWidth() * 0.35f, 2.0f), 2.0f);
        // plates + getter
        g.setColour(Colour(0xff5a5a60));
        g.drawRect(fil.expanded(4.0f, 2.0f), 1.5f);
        g.setColour(Colour(0xffb8b8c0).withAlpha(0.7f));
        g.fillEllipse(Rectangle<float>(envlp.getWidth() * 0.5f, envlp.getWidth() * 0.18f).withCentre({ cx, envlp.getY() + envlp.getWidth() * 0.32f }));
        g.setColour(Colours::white.withAlpha(0.18f));
        g.strokePath(glassP, PathStrokeType(1.0f));
        // base
        g.setColour(Colour(0xff1c1712));
        g.fillRoundedRectangle(Rectangle<float>(envlp.getWidth() * 1.1f, 10.0f).withCentre({ cx, envlp.getBottom() }), 3.0f);
    }
}

} // namespace ocrui
