#include "LCDDisplay.h"
#include "PixelFont.h"
#include "Theme.h"
#include "Neon.h"

namespace ocrui
{
LCDDisplay::LCDDisplay (int numRows, int numColumns) : rows (numRows), cols (numColumns)
{
    for (int i = 0; i < rows; ++i)
        lines.add ({});
    startTimerHz (24);
}

void LCDDisplay::timerCallback()
{
    if (! levelSource) return;
    // Scrolling level history, newest on the right - reads like a little spectrum on the LCD
    const float lvl = juce::jlimit (0.0f, 1.0f, (20.0f * std::log10 (juce::jmax (0.004f, levelSource())) + 48.0f) / 48.0f);
    bool changed = false;
    for (int i = 0; i < 11; ++i) { changed |= bars[i] != bars[i + 1]; bars[i] = bars[i + 1]; }
    const float next = lvl > bars[11] ? lvl : juce::jmax (lvl, bars[11] - 0.06f);
    changed |= next != bars[11];
    bars[11] = next;
    if (changed) repaint();
}

void LCDDisplay::setLine (int row, const juce::String& text)
{
    if (! juce::isPositiveAndBelow (row, rows))
        return;
    const auto t = text.toUpperCase().substring (0, cols);
    if (lines[row] != t)
    {
        lines.set (row, t);
        repaint();
    }
}

void LCDDisplay::mouseUp (const juce::MouseEvent& e)
{
    if (onClick && e.mouseWasClicked())
        onClick();
}

void LCDDisplay::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    const float scale = juce::jlimit (0.5f, 4.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    const auto glass = bounds.reduced (4.0f);

    // Dot grid: each character is 5x7 inside a 6x8 cell
    const float pad = 9.0f;
    const float gridW = (float) (cols * 6 - 1), gridH = (float) (rows * 8 - 1);
    const float pitch = juce::jmin ((glass.getWidth() - 2 * pad) / gridW, (glass.getHeight() - 2 * pad) / gridH);
    const float dot = pitch * 0.9f;
    const float ox = glass.getCentreX() - gridW * pitch * 0.5f;
    const float oy = glass.getCentreY() - gridH * pitch * 0.5f;

    const auto key = lines.joinIntoString ("|") + juce::String (scale, 2) + bounds.toString() + "|" + juce::String (0);
    if (key != cacheKey)
    {
        cacheKey = key;
        auto render = [&] (juce::Image& img, auto&& fn)
        {
            img = juce::Image (juce::Image::ARGB, juce::roundToInt (bounds.getWidth() * scale), juce::roundToInt (bounds.getHeight() * scale), true, juce::SoftwareImageType());
            juce::Graphics cg (img);
            cg.addTransform (juce::AffineTransform::scale (scale));
            fn (cg);
        };
        render (textCache, [&] (juce::Graphics& cg)
        {
            neon::screenBezel (cg, bounds, 7.0f);
            juce::RectangleList<float> lit, unlit;
            for (int r = 0; r < rows; ++r)
            {
                const auto& line = lines[r];
                for (int c = 0; c < cols; ++c)
                {
                    const char ch = c < line.length() ? (char) line[c] : ' ';
                    const auto& gl = pixelfont::glyph (ch);
                    for (int y = 0; y < 7; ++y)
                        for (int x = 0; x < 5; ++x)
                        {
                            const juce::Rectangle<float> d (ox + (float) (c * 6 + x) * pitch, oy + (float) (r * 8 + y) * pitch, dot, dot);
                            if (gl[(size_t) y] & (1 << (4 - x))) lit.add (d); else unlit.add (d);
                        }
                }
            }
            cg.setColour (theme::accentDim.withAlpha (0.22f));
            cg.fillRectList (unlit);
            neon::blurred (cg, glass, pitch * 1.2f, 1.3f, [&] (juce::Graphics& lg)
            {
                lg.setColour (theme::accentGlow);
                lg.fillRectList (lit);
            });
            cg.setColour (theme::accent.interpolatedWith (juce::Colours::white, 0.04f));
            cg.fillRectList (lit);
        });
        render (glassCache, [&] (juce::Graphics& cg) { neon::glassOverlay (cg, glass, 5.0f, true); });
    }
    g.setOpacity (1.0f);
    g.drawImage (textCache, bounds);

    // Live bar graph in the last columns of rows 2-3 (lines 2 and 3 are kept short to leave room)
    if (levelSource)
    {
        const int firstCol = cols - barCols;
        const float x0 = ox + (float) (firstCol * 6) * pitch;
        const float bottom = oy + (float) (rows * 8 - 1) * pitch;
        const int maxDots = 15;                       // two text rows tall
        for (int i = 0; i < 12; ++i)
        {
            const float shape = 0.55f + 0.45f * (float) i / 11.0f;   // rising like the reference's ramp
            const int n = juce::roundToInt (bars[i] * shape * (float) maxDots);
            const float x = x0 + (float) (i * 2) * pitch;
            for (int d = 0; d < maxDots; ++d)
            {
                const juce::Rectangle<float> r (x, bottom - (float) (d + 1) * pitch + (pitch - dot), dot, dot);
                if (d < n)
                {
                    g.setColour (theme::accentGlow.withAlpha (0.3f));
                    g.fillRect (r.expanded (pitch * 0.35f));
                    g.setColour (theme::accent.interpolatedWith (juce::Colours::white, 0.04f));
                    g.fillRect (r);
                }
            }
        }
    }
    g.setOpacity (1.0f);
    g.drawImage (glassCache, bounds);
}
}
