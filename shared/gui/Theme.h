#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

// OCR Audio hardware look: graphite chassis, brushed panels, machined aluminium knobs and neon.
// Every plug-in binary sets its own accent colour (the neon) once from its category - see setAccent().
namespace ocrui::theme
{
    // ---- chassis and silkscreen
    inline juce::Colour bg            { 0xff0b0a0c };
    inline juce::Colour face          { 0xff262628 };   // panel top
    inline juce::Colour faceDark      { 0xff161618 };   // panel bottom
    inline juce::Colour edgeDark      { 0xff050405 };
    inline juce::Colour edgeLight     { 0xff45404a };
    inline juce::Colour silk          { 0xfff0ecf2 };   // printed labels
    inline juce::Colour silkDim       { 0xff98949e };
    inline juce::Colour keyText       { 0xfff0ecf2 };   // text on keycaps, menus, the header (always light)

    // ---- neon accent (set per plug-in)
    inline juce::Colour accent        { 0xffffa920 };   // neon body
    inline juce::Colour accentHot     { 0xffffe0a0 };   // white-hot core
    inline juce::Colour accentGlow    { 0xffff8a12 };   // bloom
    inline juce::Colour accentDim     { 0xff3d2a0a };

    // ---- glass, LEDs
    inline juce::Colour screen        { 0xff070607 };
    inline juce::Colour screenTop     { 0xff121013 };
    inline juce::Colour ledRed        { 0xffff3b22 };
    inline juce::Colour green         { 0xff7dffb0 };

    // ---- materials
    inline juce::Colour chassisTop    { 0xff1c1b1e };
    inline juce::Colour chassisBottom { 0xff09080a };
    inline juce::Colour headerTop     { 0xff1e1c20 };
    inline juce::Colour headerBottom  { 0xff060506 };
    inline juce::Colour rimLight      { 0xff5b5b5e };
    inline juce::Colour rimDark       { 0xff0c0c0d };
    inline juce::Colour knobGrip      { 0xff3b3739 };
    inline juce::Colour knobGripDark  { 0xff070607 };
    inline juce::Colour knobCap       { 0xfff5f2ed };
    inline juce::Colour knobGroove    { 0xff1f1c21 };
    inline juce::Colour buttonTop     { 0xff3b3b3d };
    inline juce::Colour buttonBottom  { 0xff18181a };
    inline juce::Colour bezelLight    { 0xff3b3640 };
    inline juce::Colour bezelDark     { 0xff050405 };
    inline juce::Colour vuFace        { 0xfff3e6c4 };   // cream VU meter scale
    inline juce::Colour brand         { 0xffa960ff };   // OCR Audio purple

    inline float glow = 1.0f;
    inline float grain = 1.0f;
    inline float scanlines = 1.0f;

    // Neon colour by plug-in category (VST3 category string from plugins.json).
    juce::Colour accentForCategory(const juce::String& category);
    void setAccent(juce::Colour c);   // derives hot / glow / dim tones and the lit keycap colours

    inline juce::Colour buttonLitTop()    { return accent.withMultipliedBrightness(0.55f).withMultipliedSaturation(0.9f); }
    inline juce::Colour buttonLitBottom() { return accent.withMultipliedBrightness(0.22f); }

    // ---- per-plug-in identity: every OCR plug-in has its own faceplate, knobs, trim, texture, colour and a
    //      signature screen (see Skins.cpp). applySkin() sets all the colours above from it.
    enum class Face { Graphite, Silver, Steel, Blue, Cream, Hammertone, Red, Carbon, Olive, White, Champagne,
                      Midnight, Green, Burgundy, Teal, Copper, Purple, Walnut, Orange, Navy, Slate, Mint, Sand, Black };
    enum class Knob { Aluminium, Bakelite, Cream, Gold, Colour, ChickenHead, Skirted };
    enum class Trim { None, Walnut, RackEars, Tolex };
    enum class Texture { Brushed, Smooth, Hammertone, Carbon };
    enum class Art { None, TapeReels, Turntable, Rotor, StepGrid, TransferCurve, Scope, Spectrum, EchoTaps, DecayTail,
                     LfoWave, Keyboard, Tubes, ReverseTail };
    struct Skin
    {
        Face face = Face::Graphite;
        Knob knob = Knob::Aluminium;
        Trim trim = Trim::None;
        Texture texture = Texture::Brushed;
        Art art = Art::None;
        float hue = 0.1f;          // accent hue 0..1
        float sat = 0.85f;         // accent saturation
    };
    inline Skin skin;
    inline bool lightFace = false;     // silver / cream / white faces: dark silkscreen
    const Skin& skinFor(const juce::String& pluginFolder);
    void applySkin(const Skin&);

    enum class Weight { Medium, SemiBold, Bold, Black, BlackItalic };
    struct Fonts
    {
        Fonts();
        juce::Typeface::Ptr faces[5];
    };
    juce::Font font(float height, Weight w = Weight::SemiBold);
    juce::Typeface::Ptr typeface(Weight w);

    // OCR crown logo tinted with any colour (from the white mask), cached per colour.
    juce::Image crown(juce::Colour tint);
}
