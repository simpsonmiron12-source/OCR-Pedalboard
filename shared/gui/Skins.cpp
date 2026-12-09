// Every OCR plug-in's own look: faceplate finish, knob type, trim, surface texture, accent colour and the
// signature screen. No two plug-ins share the same combination (checked by scripts/check_skins.py).
#include "Theme.h"

namespace ocrui::theme
{
namespace
{
using F = Face; using K = Knob; using T = Trim; using X = Texture; using A = Art;

struct Entry { const char* folder; Skin skin; };

// folder, { face, knob, trim, texture, art, hue (0..1), saturation }
const Entry kSkins[] = {
    // ---- dynamics
    { "SurgicalComp",    { F::Slate,      K::Aluminium,   T::RackEars, X::Brushed,    A::TransferCurve, 0.55f, 0.80f } },
    { "FETComp",         { F::Black,      K::Aluminium,   T::RackEars, X::Smooth,     A::TransferCurve, 0.58f, 0.95f } },
    { "OptoComp",        { F::Silver,     K::Bakelite,    T::RackEars, X::Brushed,    A::Tubes,         0.08f, 0.90f } },
    { "BusComp",         { F::Steel,      K::Colour,      T::RackEars, X::Smooth,     A::TransferCurve, 0.98f, 0.85f } },
    { "MultibandComp",   { F::Navy,       K::Aluminium,   T::RackEars, X::Brushed,    A::Spectrum,      0.47f, 0.85f } },
    { "Maximizer",       { F::Carbon,     K::Gold,        T::None,     X::Carbon,     A::TransferCurve, 0.12f, 0.95f } },
    { "TransientShaper", { F::Orange,     K::Bakelite,    T::None,     X::Smooth,     A::Scope,         0.15f, 0.70f } },
    { "GateExpander",    { F::Graphite,   K::Skirted,     T::RackEars, X::Hammertone, A::TransferCurve, 0.33f, 0.85f } },
    { "DeEsser",         { F::Teal,       K::Aluminium,   T::RackEars, X::Smooth,     A::Spectrum,      0.52f, 0.60f } },
    { "VintageLimiter",  { F::Hammertone, K::ChickenHead, T::RackEars, X::Hammertone, A::Tubes,         0.06f, 0.95f } },
    // ---- mastering
    { "MasterChain",     { F::Champagne,  K::Gold,        T::Walnut,   X::Brushed,    A::Spectrum,      0.13f, 0.90f } },
    { "TruePeakLimiter", { F::Midnight,   K::Colour,      T::None,     X::Carbon,     A::TransferCurve, 0.87f, 0.80f } },
    { "MSEQ",            { F::Sand,       K::Bakelite,    T::RackEars, X::Smooth,     A::None,          0.57f, 0.75f } },
    { "ResonanceTamer",  { F::Purple,     K::Aluminium,   T::None,     X::Smooth,     A::Spectrum,      0.78f, 0.75f } },
    { "VariMu",          { F::Blue,       K::Skirted,     T::RackEars, X::Hammertone, A::Tubes,         0.10f, 0.85f } },
    // ---- EQ
    { "ParametricEQ",    { F::Graphite,   K::Colour,      T::RackEars, X::Brushed,    A::None,          0.53f, 0.90f } },
    { "DynamicEQ",       { F::Midnight,   K::Aluminium,   T::None,     X::Brushed,    A::None,          0.44f, 0.95f } },
    { "LinearPhaseEQ",   { F::White,      K::Aluminium,   T::None,     X::Smooth,     A::None,          0.62f, 0.85f } },
    { "PassiveEQ",       { F::Blue,       K::ChickenHead, T::RackEars, X::Hammertone, A::None,          0.16f, 0.55f } },
    { "GraphicEQ",       { F::Black,      K::Aluminium,   T::Walnut,   X::Brushed,    A::None,          0.30f, 0.90f } },
    // ---- filter / distortion / saturation
    { "ResonantFilter",  { F::Mint,       K::Colour,      T::None,     X::Smooth,     A::LfoWave,       0.27f, 0.95f } },
    { "TapeSaturator",   { F::Cream,      K::Bakelite,    T::Walnut,   X::Smooth,     A::TapeReels,     0.05f, 0.85f } },
    { "TubeSaturator",   { F::Burgundy,   K::Cream,       T::None,     X::Brushed,    A::Tubes,         0.07f, 0.95f } },
    { "SoftClipper",     { F::Carbon,     K::Aluminium,   T::None,     X::Carbon,     A::TransferCurve, 0.00f, 0.85f } },
    { "Bitcrusher",      { F::Green,      K::Colour,      T::None,     X::Smooth,     A::Scope,         0.36f, 0.95f } },
    { "Wavefolder",      { F::Purple,     K::Gold,        T::None,     X::Hammertone, A::Scope,         0.83f, 0.90f } },
    { "AmpSim",          { F::Black,      K::ChickenHead, T::Tolex,    X::Smooth,     A::Tubes,         0.11f, 0.75f } },
    { "Fuzz",            { F::Red,        K::Cream,       T::None,     X::Hammertone, A::Scope,         0.02f, 0.90f } },
    { "Overdrive",       { F::Green,      K::Bakelite,    T::None,     X::Hammertone, A::TransferCurve, 0.31f, 0.80f } },
    { "ConsoleSat",      { F::Steel,      K::Skirted,     T::RackEars, X::Brushed,    A::Tubes,         0.04f, 0.70f } },
    { "Transformer",     { F::Copper,     K::Bakelite,    T::None,     X::Brushed,    A::Scope,         0.07f, 0.65f } },
    { "MultibandSat",    { F::Orange,     K::Aluminium,   T::RackEars, X::Brushed,    A::Spectrum,      0.09f, 0.95f } },
    { "Destroyer",       { F::Black,      K::Colour,      T::None,     X::Hammertone, A::Scope,         0.97f, 0.95f } },
    { "Exciter",         { F::White,      K::Gold,        T::None,     X::Brushed,    A::Spectrum,      0.16f, 0.90f } },
    { "BassEnhancer",    { F::Navy,       K::Bakelite,    T::None,     X::Carbon,     A::Spectrum,      0.75f, 0.85f } },
    // ---- reverb
    { "AlgoReverb",      { F::Midnight,   K::Skirted,     T::None,     X::Brushed,    A::DecayTail,     0.74f, 0.80f } },
    { "ConvolutionReverb", { F::Slate,    K::Gold,        T::Walnut,   X::Smooth,     A::DecayTail,     0.66f, 0.70f } },
    { "ShimmerGrain",    { F::White,      K::Colour,      T::None,     X::Smooth,     A::Keyboard,      0.50f, 0.65f } },
    // ---- delay
    { "PingPongDelay",   { F::Teal,       K::Bakelite,    T::None,     X::Brushed,    A::EchoTaps,      0.45f, 0.90f } },
    { "TapeDelay",       { F::Sand,       K::Cream,       T::Walnut,   X::Smooth,     A::TapeReels,     0.09f, 0.85f } },
    { "MultiTapDelay",   { F::Graphite,   K::Colour,      T::None,     X::Carbon,     A::EchoTaps,      0.80f, 0.90f } },
    { "HeadEcho",        { F::Olive,      K::ChickenHead, T::Tolex,    X::Hammertone, A::TapeReels,     0.14f, 0.85f } },
    { "DubDelay",        { F::Red,        K::Bakelite,    T::None,     X::Brushed,    A::EchoTaps,      0.25f, 0.95f } },
    { "PitchEcho",       { F::Purple,     K::Skirted,     T::RackEars, X::Smooth,     A::Keyboard,      0.60f, 0.80f } },
    { "DuckDelay",       { F::Silver,     K::Colour,      T::None,     X::Brushed,    A::EchoTaps,      0.92f, 0.80f } },
    { "BBDDelay",        { F::Blue,       K::Cream,       T::None,     X::Hammertone, A::EchoTaps,      0.04f, 0.80f } },
    // ---- modulation / spatial / pitch
    { "Chorus",          { F::Teal,       K::Cream,       T::None,     X::Smooth,     A::LfoWave,       0.88f, 0.70f } },
    { "Phaser",          { F::Orange,     K::Cream,       T::None,     X::Hammertone, A::LfoWave,       0.58f, 0.80f } },
    { "Flanger",         { F::Silver,     K::Bakelite,    T::None,     X::Hammertone, A::LfoWave,       0.95f, 0.85f } },
    { "TremoloPanner",   { F::Cream,      K::ChickenHead, T::Tolex,    X::Smooth,     A::LfoWave,       0.00f, 0.75f } },
    { "FreqShifter",     { F::Mint,       K::Skirted,     T::RackEars, X::Brushed,    A::Scope,         0.64f, 0.90f } },
    { "Rotary",          { F::Walnut,     K::Cream,       T::Walnut,   X::Smooth,     A::Rotor,         0.08f, 0.75f } },
    { "StereoImager",    { F::Navy,       K::Gold,        T::None,     X::Smooth,     A::None,          0.42f, 0.80f } },
    { "PitchFormant",    { F::Champagne,  K::Colour,      T::None,     X::Smooth,     A::Keyboard,      0.84f, 0.75f } },
    // ---- rhythm
    { "HalfTime",        { F::Navy,       K::Colour,      T::None,     X::Carbon,     A::Turntable,     0.56f, 0.95f } },
    { "BeatShaper",      { F::Black,      K::Gold,        T::None,     X::Carbon,     A::StepGrid,      0.61f, 0.95f } },
    { "TapeStop",        { F::Copper,     K::Cream,       T::Walnut,   X::Hammertone, A::TapeReels,     0.03f, 0.80f } },
    { "Reverser",        { F::Midnight,   K::Gold,        T::RackEars, X::Smooth,     A::ReverseTail,   0.70f, 0.90f } },
    { "Stutter",         { F::Graphite,   K::Bakelite,    T::None,     X::Carbon,     A::StepGrid,      0.23f, 0.95f } },
    { "Vinyl",           { F::Walnut,     K::Bakelite,    T::Walnut,   X::Smooth,     A::Turntable,     0.10f, 0.65f } },
    // ---- rack
    { "EffectsRack",     { F::Graphite,   K::Aluminium,   T::RackEars, X::Brushed,    A::None,          0.78f, 0.60f } },
    { "Pedalboard",      { F::Black,      K::ChickenHead, T::Tolex,    X::Hammertone, A::None,          0.76f, 0.70f } },
};

struct FaceDef { juce::uint32 top; bool light; };
FaceDef faceDef(Face f)
{
    switch (f)
    {
        case F::Graphite:   return { 0xff262628, false };
        case F::Silver:     return { 0xffc9c9cc, true };
        case F::Steel:      return { 0xff55585e, false };
        case F::Blue:       return { 0xff2f4a6b, false };
        case F::Cream:      return { 0xffe6dcc2, true };
        case F::Hammertone: return { 0xff4a5258, false };
        case F::Red:        return { 0xff7a1e1c, false };
        case F::Carbon:     return { 0xff1b1c1e, false };
        case F::Olive:      return { 0xff4a5031, false };
        case F::White:      return { 0xffe9eaec, true };
        case F::Champagne:  return { 0xffd8c9a6, true };
        case F::Midnight:   return { 0xff15182a, false };
        case F::Green:      return { 0xff1f5a37, false };
        case F::Burgundy:   return { 0xff51151f, false };
        case F::Teal:       return { 0xff1d4f55, false };
        case F::Copper:     return { 0xff7a4a2c, false };
        case F::Purple:     return { 0xff3a2456, false };
        case F::Walnut:     return { 0xff4b3020, false };
        case F::Orange:     return { 0xffc4621f, false };
        case F::Navy:       return { 0xff1b2742, false };
        case F::Slate:      return { 0xff3c4249, false };
        case F::Mint:       return { 0xffa9d8c4, true };
        case F::Sand:       return { 0xffcfbf98, true };
        case F::Black:      return { 0xff121213, false };
    }
    return { 0xff262628, false };
}
} // namespace

const Skin& skinFor(const juce::String& folder)
{
    for (auto& e : kSkins) if (folder == e.folder) return e.skin;
    static const Skin fallback;
    return fallback;
}

void applySkin(const Skin& s)
{
    skin = s;
    const auto fd = faceDef(s.face);
    const juce::Colour f(fd.top);
    lightFace = fd.light;
    face = f;
    faceDark = f.darker(lightFace ? 0.35f : 0.75f);
    chassisTop = f.darker(lightFace ? 1.6f : 0.9f).withMultipliedSaturation(0.8f);
    chassisBottom = chassisTop.darker(1.2f);
    // the header is always a dark glass slab, tinted by the faceplate
    headerTop = (lightFace ? f.darker(2.4f) : f.darker(0.5f)).withMultipliedSaturation(0.7f);
    headerBottom = headerTop.darker(1.6f);
    rimLight = (lightFace ? f.brighter(0.4f) : f.brighter(0.9f)).withMultipliedSaturation(0.6f);
    rimDark = f.darker(2.0f);
    edgeLight = f.brighter(0.6f);
    silk = lightFace ? juce::Colour(0xff17161a) : juce::Colour(0xfff0ecf2);
    silkDim = lightFace ? juce::Colour(0xff4a4650) : juce::Colour(0xff98949e);
    buttonTop = lightFace ? juce::Colour(0xff3d3c40) : f.brighter(0.35f).withMultipliedSaturation(0.5f);
    buttonBottom = lightFace ? juce::Colour(0xff1a1a1c) : f.darker(1.2f).withMultipliedSaturation(0.5f);
    knobGroove = lightFace ? juce::Colour(0xff2a2a2e) : f.darker(1.4f);
    grain = s.texture == Texture::Brushed ? 1.0f : 0.0f;
    // the VU face matches the unit: warm cream on vintage gear, cool white on modern, amber-lit on dark units
    vuFace = s.face == F::Cream || s.face == F::Walnut || s.face == F::Sand || s.face == F::Champagne ? juce::Colour(0xfff1dfb2)
           : (lightFace ? juce::Colour(0xfff4f6f8) : juce::Colour(0xfff3e6c4));
    setAccent(juce::Colour::fromHSV(s.hue, s.sat, 1.0f, 1.0f));
}
} // namespace ocrui::theme
