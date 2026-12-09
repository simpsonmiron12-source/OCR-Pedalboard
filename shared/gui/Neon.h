#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

// Drawing helpers for the OCR Audio 3D hardware look: real blurred shadows and neon bloom,
// recessed screen bezels with glass, and edge-lit strips. Everything renders at the
// physical pixel scale, so it stays sharp when the window is scaled up.
namespace ocrui::neon
{
    using Painter = std::function<void (juce::Graphics&)>;

    // Renders `painter` into an offscreen layer covering `area`, blurs it by `radius` and draws it at `opacity`.
    // Use for soft shadows (paint a black shape) and bloom (paint the lit shape). Draw the sharp version yourself.
    void blurred (juce::Graphics& g, juce::Rectangle<float> area, float radius, float opacity, const Painter& painter);

    // Soft drop shadow under a rounded rectangle
    void dropShadow (juce::Graphics& g, juce::Rectangle<float> r, float corner, float radius, juce::Point<float> offset, float opacity);

    // Shadow cast inward from the top-left edge of a recess (screens, wells)
    void innerShadow (juce::Graphics& g, juce::Rectangle<float> r, float corner, float depth);

    // Text with neon bloom behind it
    void glowText (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> r, const juce::Font& font,
                   juce::Colour colour, juce::Justification just, float glow = 6.0f, float strength = 0.9f);

    // Cheap layered neon stroke for things that repaint every frame (arcs, waveforms, envelopes)
    void glowStroke (juce::Graphics& g, const juce::Path& p, juce::Colour colour, float width, float intensity = 1.0f);

    // Machined bezel + dark glass. Returns the glass area. Call glassOverlay() after drawing the content.
    juce::Rectangle<float> screenBezel (juce::Graphics& g, juce::Rectangle<float> r, float corner = 6.0f);
    void glassOverlay (juce::Graphics& g, juce::Rectangle<float> glass, float corner = 4.0f, bool scanlines = true);

    // Engraved nameplate title with a neon underline tube
    void nameplate (juce::Graphics& g, juce::Rectangle<float> panel, const juce::String& title);

    // Thin edge-lit neon tube (header underline, panel tops)
    void neonTube (juce::Graphics& g, juce::Point<float> a, juce::Point<float> b, juce::Colour colour, float thickness = 2.0f, float bloom = 8.0f);
}
