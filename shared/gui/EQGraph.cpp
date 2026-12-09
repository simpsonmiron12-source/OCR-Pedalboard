#include "EQGraph.h"
#include "Neon.h"
#include "Theme.h"

namespace ocrui
{
using namespace juce;

static constexpr double kFMin = 20.0, kFMax = 20000.0;

EQGraph::EQGraph(fx::EffectBase& e, std::vector<RangedAudioParameter*> p, std::function<int(float*, int)> spec, std::function<double()> sr)
    : fxRef(e), params(std::move(p)), spectrumSrc(std::move(spec)), srSrc(std::move(sr))
{
    nodes = fxRef.eqNodes();
    rangeDb = fxRef.graphRangeDb();
    values.resize(params.size());
    samples.assign(kFftSize, 0.0f);
    window.resize(kFftSize);
    for (int i = 0; i < kFftSize; ++i) window[(size_t) i] = 0.5f - 0.5f * std::cos(MathConstants<float>::twoPi * (float) i / (float) kFftSize);
    spectrumDb.assign(kFftSize / 2, -120.0f);
    fftBuf.resize(kFftSize);
    setRepaintsOnMouseActivity(false);
}

Rectangle<float> EQGraph::plotArea() const { return getLocalBounds().toFloat().reduced(4.0f).withTrimmedLeft(30.0f).withTrimmedBottom(16.0f).reduced(4.0f, 6.0f); }
float EQGraph::freqToX(double f) const
{
    const auto a = plotArea();
    return a.getX() + a.getWidth() * (float) (std::log(jlimit(kFMin, kFMax, f) / kFMin) / std::log(kFMax / kFMin));
}
double EQGraph::xToFreq(float x) const
{
    const auto a = plotArea();
    return kFMin * std::pow(kFMax / kFMin, (double) jlimit(0.0f, 1.0f, (x - a.getX()) / a.getWidth()));
}
float EQGraph::dbToY(double db) const
{
    const auto a = plotArea();
    return a.getCentreY() - (float) (db / rangeDb) * a.getHeight() * 0.5f;
}
double EQGraph::yToDb(float y) const
{
    const auto a = plotArea();
    return (a.getCentreY() - y) / (a.getHeight() * 0.5f) * rangeDb;
}

void EQGraph::readParams()
{
    for (size_t i = 0; i < params.size(); ++i)
        values[i] = params[i]->convertFrom0to1(params[i]->getValue());
}

Point<float> EQGraph::nodePos(int i) const
{
    const auto& n = nodes[(size_t) i];
    const float x = freqToX(values[(size_t) n.xParam]);
    float y;
    if (n.yParam < 0) y = dbToY(fxRef.responseDb(values.data(), values[(size_t) n.xParam], srSrc()));
    else if (n.yIsDb) y = dbToY(values[(size_t) n.yParam]);
    else
    {
        const auto a = plotArea();
        y = a.getBottom() - params[(size_t) n.yParam]->getValue() * a.getHeight();
    }
    return { x, jlimit(plotArea().getY(), plotArea().getBottom(), y) };
}

int EQGraph::hitNode(Point<float> p) const
{
    int best = -1;
    float bestD = 12.0f;
    for (int i = 0; i < (int) nodes.size(); ++i)
    {
        if (nodes[(size_t) i].visible && ! nodes[(size_t) i].visible(values.data())) continue;
        const float d = nodePos(i).getDistanceFrom(p);
        if (d < bestD) { bestD = d; best = i; }
    }
    return best;
}

void EQGraph::setParam(int index, float value)
{
    auto* p = params[(size_t) index];
    p->setValueNotifyingHost(p->convertTo0to1(jlimit(p->getNormalisableRange().start, p->getNormalisableRange().end, value)));
}

void EQGraph::tick()
{
    readParams();
    // spectrum: newest kFftSize output samples
    if (spectrumSrc)
    {
        const int got = spectrumSrc(samples.data(), kFftSize);
        if (got > 0)
        {
            for (int i = 0; i < kFftSize; ++i) fftBuf[(size_t) i] = fx::cfloat(samples[(size_t) i] * window[(size_t) i], 0.0f);
            fft.transform(fftBuf.data(), false);
            const float norm = 4.0f / (float) kFftSize;
            for (int k = 1; k < kFftSize / 2; ++k)
            {
                const float db = Decibels::gainToDecibels(std::abs(fftBuf[(size_t) k]) * norm, -120.0f);
                auto& s = spectrumDb[(size_t) k];
                s = db > s ? s + (db - s) * 0.6f : s + (db - s) * 0.12f;
            }
        }
    }
    const double sr = jmax(8000.0, srSrc());
    const auto a = plotArea();

    // spectrum path: -90 .. 0 dBFS over the plot height, slope-compensated (+4.5 dB/oct) like pro analysers
    specPath.clear();
    if (spectrumSrc)
    {
        specPath.startNewSubPath(a.getX(), a.getBottom());
        for (float x = a.getX(); x <= a.getRight(); x += 2.0f)
        {
            const double f = xToFreq(x);
            // 1/6-octave smoothing: average the power of every bin within +-1/12 octave
            const double b0 = f * 0.9439 / sr * kFftSize, b1 = f * 1.0595 / sr * kFftSize;
            const int k0 = jlimit(1, kFftSize / 2 - 2, (int) b0), k1 = jlimit(k0 + 1, kFftSize / 2 - 1, (int) std::ceil(b1));
            double pw = 0.0;
            for (int k = k0; k <= k1; ++k) pw += std::pow(10.0, spectrumDb[(size_t) k] / 10.0);
            float db = (float) (10.0 * std::log10(pw / (k1 - k0 + 1) + 1e-12));
            db += 4.5f * (float) std::log2(f / 1000.0);
            const float y = a.getBottom() - jlimit(0.0f, 1.0f, (db + 90.0f) / 90.0f) * a.getHeight();
            specPath.lineTo(x, y);
        }
        specPath.lineTo(a.getRight(), a.getBottom());
        specPath.closeSubPath();
    }

    // response curve
    curvePath.clear();
    curveFill.clear();
    bool first = true;
    for (float x = a.getX(); x <= a.getRight() + 0.5f; x += 1.5f)
    {
        const double db = fxRef.responseDb(values.data(), xToFreq(x), sr);
        const float y = jlimit(a.getY() - 2.0f, a.getBottom() + 2.0f, dbToY(db));
        if (first) { curvePath.startNewSubPath(x, y); first = false; }
        else curvePath.lineTo(x, y);
    }
    curveFill = curvePath;
    curveFill.lineTo(a.getRight(), dbToY(0.0));
    curveFill.lineTo(a.getX(), dbToY(0.0));
    curveFill.closeSubPath();
    repaint();
}

void EQGraph::paint(Graphics& g)
{
    const auto glass = neon::screenBezel(g, getLocalBounds().toFloat(), 7.0f);
    const auto a = plotArea();

    // grid
    g.setFont(theme::font(10.0f, theme::Weight::SemiBold));
    for (double f : { 20.0, 30.0, 40.0, 50.0, 60.0, 70.0, 80.0, 90.0, 100.0, 200.0, 300.0, 400.0, 500.0, 600.0, 700.0, 800.0, 900.0,
                      1000.0, 2000.0, 3000.0, 4000.0, 5000.0, 6000.0, 7000.0, 8000.0, 9000.0, 10000.0, 20000.0 })
    {
        const int fi = (int) f;
        const bool major = fi == 20 || fi == 50 || fi == 100 || fi == 200 || fi == 500 || fi == 1000 || fi == 2000 || fi == 5000 || fi == 10000 || fi == 20000;
        const float x = freqToX(f);
        g.setColour(theme::accent.withAlpha(major ? 0.12f : 0.05f));
        g.drawVerticalLine(roundToInt(x), a.getY(), a.getBottom());
        if (major && fi > 20 && fi < 20000)
        {
            g.setColour(theme::silkDim.withAlpha(0.8f));
            g.drawText(f >= 1000.0 ? String((int) (f / 1000.0)) + "k" : String((int) f), Rectangle<float>(34, 12).withCentre({ x, a.getBottom() + 10.0f }), Justification::centred);
        }
    }
    const float step = rangeDb > 20.0f ? 10.0f : (rangeDb > 12.5f ? 6.0f : 3.0f);
    for (float db = -rangeDb; db <= rangeDb + 0.01f; db += step)
    {
        const float y = dbToY(db);
        g.setColour(theme::accent.withAlpha(std::abs(db) < 0.01f ? 0.22f : 0.07f));
        g.drawHorizontalLine(roundToInt(y), a.getX(), a.getRight());
        g.setColour(theme::silkDim.withAlpha(0.8f));
        g.drawText((db > 0 ? "+" : "") + String((int) db), Rectangle<float>(a.getX() - 32.0f, y - 6.0f, 26.0f, 12.0f), Justification::centredRight);
    }

    // analyser
    if (! specPath.isEmpty())
    {
        Graphics::ScopedSaveState ss(g);
        g.reduceClipRegion(a.toNearestInt());
        g.setGradientFill(ColourGradient(theme::accent.withAlpha(0.20f), 0, a.getY(), theme::accent.withAlpha(0.02f), 0, a.getBottom(), false));
        g.fillPath(specPath);
        g.setColour(theme::accent.withAlpha(0.28f));
        g.strokePath(specPath, PathStrokeType(1.0f));
    }

    // curve
    {
        Graphics::ScopedSaveState ss(g);
        g.reduceClipRegion(a.expanded(2.0f).toNearestInt());
        g.setGradientFill(ColourGradient(theme::accent.withAlpha(0.28f), 0, a.getY(), theme::accent.withAlpha(0.28f), 0, a.getBottom(), false));
        g.setColour(theme::accent.withAlpha(0.16f));
        g.fillPath(curveFill);
        neon::glowStroke(g, curvePath, theme::accent, 2.0f, 1.2f);
    }

    // nodes
    for (int i = 0; i < (int) nodes.size(); ++i)
    {
        const auto& n = nodes[(size_t) i];
        if (n.visible && ! n.visible(values.data())) continue;
        const auto p = nodePos(i);
        const bool hot = i == hover || i == dragging;
        const float r = hot ? 9.0f : 7.5f;
        g.setColour(theme::accentGlow.withAlpha(hot ? 0.45f : 0.2f));
        g.fillEllipse(Rectangle<float>(r * 3.2f, r * 3.2f).withCentre(p));
        g.setColour(Colours::black.withAlpha(0.85f));
        g.fillEllipse(Rectangle<float>(r * 2, r * 2).withCentre(p));
        g.setColour(hot ? theme::accentHot : theme::accent);
        g.drawEllipse(Rectangle<float>(r * 2, r * 2).withCentre(p), 1.8f);
        g.setFont(theme::font(10.5f, theme::Weight::Black));
        g.drawText(n.label, Rectangle<float>(r * 2 + 6, r * 2).withCentre(p), Justification::centred);
    }

    if (readout.isNotEmpty() && (dragging >= 0 || hover >= 0))
    {
        const auto p = nodePos(dragging >= 0 ? dragging : hover);
        const auto font = theme::font(12.0f, theme::Weight::Bold);
        const float w = (float) GlyphArrangement::getStringWidthInt(font, readout) + 16.0f;
        auto box = Rectangle<float>(w, 20.0f).withCentre(p.translated(0, p.y > a.getCentreY() ? -24.0f : 24.0f));
        box = box.constrainedWithin(a);
        g.setColour(Colours::black.withAlpha(0.85f));
        g.fillRoundedRectangle(box, 3.0f);
        g.setColour(theme::accent.withAlpha(0.6f));
        g.drawRoundedRectangle(box, 3.0f, 1.0f);
        neon::glowText(g, readout, box, font, theme::accent, Justification::centred, 3.0f, 0.6f);
    }
    neon::glassOverlay(g, glass, 5.0f, true);
}

void EQGraph::mouseMove(const MouseEvent& e)
{
    const int h = hitNode(e.position);
    if (h != hover)
    {
        hover = h;
        setMouseCursor(h >= 0 ? MouseCursor::DraggingHandCursor : MouseCursor::NormalCursor);
    }
    if (hover >= 0)
    {
        const auto& n = nodes[(size_t) hover];
        readout = params[(size_t) n.xParam]->getCurrentValueAsText();
        if (n.yParam >= 0) readout << "   " << params[(size_t) n.yParam]->getCurrentValueAsText();
        if (n.qParam >= 0) readout << "   Q " << params[(size_t) n.qParam]->getCurrentValueAsText();
    }
    repaint();
}

void EQGraph::mouseDown(const MouseEvent& e)
{
    dragging = hitNode(e.position);
    if (dragging < 0) return;
    const auto& n = nodes[(size_t) dragging];
    params[(size_t) n.xParam]->beginChangeGesture();
    if (n.yParam >= 0) params[(size_t) n.yParam]->beginChangeGesture();
}

void EQGraph::mouseDrag(const MouseEvent& e)
{
    if (dragging < 0) return;
    const auto& n = nodes[(size_t) dragging];
    const auto a = plotArea();
    const auto pos = e.position;
    if (! (e.mods.isCommandDown() && n.yParam >= 0))   // cmd/ctrl held: change gain only
        setParam(n.xParam, (float) xToFreq(pos.x));
    if (n.yParam >= 0)
    {
        if (n.yIsDb) setParam(n.yParam, (float) yToDb(jlimit(a.getY(), a.getBottom(), pos.y)));
        else params[(size_t) n.yParam]->setValueNotifyingHost(jlimit(0.0f, 1.0f, (a.getBottom() - pos.y) / a.getHeight()));
    }
    readParams();
    mouseMove(e);
}

void EQGraph::mouseUp(const MouseEvent&)
{
    if (dragging < 0) return;
    const auto& n = nodes[(size_t) dragging];
    params[(size_t) n.xParam]->endChangeGesture();
    if (n.yParam >= 0) params[(size_t) n.yParam]->endChangeGesture();
    dragging = -1;
    repaint();
}

void EQGraph::mouseDoubleClick(const MouseEvent& e)
{
    const int i = hitNode(e.position);
    if (i < 0 || nodes[(size_t) i].yParam < 0) return;
    auto* p = params[(size_t) nodes[(size_t) i].yParam];
    p->beginChangeGesture();
    p->setValueNotifyingHost(p->getDefaultValue());
    p->endChangeGesture();
}

void EQGraph::mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& w)
{
    const int i = hitNode(e.position);
    if (i < 0 || nodes[(size_t) i].qParam < 0) return;
    auto* p = params[(size_t) nodes[(size_t) i].qParam];
    const float q = p->convertFrom0to1(p->getValue()) * std::pow(1.25f, w.deltaY * (w.isReversed ? -4.0f : 4.0f));
    p->beginChangeGesture();
    setParam(nodes[(size_t) i].qParam, q);
    p->endChangeGesture();
    readParams();
    mouseMove(e);
}
}
