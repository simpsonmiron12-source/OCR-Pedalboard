// OCR Pedalboard - overdrive, distortion and boost pedals.
// The models of real pedals follow the published schematics: the gain staging, the clipping element and where it
// sits, the filter corners set by the original resistor / capacitor values, and the taper of each pot. Every
// non-linear stage runs 4x oversampled. Knobs on the real-pedal models are 0..10 like the hardware.
#pragma once
#include "PedalDSP.h"

namespace fx {

using namespace fx::pedal;

// level knob 0..10 -> output gain (noon = unity after the pedal's own makeup)
inline float levelKnob(float k) { return dbToGain((clampv(k, 0.0f, 10.0f) - 5.0f) * 3.6f); }

// ================================================================================================
// Ibanez TS808 Tube Screamer
//   Non-inverting op-amp (JRC4558): gain = 1 + (51k + Drive 500k) / 4.7k, the 4.7k leg goes to ground through
//   0.047 uF (720 Hz high-pass -> the famous mid hump). Antiparallel 1N914s in the feedback loop with 51 pF in
//   parallel (the treble roll-off falls as drive rises). The op-amp adds the clean input back. Then the 1k /
//   0.22 uF filter (723 Hz) and the active tone control, and the volume pot.
// ================================================================================================
class PedalTS808 : public EffectBase
{
public:
    enum { kDrive, kTone, kLevel };
    std::vector<ParamSpec> params() const override
    {
        return { P("drive", "Overdrive", 0, 10, 5), P("tone", "Tone", 0, 10, 5), P("level", "Level", 0, 10, 5) };
    }
    UILayout ui() const override
    {
        UILayout l;
        l.rows.push_back({ { { "TS808", { "L:drive", "L:tone", "L:level" } } } });
        return l;
    }
    int latencySamples() const override { return stage.latency(); }
    void prepare(double s, int mb) override
    {
        sr = s; maxBlock = mb;
        stage.prepare(2, mb);
        osr = sr * 4.0;
        hp.setup(FilterType::HighPass, osr, 720.0f, 0.5f);
        inHp.setup(sr, 16.0f);
        reset();
    }
    void reset() override { stage.reset(); hp.reset(); fbLp.reset(); inHp.reset(); toneLp.reset(); toneShelf.reset(); fixedLp.reset(); }
    void process(float* const* io, int nch, int n) override
    {
        nch = chans(nch);
        const float d = p(kDrive) * 0.1f;
        const float rd = 500.0f * d * d;                        // audio-taper pot (kOhm)
        const float gain = 1.0f + (51.0f + rd) / 4.7f;
        const float fbHz = (float) std::min(osr * 0.45, 1.0 / (kTwoPi * (51.0e3 + rd * 1.0e3) * 51.0e-12));
        fbLp.setup(FilterType::LowPass, osr, fbHz, 0.55f);
        const float t = p(kTone) * 0.1f;
        fixedLp.setup(sr, 723.0f * 1.9f);
        toneLp.setup(FilterType::LowPass, sr, logMap(t, 900.0f, 7000.0f), 0.55f);
        toneShelf.setup(FilterType::HighShelf, sr, 2400.0f, 0.6f, (t - 0.5f) * 8.0f);
        const float out = levelKnob(p(kLevel)) * 0.62f;
        for (int c = 0; c < nch; ++c) for (int i = 0; i < n; ++i) io[c][i] = inHp.hp(io[c][i], c);
        stage.run(io, nch, n, [&](float* u, int len, int c) {
            for (int i = 0; i < len; ++i)
            {
                const float x = u[i];
                const float v = fbLp.process(hp.process(x, c) * gain, c);
                u[i] = x + curve::feedbackDiode(v);
            }
        });
        for (int c = 0; c < nch; ++c)
            for (int i = 0; i < n; ++i)
            {
                float y = fixedLp.lp(io[c][i], c) * 0.55f + io[c][i] * 0.45f;
                y = toneShelf.process(toneLp.process(y, c), c);
                io[c][i] = y * out;
            }
    }

private:
    OSStage stage;
    double osr = 192000.0;
    SVF hp, fbLp, toneLp, toneShelf;
    OnePole inHp, fixedLp;
};

// ================================================================================================
// Klon Centaur
//   Dual-gang gain pot: as the clipped path comes up, the clean path goes down (but never away). The clipped
//   path is high-passed, gained up to ~40 dB and hits 1N34A germanium diodes to ground. Both paths are summed,
//   then the active treble control and a buffered output that runs on an 18 V charge pump (lots of headroom).
// ================================================================================================
class PedalKlon : public EffectBase
{
public:
    enum { kGain, kTreble, kOutput };
    std::vector<ParamSpec> params() const override
    {
        return { P("gain", "Gain", 0, 10, 3), P("treble", "Treble", 0, 10, 5), P("output", "Output", 0, 10, 5) };
    }
    UILayout ui() const override
    {
        UILayout l;
        l.rows.push_back({ { { "CENTAUR", { "L:gain", "L:treble", "L:output" } } } });
        return l;
    }
    int latencySamples() const override { return stage.latency(); }
    void prepare(double s, int mb) override
    {
        sr = s; maxBlock = mb;
        stage.prepare(2, mb);
        osr = sr * 4.0;
        clipHp.setup(FilterType::HighPass, osr, 400.0f, 0.6f);
        clipLp.setup(FilterType::LowPass, osr, 6500.0f, 0.6f);
        cleanHp.setup(sr, 30.0f);
        reset();
    }
    void reset() override { stage.reset(); clipHp.reset(); clipLp.reset(); cleanHp.reset(); treble.reset(); }
    void process(float* const* io, int nch, int n) override
    {
        nch = chans(nch);
        const float g = p(kGain) * 0.1f;
        const float clipGain = 2.0f + 120.0f * g * g;
        const float cleanAmt = 1.0f - 0.82f * g;
        treble.setup(FilterType::HighShelf, sr, 1400.0f, 0.65f, (p(kTreble) - 5.0f) * 2.6f);
        const float out = levelKnob(p(kOutput)) * 0.8f;
        for (int c = 0; c < nch; ++c) for (int i = 0; i < n; ++i) io[c][i] = cleanHp.hp(io[c][i], c);
        stage.run(io, nch, n, [&](float* u, int len, int c) {
            for (int i = 0; i < len; ++i)
            {
                const float x = u[i];
                const float clipped = curve::germanium(clipLp.process(clipHp.process(x, c) * clipGain, c)) * 1.3f;
                const float sum = x * cleanAmt * (1.0f + 1.5f * g) + clipped;
                u[i] = shape::kneeClip(sum * 0.5f, 0.3f) * 2.0f;          // 18 V headroom: barely there
            }
        });
        for (int c = 0; c < nch; ++c) for (int i = 0; i < n; ++i) io[c][i] = treble.process(io[c][i], c) * out;
    }

private:
    OSStage stage;
    double osr = 192000.0;
    SVF clipHp, clipLp, treble;
    OnePole cleanHp;
};

// ================================================================================================
// ProCo RAT
//   LM308 op-amp, gain = 1 + 100k*Dist / (560R + 4.7 uF  ||  47R + 2.2 uF): two legs, so gain rises with
//   frequency (60 Hz and 1.5 kHz corners). The slow LM308 loses bandwidth as gain goes up. 1k into 1N914s to
//   ground (hard clip), then the FILTER: 1.5k + 100k pot into 3.3 nF (clockwise = darker), and volume.
// ================================================================================================
class PedalRAT : public EffectBase
{
public:
    enum { kDist, kFilter, kVolume };
    std::vector<ParamSpec> params() const override
    {
        return { P("dist", "Distortion", 0, 10, 5), P("filter", "Filter", 0, 10, 4), P("volume", "Volume", 0, 10, 5) };
    }
    UILayout ui() const override
    {
        UILayout l;
        l.rows.push_back({ { { "RAT", { "L:dist", "L:filter", "L:volume" } } } });
        return l;
    }
    int latencySamples() const override { return stage.latency(); }
    void prepare(double s, int mb) override
    {
        sr = s; maxBlock = mb;
        stage.prepare(2, mb);
        osr = sr * 4.0;
        leg1.setup(osr, 60.0f);
        leg2.setup(osr, 1500.0f);
        inHp.setup(sr, 20.0f);
        reset();
    }
    void reset() override { stage.reset(); leg1.reset(); leg2.reset(); gbw.reset(); inHp.reset(); filt.reset(); }
    void process(float* const* io, int nch, int n) override
    {
        nch = chans(nch);
        const float d = p(kDist) * 0.1f;
        const float r = 100.0f * d * d * d * 0.9f + 100.0f * d * 0.1f;   // log pot (kOhm)
        const float g1 = r * 1000.0f / 560.0f, g2 = r * 1000.0f / 47.0f;
        const float bw = clampv(1.0e6f / (1.0f + g1 * 0.08f + g2 * 0.02f), 2500.0f, (float) (osr * 0.45));
        gbw.setup(FilterType::LowPass, osr, bw, 0.6f);
        const float f = p(kFilter) * 0.1f;
        filt.setup(sr, (float) std::min(sr * 0.45, 1.0 / (kTwoPi * (1.5e3 + 100.0e3 * f * f) * 3.3e-9)));
        const float out = levelKnob(p(kVolume)) * 0.55f;
        for (int c = 0; c < nch; ++c) for (int i = 0; i < n; ++i) io[c][i] = inHp.hp(io[c][i], c);
        stage.run(io, nch, n, [&](float* u, int len, int c) {
            for (int i = 0; i < len; ++i)
            {
                const float x = u[i];
                float v = x + leg1.hp(x, c) * g1 * 0.02f + leg2.hp(x, c) * g2 * 0.02f;
                v = gbw.process(v, c);
                v = shape::fastTanh(v * 0.22f) * 4.5f;                    // op-amp rails (9 V)
                u[i] = curve::shuntDiode(v, 0.6f, 4.0f);
            }
        });
        for (int c = 0; c < nch; ++c) for (int i = 0; i < n; ++i) io[c][i] = filt.lp(io[c][i], c) * out;
    }

private:
    OSStage stage;
    double osr = 192000.0;
    OnePole leg1, leg2, inHp, filt;
    SVF gbw;
};

// ================================================================================================
// Boss DS-1 Distortion
//   Transistor booster (+ ~20 dB, rounds the attack), op-amp gain stage set by DIST, 1N4148 hard clipping to
//   ground, then the passive TONE: a lowpass and a highpass blended (mid scoop near 500 Hz-1 kHz), level.
// ================================================================================================
class PedalDS1 : public EffectBase
{
public:
    enum { kTone, kLevel, kDist };
    std::vector<ParamSpec> params() const override
    {
        return { P("tone", "Tone", 0, 10, 5), P("level", "Level", 0, 10, 5), P("dist", "Dist", 0, 10, 5) };
    }
    UILayout ui() const override
    {
        UILayout l;
        l.rows.push_back({ { { "DS-1", { "L:tone", "L:level", "L:dist" } } } });
        return l;
    }
    int latencySamples() const override { return stage.latency(); }
    void prepare(double s, int mb) override
    {
        sr = s; maxBlock = mb;
        stage.prepare(2, mb);
        osr = sr * 4.0;
        boostHp.setup(osr, 90.0f);
        opHp.setup(osr, 330.0f);
        opLp.setup(FilterType::LowPass, osr, 7200.0f, 0.6f);
        tone.setup(sr, 560.0f, 1100.0f);
        reset();
    }
    void reset() override { stage.reset(); boostHp.reset(); opHp.reset(); opLp.reset(); tone.reset(); }
    void process(float* const* io, int nch, int n) override
    {
        nch = chans(nch);
        const float d = p(kDist) * 0.1f;
        const float gain = 1.0f + 70.0f * d * d + 6.0f * d;
        const float t = p(kTone) * 0.1f;
        const float out = levelKnob(p(kLevel)) * 0.6f;
        stage.run(io, nch, n, [&](float* u, int len, int c) {
            for (int i = 0; i < len; ++i)
            {
                float v = curve::transistor(boostHp.hp(u[i], c) * 6.0f, 0.15f);
                v = opLp.process(opHp.hp(v, c) * gain + v * 0.3f, c);
                u[i] = curve::shuntDiode(shape::fastTanh(v * 0.2f) * 4.5f, 0.6f, 5.0f);
            }
        });
        for (int c = 0; c < nch; ++c) for (int i = 0; i < n; ++i) io[c][i] = tone.process(io[c][i], c, t) * out;
    }

private:
    OSStage stage;
    double osr = 192000.0;
    OnePole boostHp, opHp;
    SVF opLp;
    ScoopTone tone;
};

// ================================================================================================
// Boss BD-2 Blues Driver
//   Two cascaded discrete op-amp stages, each with its own diode pair - so it goes from glassy clean through
//   amp-like crunch to fuzzy. The bass is kept (low input corner), the treble rounded between stages. Tone is a
//   wide shelving control. Very touch-sensitive.
// ================================================================================================
class PedalBD2 : public EffectBase
{
public:
    enum { kLevel, kTone, kGain };
    std::vector<ParamSpec> params() const override
    {
        return { P("level", "Level", 0, 10, 5), P("tone", "Tone", 0, 10, 5), P("gain", "Gain", 0, 10, 4) };
    }
    UILayout ui() const override
    {
        UILayout l;
        l.rows.push_back({ { { "BD-2", { "L:level", "L:tone", "L:gain" } } } });
        return l;
    }
    int latencySamples() const override { return stage.latency(); }
    void prepare(double s, int mb) override
    {
        sr = s; maxBlock = mb;
        stage.prepare(2, mb);
        osr = sr * 4.0;
        hp1.setup(osr, 45.0f); hp2.setup(osr, 110.0f);
        lp1.setup(FilterType::LowPass, osr, 6000.0f, 0.6f);
        lp2.setup(FilterType::LowPass, osr, 5200.0f, 0.6f);
        reset();
    }
    void reset() override { stage.reset(); hp1.reset(); hp2.reset(); lp1.reset(); lp2.reset(); tone.reset(); }
    void process(float* const* io, int nch, int n) override
    {
        nch = chans(nch);
        const float g = p(kGain) * 0.1f;
        const float g1 = 1.0f + 28.0f * g * g, g2 = 1.0f + 22.0f * g * g * g + 2.0f * g;
        tone.setup(FilterType::HighShelf, sr, 1200.0f, 0.5f, (p(kTone) - 5.0f) * 2.8f);
        const float out = levelKnob(p(kLevel)) * 0.3f;
        stage.run(io, nch, n, [&](float* u, int len, int c) {
            for (int i = 0; i < len; ++i)
            {
                float v = lp1.process(hp1.hp(u[i], c) * g1, c);
                v = v > 0.0f ? curve::feedbackDiode(v, 0.6f) : curve::feedbackDiode(v, 0.5f);
                v = lp2.process(hp2.hp(v, c) * g2 * 2.0f, c);
                u[i] = curve::shuntDiode(v, 0.65f, 2.2f) * 1.1f;
            }
        });
        for (int c = 0; c < nch; ++c) for (int i = 0; i < n; ++i) io[c][i] = tone.process(io[c][i], c) * out;
    }

private:
    OSStage stage;
    double osr = 192000.0;
    OnePole hp1, hp2;
    SVF lp1, lp2, tone;
};

// ================================================================================================
// OCR ROYAL BOOST (original)
//   Clean boost up to +24 dB through a JFET-style stage whose even-harmonic "colour" you can dial from zero
//   (transparent) to a warm push, with active bass / treble shelves and a BRIGHT switch for dark amps.
// ================================================================================================
class PedalRoyalBoost : public EffectBase
{
public:
    enum { kBoost, kBass, kTreble, kColour, kBright };
    std::vector<ParamSpec> params() const override
    {
        return { P("boost", "Boost", 0, 24, 6, "dB"), P("bass", "Bass", -12, 12, 0, "dB"), P("treble", "Treble", -12, 12, 0, "dB"),
                 P("colour", "Colour", 0, 100, 25, "%"), T("bright", "Bright", false) };
    }
    UILayout ui() const override
    {
        UILayout l;
        l.rows.push_back({ { { "BOOST", { "L:boost", "colour", "bright" } }, { "EQ", { "bass", "treble" } } } });
        return l;
    }
    int latencySamples() const override { return stage.latency(); }
    void prepare(double s, int mb) override
    {
        sr = s; maxBlock = mb;
        stage.prepare(1, mb);
        gain.reset(sr, 30.0f);
        reset();
    }
    void reset() override { stage.reset(); eq.reset(); bright.reset(); }
    void process(float* const* io, int nch, int n) override
    {
        nch = chans(nch);
        eq.setup(sr, p(kBass), 0.0f, 800.0f, p(kTreble), 110.0f, 3500.0f);
        bright.setup(FilterType::HighShelf, sr, 6000.0f, 0.7f, pb(kBright) ? 5.0f : 0.0f);
        const float col = knob(p(kColour));
        gain.setTarget(dbToGain(p(kBoost)));
        stage.run(io, nch, n, [&](float* u, int len, int) {
            for (int i = 0; i < len; ++i)
            {
                const float x = u[i];
                const float warm = shape::triode(x * (0.6f + 2.0f * col), 0.25f) / (0.6f + 2.0f * col);
                u[i] = x + (warm - x) * col;
            }
        });
        for (int i = 0; i < n; ++i)
        {
            const float g = gain.next();
            for (int c = 0; c < nch; ++c) io[c][i] = bright.process(eq.process(io[c][i], c), c) * g;
        }
    }

private:
    OSStage stage;
    ThreeBand eq;
    SVF bright;
    Smoothed gain;
};

// ================================================================================================
// OCR SOVEREIGN DRIVE (original)
//   Four classic overdrive voices in one 4x-oversampled pedal - SCREAMER (feedback diodes + mid hump),
//   TRANSPARENT (clean + germanium sum), CRUNCH (cascaded, amp-like) and LED (open, loud) - plus a real 3-band
//   EQ with a sweepable mid, presence, and a clean BLEND so you keep your pick attack at any gain.
// ================================================================================================
class PedalSovereign : public EffectBase
{
public:
    enum { kGain, kVoice, kBass, kMid, kMidFreq, kTreble, kPresence, kBlend, kLevel };
    std::vector<ParamSpec> params() const override
    {
        return { P("gain", "Gain", 0, 100, 45, "%"), C("voice", "Voice", { "Screamer", "Transparent", "Crunch", "LED" }, 0),
                 P("bass", "Bass", -12, 12, 0, "dB"), P("mid", "Mid", -12, 12, 2, "dB"), P("midfreq", "Mid Freq", 300, 3000, 800, "Hz", 900.0f),
                 P("treble", "Treble", -12, 12, 0, "dB"), P("presence", "Presence", 0, 100, 40, "%"), P("blend", "Clean Blend", 0, 100, 0, "%"),
                 P("level", "Level", -24, 12, 0, "dB") };
    }
    UILayout ui() const override
    {
        UILayout l;
        l.rows.push_back({ { { "DRIVE", { "L:gain", "voice", "blend", "L:level" } }, { "EQ", { "bass", "mid", "midfreq", "treble", "presence" } } } });
        return l;
    }
    int latencySamples() const override { return stage.latency(); }
    void prepare(double s, int mb) override
    {
        sr = s; maxBlock = mb;
        stage.prepare(2, mb);
        osr = sr * 4.0;
        mixer.prepare(sr);
        reset();
    }
    void reset() override { stage.reset(); hp.reset(); lp.reset(); hp2.reset(); eq.reset(); pres.reset(); }
    void process(float* const* io, int nch, int n) override
    {
        nch = chans(nch);
        const float g = knob(p(kGain));
        const int voice = clampv(pi(kVoice), 0, 3);
        static const float hpHz[4] { 700.0f, 300.0f, 160.0f, 400.0f };
        hp.setup(FilterType::HighPass, osr, hpHz[voice], 0.55f);
        hp2.setup(FilterType::HighPass, osr, 120.0f, 0.6f);
        lp.setup(FilterType::LowPass, osr, 6500.0f - 2500.0f * g, 0.6f);
        eq.setup(sr, p(kBass), p(kMid), p(kMidFreq), p(kTreble));
        pres.setup(FilterType::HighShelf, sr, 4500.0f, 0.7f, (knob(p(kPresence)) - 0.4f) * 10.0f);
        static const float makeup[4] { 0.6f, 0.75f, 0.42f, 0.32f };
        mixer.set(100.0f - p(kBlend), p(kLevel));
        const float gain = 1.0f + 140.0f * g * g + 8.0f * g;
        stage.saveDry(io, nch, n);
        stage.run(io, nch, n, [&](float* u, int len, int c) {
            for (int i = 0; i < len; ++i)
            {
                const float x = u[i];
                float y;
                switch (voice)
                {
                    case 0: y = x + curve::feedbackDiode(lp.process(hp.process(x, c) * gain, c)); break;
                    case 1: y = x * (1.0f - 0.7f * g) * 1.6f + curve::germanium(lp.process(hp.process(x, c) * gain * 0.6f, c)) * 1.4f; break;
                    case 2:
                    {
                        float v = curve::feedbackDiode(hp.process(x, c) * (1.0f + gain * 0.25f), 0.6f);
                        v = lp.process(hp2.process(v, c) * (1.0f + gain * 0.2f), c);
                        y = curve::transistor(v, 0.12f) * 1.3f;
                        break;
                    }
                    default: y = curve::led(lp.process(hp.process(x, c) * gain, c)) * 0.9f; break;
                }
                u[i] = y * makeup[voice];
            }
        });
        for (int i = 0; i < n; ++i)
        {
            mixer.tick();
            for (int c = 0; c < nch; ++c)
            {
                const float wet = pres.process(eq.process(io[c][i], c), c);
                io[c][i] = mixer.apply(stage.dry(c, i), wet);
            }
        }
    }

private:
    OSStage stage;
    double osr = 192000.0;
    SVF hp, lp, hp2, pres;
    ThreeBand eq;
    MixStage mixer;
};

// ================================================================================================
// OCR MONARCH HIGH GAIN (original)
//   A high-gain amp channel in a pedal: TIGHT pre-filter, three cascaded tube-like gain stages with interstage
//   filtering, a post-gain 3-band EQ, and a built-in noise gate that listens to the input (before the gain),
//   so the gate closes cleanly without chopping sustain.
// ================================================================================================
class PedalMonarch : public EffectBase
{
public:
    enum { kGain, kTight, kBass, kMid, kTreble, kGate, kLevel };
    std::vector<ParamSpec> params() const override
    {
        return { P("gain", "Gain", 0, 100, 65, "%"), P("tight", "Tight", 40, 500, 140, "Hz", 150.0f), P("bass", "Bass", -12, 12, 1, "dB"),
                 P("mid", "Mid", -12, 12, -2, "dB"), P("treble", "Treble", -12, 12, 1, "dB"), P("gate", "Gate", -90, -30, -70, "dB"),
                 P("level", "Level", -24, 12, 0, "dB") };
    }
    UILayout ui() const override
    {
        UILayout l;
        l.rows.push_back({ { { "GAIN", { "L:gain", "tight", "gate", "L:level" } }, { "EQ", { "bass", "mid", "treble" } } } });
        return l;
    }
    int latencySamples() const override { return stage.latency(); }
    void prepare(double s, int mb) override
    {
        sr = s; maxBlock = mb;
        stage.prepare(2, mb);
        osr = sr * 4.0;
        ilp1.setup(FilterType::LowPass, osr, 7000.0f, 0.6f);
        ilp2.setup(FilterType::LowPass, osr, 5500.0f, 0.6f);
        ihp2.setup(osr, 160.0f); ihp3.setup(osr, 90.0f);
        env.setup(0.5f, 120.0f, sr);
        level.reset(sr, 30.0f);
        gateGain.reset(sr, 15.0f);
        for (auto& b : gateBuf) b.assign((size_t) mb, 1.0f);
        gateDelay.prepare(256);
        reset();
    }
    void reset() override { stage.reset(); tight.reset(); ilp1.reset(); ilp2.reset(); ihp2.reset(); ihp3.reset(); eq.reset(); env.reset(); gateDelay.reset(); open = 0.0f; }
    void process(float* const* io, int nch, int n) override
    {
        nch = chans(nch);
        const float g = knob(p(kGain));
        tight.setup(FilterType::HighPass, osr, p(kTight), 0.7f);
        eq.setup(sr, p(kBass), p(kMid), 650.0f, p(kTreble), 100.0f, 2800.0f);
        const float thr = dbToGain(p(kGate));
        const bool gateOn = p(kGate) > -89.5f;
        // gate decision from the clean input (before the gain), applied after - latency-aligned by OSStage dry delay
        for (int i = 0; i < n; ++i)
        {
            float a = 0.0f;
            for (int c = 0; c < nch; ++c) a = std::max(a, std::fabs(io[c][i]));
            const float e = env.process(a);
            if (e > thr * 1.6f) open = 1.0f; else if (e < thr) open = 0.0f;
            gateGain.setTarget(gateOn ? open : 1.0f);
            gateBuf[0][(size_t) i] = gateGain.next();
        }
        const float g1 = 2.0f + 30.0f * g, g2 = 1.0f + 14.0f * g, g3 = 1.0f + 6.0f * g;
        level.setTarget(dbToGain(p(kLevel)) * 0.15f);
        stage.run(io, nch, n, [&](float* u, int len, int c) {
            for (int i = 0; i < len; ++i)
            {
                float v = tight.process(u[i], c) * g1;
                v = shape::triode(v, 0.2f);
                v = ilp1.process(ihp2.hp(v, c) * g2, c);
                v = shape::triode(v, -0.15f);
                v = ilp2.process(ihp3.hp(v, c) * g3, c);
                u[i] = shape::pentode(v, 0.05f);
            }
        });
        for (int i = 0; i < n; ++i)
        {
            const float gg = gateDelay.process(gateBuf[0][(size_t) i], 0, stage.latency());
            const float lv = level.next();
            for (int c = 0; c < nch; ++c) io[c][i] = eq.process(io[c][i], c) * lv * gg;
        }
    }

private:
    OSStage stage;
    double osr = 192000.0;
    SVF tight, ilp1, ilp2;
    OnePole ihp2, ihp3;
    ThreeBand eq;
    EnvFollower env;
    Smoothed level, gateGain;
    DryDelay gateDelay;
    std::vector<float> gateBuf[1];
    float open = 0.0f;
};

} // namespace fx
