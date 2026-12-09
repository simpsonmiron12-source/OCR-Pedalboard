// OCR Pedalboard - modulation pedals.
#pragma once
#include "PedalDSP.h"

namespace fx {

using namespace fx::pedal;

// First-order allpass (one JFET / LDR phase stage)
struct AP1
{
    float z[kMaxChannels] {};
    inline float process(float x, int ch, float a)
    {
        const float y = a * x + z[ch];
        z[ch] = flushDenormal(x - a * y);
        return y;
    }
    void reset() { z[0] = z[1] = 0.0f; }
    static inline float coef(float hz, double sr)
    {
        const float t = (float) std::tan(kPi * clampv(hz, 10.0f, (float) (sr * 0.45)) / sr);
        return (t - 1.0f) / (t + 1.0f);
    }
};

// ================================================================================================
// Boss CE-2 Chorus
//   One MN3207 bucket-brigade line swept by a triangle LFO around ~6 ms, mixed 50/50 with the dry signal.
//   The BBD's band-limiting and companding give the warm, slightly dark 80s sound. WIDTH (a mod) sends the
//   inverted wet to the right channel like Boss's later stereo outs.
// ================================================================================================
class PedalCE2 : public EffectBase
{
public:
    enum { kRate, kDepth, kWidth };
    std::vector<ParamSpec> params() const override
    {
        return { P("rate", "Rate", 0, 10, 4), P("depth", "Depth", 0, 10, 6), P("width", "Stereo Mod", 0, 100, 0, "%") };
    }
    UILayout ui() const override
    {
        UILayout l;
        l.rows.push_back({ { { "CE-2", { "L:rate", "L:depth" } }, { "MOD", { "width" } } } });
        return l;
    }
    double tailSeconds() const override { return 0.05; }
    void prepare(double s, int mb) override
    {
        sr = s; maxBlock = mb;
        bbd.prepare(sr, 30.0f, 6500.0f);
        reset();
    }
    void reset() override { bbd.reset(); lfo.reset(); }
    void process(float* const* io, int nch, int n) override
    {
        nch = chans(nch);
        lfo.setRate(logMap(p(kRate) * 0.1f, 0.12f, 7.5f), sr);
        const float depthMs = 0.15f + 2.6f * p(kDepth) * 0.1f;
        const float w = knob(p(kWidth));
        for (int i = 0; i < n; ++i)
        {
            const float m = lfo.valueAt(LfoShape::Triangle, 0.0);
            lfo.advance();
            const float d = (float) (sr * 0.001 * (6.2f + depthMs * m));
            const float x = nch > 1 ? 0.5f * (io[0][i] + io[1][i]) : io[0][i];
            bbd.write(x, 0);
            const float wet = bbd.read(d, 0);
            if (nch > 1)
            {
                io[0][i] = (io[0][i] + wet) * 0.7f;
                io[1][i] = (io[1][i] + wet * (1.0f - 2.0f * w)) * 0.7f;
            }
            else io[0][i] = (io[0][i] + wet) * 0.7f;
        }
    }

private:
    BBDLine bbd;
    LFO lfo;
};

// ================================================================================================
// MXR Phase 90
//   Four JFET-tuned first-order allpass stages swept by one LFO, mixed with the dry signal (two notches). The
//   original "script logo" has no feedback; the later "block logo" adds a feedback resistor for a sharper, more
//   vocal sweep - the SCRIPT switch picks which.
// ================================================================================================
class PedalPhase90 : public EffectBase
{
public:
    enum { kSpeed, kScript };
    std::vector<ParamSpec> params() const override
    {
        return { P("speed", "Speed", 0, 10, 4), T("script", "Script Mod", true) };
    }
    UILayout ui() const override
    {
        UILayout l;
        l.rows.push_back({ { { "PHASE 90", { "L:speed", "script" } } } });
        return l;
    }
    double tailSeconds() const override { return 0.02; }
    void prepare(double s, int mb) override { sr = s; maxBlock = mb; reset(); }
    void reset() override { for (auto& a : ap) a.reset(); lfo.reset(); fb[0] = fb[1] = 0.0f; }
    void process(float* const* io, int nch, int n) override
    {
        nch = chans(nch);
        lfo.setRate(logMap(p(kSpeed) * 0.1f, 0.08f, 9.0f), sr);
        const float feedback = pb(kScript) ? 0.0f : 0.42f;
        for (int i = 0; i < n; ++i)
        {
            // JFET resistance follows the LFO exponentially -> the sweep spends longer at the low end
            const float m = 0.5f + 0.5f * lfo.valueAt(LfoShape::Triangle, 0.0);
            lfo.advance();
            const float a = AP1::coef(logMap(m, 180.0f, 1900.0f), sr);
            for (int c = 0; c < nch; ++c)
            {
                const float x = io[c][i];
                float v = x + fb[c] * feedback;
                for (auto& s : ap) v = s.process(v, c, a);
                fb[c] = v;
                io[c][i] = (x + v) * 0.6f;
            }
        }
    }

private:
    AP1 ap[4];
    LFO lfo;
    float fb[2] {};
};

// ================================================================================================
// Electro-Harmonix Electric Mistress
//   SAD1024 bucket-brigade flanger: very short swept delay mixed with dry, with RATE, RANGE (sweep depth/centre)
//   and COLOR (regeneration). FILTER MATRIX stops the LFO so RANGE sets a fixed comb - the classic frozen flange.
// ================================================================================================
class PedalMistress : public EffectBase
{
public:
    enum { kRate, kRange, kColor, kMatrix };
    std::vector<ParamSpec> params() const override
    {
        return { P("rate", "Rate", 0, 10, 3), P("range", "Range", 0, 10, 6), P("color", "Color", 0, 10, 5), T("matrix", "Filter Matrix", false) };
    }
    UILayout ui() const override
    {
        UILayout l;
        l.rows.push_back({ { { "MISTRESS", { "L:rate", "L:range", "L:color", "matrix" } } } });
        return l;
    }
    double tailSeconds() const override { return 0.2; }
    void prepare(double s, int mb) override
    {
        sr = s; maxBlock = mb;
        bbd.prepare(sr, 20.0f, 9000.0f);
        reset();
    }
    void reset() override { bbd.reset(); lfo.reset(); fb[0] = fb[1] = 0.0f; }
    void process(float* const* io, int nch, int n) override
    {
        nch = chans(nch);
        lfo.setRate(logMap(p(kRate) * 0.1f, 0.03f, 4.0f), sr);
        const float range = p(kRange) * 0.1f;
        const float regen = 0.88f * p(kColor) * 0.1f;
        const bool frozen = pb(kMatrix);
        for (int i = 0; i < n; ++i)
        {
            const float m = frozen ? range * 2.0f - 1.0f : lfo.valueAt(LfoShape::Triangle, 0.0) * (0.3f + 0.7f * range);
            lfo.advance();
            const float ms = 0.25f + 2.2f * (0.5f + 0.5f * m) * (0.5f + range);
            const float d = (float) (sr * 0.001 * ms);
            for (int c = 0; c < nch; ++c)
            {
                const float x = io[c][i];
                bbd.write(x + fb[c] * regen, c);
                const float wet = bbd.read(d, c);
                fb[c] = shape::fastTanh(wet);
                io[c][i] = (x + wet) * 0.62f;
            }
        }
    }

private:
    BBDLine bbd;
    LFO lfo;
    float fb[2] {};
};

// ================================================================================================
// Shin-ei Uni-Vibe
//   Four phase stages with very different capacitors (15 nF, 220 nF, 470 pF, 4.7 nF) all tuned by light-
//   dependent resistors around one incandescent bulb. The bulb heats fast and cools slowly, so the sweep is
//   lopsided - that throb is the sound. CHORUS mixes with dry (phasey swirl); VIBRATO is wet only (pitch wobble).
// ================================================================================================
class PedalUniVibe : public EffectBase
{
public:
    enum { kSpeed, kIntensity, kVolume, kMode };
    std::vector<ParamSpec> params() const override
    {
        return { P("speed", "Speed", 0, 10, 4), P("intensity", "Intensity", 0, 10, 7), P("volume", "Volume", 0, 10, 5),
                 C("mode", "Mode", { "Chorus", "Vibrato" }, 0) };
    }
    UILayout ui() const override
    {
        UILayout l;
        l.rows.push_back({ { { "UNI-VIBE", { "L:speed", "L:intensity", "L:volume", "mode" } } } });
        return l;
    }
    double tailSeconds() const override { return 0.05; }
    void prepare(double s, int mb) override { sr = s; maxBlock = mb; heat = timeCoef(6.0f, sr); cool = timeCoef(55.0f, sr); reset(); }
    void reset() override { for (auto& a : ap) a.reset(); lfo.reset(); lamp = 0.0f; }
    void process(float* const* io, int nch, int n) override
    {
        nch = chans(nch);
        lfo.setRate(logMap(p(kSpeed) * 0.1f, 0.6f, 11.0f), sr);
        const float inten = p(kIntensity) * 0.1f;
        const bool vibrato = pi(kMode) == 1;
        const float out = levelKnob(p(kVolume)) * (vibrato ? 1.0f : 0.62f);
        static const double caps[4] { 15.0e-9, 220.0e-9, 470.0e-12, 4.7e-9 };
        for (int i = 0; i < n; ++i)
        {
            const float s = 0.5f + 0.5f * lfo.valueAt(LfoShape::Sine, 0.0);
            lfo.advance();
            const float drive = s * s;                                   // lamp power ~ V^2
            const float c = drive > lamp ? heat : cool;
            lamp = c * lamp + (1.0f - c) * drive;
            const float r = logMap(1.0f - lamp * inten, 7.0e3f, 7.0e3f * (1.0f + 30.0f * inten));   // LDR ohms
            float a[4];
            for (int k = 0; k < 4; ++k) a[k] = AP1::coef((float) (1.0 / (kTwoPi * r * caps[k] * 2.0)), sr);
            for (int ch = 0; ch < nch; ++ch)
            {
                const float x = io[ch][i];
                float v = x;
                for (int k = 0; k < 4; ++k) v = ap[k].process(v, ch, a[k]);
                io[ch][i] = (vibrato ? v : x + v) * out;
            }
        }
    }

private:
    AP1 ap[4];
    LFO lfo;
    float lamp = 0.0f, heat = 0.0f, cool = 0.0f;
};

// ================================================================================================
// OCR PRISM CHORUS (original)
//   True stereo tri-chorus: up to three clean (non-BBD, so no hiss) voices on LFOs 120 degrees apart, each
//   panned across the field, with WIDTH, a wet TONE filter, MIX, and a VIBRATO mode (wet only, pitch wobble).
// ================================================================================================
class PedalPrismChorus : public EffectBase
{
public:
    enum { kRate, kDepth, kVoices, kTone, kWidth, kMix, kMode };
    std::vector<ParamSpec> params() const override
    {
        return { P("rate", "Rate", 0.05f, 8, 0.7f, "Hz", 1.0f), P("depth", "Depth", 0, 100, 45, "%"), C("voices", "Voices", { "1", "2", "3" }, 2),
                 P("tone", "Tone", 1000, 16000, 9000, "Hz", 5000.0f), P("width", "Width", 0, 100, 80, "%"), P("mix", "Mix", 0, 100, 50, "%"),
                 C("mode", "Mode", { "Chorus", "Vibrato" }, 0) };
    }
    UILayout ui() const override
    {
        UILayout l;
        l.rows.push_back({ { { "CHORUS", { "L:rate", "L:depth", "voices", "mode" } }, { "OUTPUT", { "tone", "width", "L:mix" } } } });
        return l;
    }
    double tailSeconds() const override { return 0.05; }
    void prepare(double s, int mb) override
    {
        sr = s; maxBlock = mb;
        for (auto& d : dl) d.prepare((int) (sr * 0.04) + 8);
        mix.reset(sr, 30.0f);
        reset();
    }
    void reset() override { for (auto& d : dl) d.reset(); lfo.reset(); tone.reset(); }
    void process(float* const* io, int nch, int n) override
    {
        nch = chans(nch);
        lfo.setRate(p(kRate), sr);
        const int voices = clampv(pi(kVoices), 0, 2) + 1;
        const float depthMs = 0.2f + 4.0f * knob(p(kDepth));
        const float width = knob(p(kWidth));
        const bool vib = pi(kMode) == 1;
        tone.setup(FilterType::LowPass, sr, p(kTone), 0.6f);
        mix.setTarget(vib ? 1.0f : knob(p(kMix)));
        static const float pan[3] { 0.0f, -1.0f, 1.0f };
        for (int i = 0; i < n; ++i)
        {
            const float inL = io[0][i], inR = nch > 1 ? io[1][i] : inL;
            dl[0].push(inL); dl[1].push(inR);
            float wl = 0.0f, wr = 0.0f;
            for (int v = 0; v < voices; ++v)
            {
                const float m = lfo.valueAt(LfoShape::Sine, v / 3.0);
                const float d = (float) (sr * 0.001 * ((vib ? 3.0f : 9.0f) + depthMs * m));
                const float pv = voices == 1 ? 0.0f : pan[v] * width;
                const float yl = dl[0].read(d), yr = dl[1].read(d);
                wl += yl * (1.0f - std::max(0.0f, pv));
                wr += yr * (1.0f + std::min(0.0f, pv));
            }
            lfo.advance();
            const float norm = 1.0f / std::sqrt((float) voices);
            const float m = mix.next();
            wl = tone.process(wl * norm, 0);
            wr = tone.process(wr * norm, 1);
            if (nch > 1)
            {
                io[0][i] = inL * (1.0f - m) + wl * m;
                io[1][i] = inR * (1.0f - m) + wr * m;
            }
            else io[0][i] = inL * (1.0f - m) + 0.5f * (wl + wr) * m;
        }
    }

private:
    DelayLine dl[2];
    LFO lfo;
    SVF tone;
    Smoothed mix;
};

// ================================================================================================
// OCR VELVET TREMOLO (original)
//   Five tremolo circuits in one: OPTO (photocell, soft and lopsided), BIAS (tube bias wobble with a little
//   grit), HARMONIC (lows and highs pulse in opposite phase - the brownface sound), SQUARE (choppy, de-clicked)
//   and PAN (stereo auto-pan). Free rate or locked to the host tempo.
// ================================================================================================
class PedalVelvetTrem : public EffectBase
{
public:
    enum { kRate, kDepth, kShape, kSync, kDiv, kLevel };
    std::vector<ParamSpec> params() const override
    {
        return { P("rate", "Rate", 0.3f, 15, 4.5f, "Hz", 3.0f), P("depth", "Depth", 0, 100, 70, "%"),
                 C("shape", "Circuit", { "Opto", "Bias", "Harmonic", "Square", "Pan" }, 0), T("sync", "Sync", false),
                 C("div", "Division", noteDivisionNames(), 5), P("level", "Level", -12, 12, 0, "dB") };
    }
    UILayout ui() const override
    {
        UILayout l;
        l.rows.push_back({ { { "TREMOLO", { "L:rate", "L:depth", "shape" } }, { "TIME", { "sync", "div", "level" } } } });
        return l;
    }
    double tailSeconds() const override { return 0.02; }
    void prepare(double s, int mb) override
    {
        sr = s; maxBlock = mb;
        xo.setup(sr, 750.0f);
        opto = timeCoef(4.0f, sr); optoRel = timeCoef(18.0f, sr);
        sq = timeCoef(2.5f, sr);
        level.reset(sr, 30.0f);
        reset();
    }
    void reset() override { lfo.reset(); xo.reset(); cell = 0.0f; sqs = 0.0f; }
    void process(float* const* io, int nch, int n) override
    {
        nch = chans(nch);
        lfo.setRate(pb(kSync) ? syncedHz(bpm, pi(kDiv)) : p(kRate), sr);
        const float d = knob(p(kDepth));
        const int shp = clampv(pi(kShape), 0, 4);
        level.setTarget(dbToGain(p(kLevel)));
        for (int i = 0; i < n; ++i)
        {
            const float s = lfo.valueAt(LfoShape::Sine, 0.0);
            lfo.advance();
            const float lv = level.next();
            float gL = 1.0f, gR = 1.0f;
            switch (shp)
            {
                case 0:
                {
                    const float tgt = 0.5f + 0.5f * s;
                    const float c = tgt > cell ? opto : optoRel;
                    cell = c * cell + (1.0f - c) * tgt;
                    gL = gR = 1.0f - d * cell * cell;
                    break;
                }
                case 1: gL = gR = 1.0f - d * (0.5f + 0.5f * s); break;
                case 3:
                {
                    const float tgt = s > 0.0f ? 1.0f : 0.0f;
                    sqs = sq * sqs + (1.0f - sq) * tgt;
                    gL = gR = 1.0f - d * sqs;
                    break;
                }
                case 4:
                    gL = 1.0f - d * (0.5f + 0.5f * s);
                    gR = 1.0f - d * (0.5f - 0.5f * s);
                    break;
                default: break;
            }
            for (int c = 0; c < nch; ++c)
            {
                float x = io[c][i];
                if (shp == 2)
                {
                    float lo, hi;
                    xo.split(x, c, lo, hi);
                    x = lo * (1.0f - d * (0.5f + 0.5f * s)) + hi * (1.0f - d * (0.5f - 0.5f * s));
                }
                else if (shp == 1) x = shape::fastTanh(x * (c == 0 ? gL : gR) * 1.3f) / 1.3f;
                else x *= (c == 0 ? gL : gR);
                io[c][i] = x * lv;
            }
        }
    }

private:
    LFO lfo;
    LR4Crossover xo;
    float opto = 0.0f, optoRel = 0.0f, cell = 0.0f, sq = 0.0f, sqs = 0.0f;
    Smoothed level;
};

} // namespace fx
