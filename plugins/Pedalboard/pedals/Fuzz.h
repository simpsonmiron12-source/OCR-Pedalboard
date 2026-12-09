// OCR Pedalboard - fuzz pedals.
#pragma once
#include "Drives.h"

namespace fx {

using namespace fx::pedal;

// ================================================================================================
// Dallas Arbiter Fuzz Face
//   Two PNP germanium transistors in shunt-series feedback; FUZZ is the 1k pot bypassing Q2's emitter (gain),
//   VOLUME the output pot. Its very low input impedance is why rolling back the guitar volume cleans it up:
//   GUITAR VOL models that, and BIAS moves Q2's collector voltage (cold and sputtery <-> warm and smooth).
// ================================================================================================
class PedalFuzzFace : public EffectBase
{
public:
    enum { kFuzz, kVolume, kGuitar, kBias };
    std::vector<ParamSpec> params() const override
    {
        return { P("fuzz", "Fuzz", 0, 10, 8), P("volume", "Volume", 0, 10, 5), P("guitar", "Guitar Vol", 0, 10, 10),
                 P("bias", "Bias", 0, 100, 55, "%") };
    }
    UILayout ui() const override
    {
        UILayout l;
        l.rows.push_back({ { { "FUZZ FACE", { "L:fuzz", "L:volume" } }, { "MODS", { "guitar", "bias" } } } });
        return l;
    }
    int latencySamples() const override { return stage.latency(); }
    void prepare(double s, int mb) override
    {
        sr = s; maxBlock = mb;
        stage.prepare(2, mb);
        osr = sr * 4.0;
        inHp.setup(osr, 70.0f);
        mid.setup(osr, 120.0f);
        lp.setup(FilterType::LowPass, osr, 6800.0f, 0.55f);
        outHp.setup(sr, 40.0f);
        reset();
    }
    void reset() override { stage.reset(); inHp.reset(); mid.reset(); lp.reset(); outHp.reset(); }
    void process(float* const* io, int nch, int n) override
    {
        nch = chans(nch);
        const float f = p(kFuzz) * 0.1f;
        const float gv = p(kGuitar) * 0.1f;
        const float inG = gv * gv * (0.6f + 0.4f * gv);                       // the guitar pot into ~8k input
        const float gain = 4.0f + 90.0f * std::pow(f, 1.3f);
        const float bias = (knob(p(kBias)) - 0.5f) * 0.9f;                    // Q2 operating point
        const float sputter = std::max(0.0f, 0.35f - knob(p(kBias))) * 0.6f;  // starved: dead zone
        const float out = levelKnob(p(kVolume)) * 0.08f;
        stage.run(io, nch, n, [&](float* u, int len, int c) {
            for (int i = 0; i < len; ++i)
            {
                float v = inHp.hp(u[i], c) * inG * 14.0f;
                v = curve::transistor(v, 0.08f);                              // Q1
                v = mid.hp(v, c) * gain;
                v = curve::transistor(v * 0.35f, -0.25f + bias) * 1.4f;      // Q2 (the asymmetric one)
                v = curve::gate(v, sputter);
                u[i] = lp.process(v, c);
            }
        });
        for (int c = 0; c < nch; ++c) for (int i = 0; i < n; ++i) io[c][i] = outHp.hp(io[c][i], c) * out;
    }

private:
    OSStage stage;
    double osr = 192000.0;
    OnePole inHp, mid, outHp;
    SVF lp;
};

// ================================================================================================
// Electro-Harmonix Big Muff Pi (1973 "Ram's Head")
//   Input booster, two clipping stages (silicon diodes in each stage's feedback, small caps roll off the fizz),
//   the passive tone stack - a 39k/10 nF lowpass blended against a 22k/4 nF highpass, giving the deep mid scoop
//   near 1 kHz - and a recovery stage into VOLUME. SUSTAIN sets the gain into the clippers.
// ================================================================================================
class PedalBigMuff : public EffectBase
{
public:
    enum { kVolume, kTone, kSustain };
    std::vector<ParamSpec> params() const override
    {
        return { P("volume", "Volume", 0, 10, 5), P("tone", "Tone", 0, 10, 5), P("sustain", "Sustain", 0, 10, 7) };
    }
    UILayout ui() const override
    {
        UILayout l;
        l.rows.push_back({ { { "BIG MUFF", { "L:volume", "L:tone", "L:sustain" } } } });
        return l;
    }
    int latencySamples() const override { return stage.latency(); }
    void prepare(double s, int mb) override
    {
        sr = s; maxBlock = mb;
        stage.prepare(2, mb);
        osr = sr * 4.0;
        hp0.setup(osr, 90.0f); hp1.setup(osr, 110.0f); hp2.setup(osr, 110.0f);
        lp1.setup(FilterType::LowPass, osr, 4800.0f, 0.55f);
        lp2.setup(FilterType::LowPass, osr, 4200.0f, 0.55f);
        tone.setup(sr, 408.0f, 1800.0f);
        reset();
    }
    void reset() override { stage.reset(); hp0.reset(); hp1.reset(); hp2.reset(); lp1.reset(); lp2.reset(); tone.reset(); }
    void process(float* const* io, int nch, int n) override
    {
        nch = chans(nch);
        const float s = p(kSustain) * 0.1f;
        const float g = 2.0f + 60.0f * s * s;
        const float t = p(kTone) * 0.1f;
        const float out = levelKnob(p(kVolume)) * 0.65f;
        stage.run(io, nch, n, [&](float* u, int len, int c) {
            for (int i = 0; i < len; ++i)
            {
                float v = curve::transistor(hp0.hp(u[i], c) * 8.0f, 0.1f) * 1.2f;           // input booster
                v = lp1.process(curve::feedbackDiode(hp1.hp(v, c) * g, 0.5f), c);          // clipper 1
                v = lp2.process(curve::feedbackDiode(hp2.hp(v, c) * 18.0f, 0.5f), c);      // clipper 2
                u[i] = v;
            }
        });
        for (int c = 0; c < nch; ++c)
            for (int i = 0; i < n; ++i) io[c][i] = shape::fastTanh(tone.process(io[c][i], c, t) * 2.2f) * 0.45f * out;   // recovery
    }

private:
    OSStage stage;
    double osr = 192000.0;
    OnePole hp0, hp1, hp2;
    SVF lp1, lp2;
    ScoopTone tone;
};

// ================================================================================================
// OCR OCTAVE CROWN (original)
//   Octave fuzz that tracks cleanly: the octave-up comes from a full-wave rectifier ahead of the fuzz (blendable
//   instead of all-or-nothing), the sub octave from a flip-flop locked to the band-limited fundamental and
//   shaped by your playing envelope, plus a clean BLEND to keep the note's body.
// ================================================================================================
class PedalOctaveFuzz : public EffectBase
{
public:
    enum { kFuzz, kUp, kSub, kTone, kBlend, kLevel };
    std::vector<ParamSpec> params() const override
    {
        return { P("fuzz", "Fuzz", 0, 100, 70, "%"), P("up", "Octave Up", 0, 100, 60, "%"), P("sub", "Sub", 0, 100, 0, "%"),
                 P("tone", "Tone", 0, 100, 55, "%"), P("blend", "Clean Blend", 0, 100, 0, "%"), P("level", "Level", -24, 12, 0, "dB") };
    }
    UILayout ui() const override
    {
        UILayout l;
        l.rows.push_back({ { { "FUZZ", { "L:fuzz", "tone", "L:level" } }, { "OCTAVES", { "up", "sub", "blend" } } } });
        return l;
    }
    int latencySamples() const override { return stage.latency(); }
    void prepare(double s, int mb) override
    {
        sr = s; maxBlock = mb;
        stage.prepare(2, mb);
        osr = sr * 4.0;
        inHp.setup(osr, 80.0f);
        dcHp.setup(osr, 30.0f);
        track.setup(FilterType::LowPass, sr, 320.0f, 0.7f);
        subLp.setup(FilterType::LowPass, sr, 900.0f, 0.6f);
        env.setup(2.0f, 90.0f, sr);
        mixer.prepare(sr);
        for (auto& b : subBuf) b.assign((size_t) mb, 0.0f);
        reset();
    }
    void reset() override
    {
        stage.reset(); inHp.reset(); dcHp.reset(); track.reset(); subLp.reset(); toneLp.reset(); env.reset();
        for (int c = 0; c < kMaxChannels; ++c) { flip[c] = 1.0f; last[c] = 0.0f; }
    }
    void process(float* const* io, int nch, int n) override
    {
        nch = chans(nch);
        const float f = knob(p(kFuzz));
        const float gain = 3.0f + 200.0f * f * f;
        const float up = knob(p(kUp)), sub = knob(p(kSub));
        toneLp.setup(FilterType::LowPass, sr, logMap(knob(p(kTone)), 900.0f, 9000.0f), 0.6f);
        mixer.set(100.0f - p(kBlend), p(kLevel));
        // sub octave (base rate, before the fuzz): flip-flop on rising zero crossings of the fundamental
        for (int i = 0; i < n; ++i)
        {
            float a = 0.0f;
            for (int c = 0; c < nch; ++c) a = std::max(a, std::fabs(io[c][i]));
            const float e = env.process(a);
            for (int c = 0; c < nch; ++c)
            {
                const float fund = track.process(io[c][i], c);
                if (last[c] <= 0.0f && fund > 0.0f) flip[c] = -flip[c];
                last[c] = fund;
                subBuf[c][(size_t) i] = subLp.process(flip[c] * e * 2.5f, c) * sub;
            }
        }
        stage.saveDry(io, nch, n);
        stage.run(io, nch, n, [&](float* u, int len, int c) {
            for (int i = 0; i < len; ++i)
            {
                const float x = inHp.hp(u[i], c);
                const float oct = dcHp.hp(std::fabs(x) * 2.0f, c);
                const float v = x * (1.0f - up * 0.8f) + oct * up * 1.4f;
                u[i] = shape::fastTanh(v * gain) * 0.16f;
            }
        });
        for (int i = 0; i < n; ++i)
        {
            mixer.tick();
            for (int c = 0; c < nch; ++c)
            {
                const float wet = toneLp.process(io[c][i] + subDelay.process(subBuf[c][(size_t) i], c, stage.latency()) * 0.5f, c);
                io[c][i] = mixer.apply(stage.dry(c, i), wet);
            }
        }
    }

private:
    OSStage stage;
    double osr = 192000.0;
    OnePole inHp, dcHp;
    SVF track, subLp, toneLp;
    EnvFollower env;
    MixStage mixer;
    DryDelay subDelay;
    std::vector<float> subBuf[kMaxChannels];
    float flip[kMaxChannels] { 1.0f, 1.0f }, last[kMaxChannels] {};

public:
    PedalOctaveFuzz() { subDelay.prepare(256); }
};

} // namespace fx
