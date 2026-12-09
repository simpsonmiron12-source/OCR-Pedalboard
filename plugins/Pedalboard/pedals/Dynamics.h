// OCR Pedalboard - compressors and noise gate.
#pragma once
#include "PedalDSP.h"

namespace fx {

using namespace fx::pedal;

// ================================================================================================
// MXR Dyna Comp (CA3080 OTA)
//   The OTA's gain is pulled down by a rectified envelope of the signal it is making (feedback detection), with a
//   quick attack and a long, breathing release - the "squish" and the soft attack spike country and funk players
//   love. SENSITIVITY drives the OTA harder; the OTA itself adds a little soft distortion and rolls off the top.
//   BLEND (a common mod) mixes the clean signal back in.
// ================================================================================================
class PedalDynaComp : public EffectBase
{
public:
    enum { kOutput, kSens, kBlend };
    std::vector<ParamSpec> params() const override
    {
        return { P("output", "Output", 0, 10, 5), P("sens", "Sensitivity", 0, 10, 5), P("blend", "Blend Mod", 0, 100, 0, "%") };
    }
    UILayout ui() const override
    {
        UILayout l;
        l.displays = { Display::VUGainReduction };
        l.rows.push_back({ { { "DYNA COMP", { "L:output", "L:sens" } }, { "MOD", { "blend" } } } });
        return l;
    }
    const char* meterLabel() const override { return "GR"; }
    float meterValue() const override { return meter.get(); }
    void prepare(double s, int mb) override
    {
        sr = s; maxBlock = mb;
        att = timeCoef(3.0f, sr); rel = timeCoef(260.0f, sr);
        lp.setup(FilterType::LowPass, sr, 7500.0f, 0.6f);
        mixer.prepare(sr);
        reset();
    }
    void reset() override { envl = 0.0f; prevOut[0] = prevOut[1] = 0.0f; lp.reset(); }
    void process(float* const* io, int nch, int n) override
    {
        nch = chans(nch);
        const float sens = p(kSens) * 0.1f;
        const float inG = dbToGain(6.0f + 30.0f * sens);
        const float k = 6.0f + 40.0f * sens;
        mixer.set(100.0f - p(kBlend), 0.0f);
        const float out = levelKnob(p(kOutput)) * dbToGain(-6.0f - 16.0f * sens) * 4.4f;
        float maxGr = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            const float det = std::max(std::fabs(prevOut[0]), nch > 1 ? std::fabs(prevOut[1]) : 0.0f);
            const float c = det > envl ? att : rel;
            envl = flushDenormal(c * envl + (1.0f - c) * det);
            const float g = 1.0f / (1.0f + k * envl);
            maxGr = std::max(maxGr, -gainToDb(g));
            mixer.tick();
            for (int ch = 0; ch < nch; ++ch)
            {
                const float x = io[ch][i];
                const float y = lp.process(shape::fastTanh(x * inG * g * 0.8f) / 0.8f, ch);
                prevOut[ch] = y;
                io[ch][i] = mixer.apply(x, y * out);
            }
        }
        meter.pushMax(maxGr);
        meter.endBlock();
    }

private:
    float att = 0.0f, rel = 0.0f, envl = 0.0f, prevOut[2] {};
    SVF lp;
    MixStage mixer;
    MeterValue meter;
};

// ================================================================================================
// OCR CROWN COMP (original)
//   A studio compressor in a stompbox: soft-knee feed-forward design with real ATTACK and RELEASE, one SUSTAIN
//   knob that raises ratio and lowers threshold together, a detector high-pass so low strings don't pump, a tilt
//   TONE, parallel BLEND and auto makeup. Quiet, transparent, and it keeps your pick attack.
// ================================================================================================
class PedalCrownComp : public EffectBase
{
public:
    enum { kSustain, kAttack, kRelease, kTone, kBlend, kLevel };
    std::vector<ParamSpec> params() const override
    {
        return { P("sustain", "Sustain", 0, 100, 50, "%"), P("attack", "Attack", 0.5f, 60, 12, "ms", 8.0f),
                 P("release", "Release", 30, 1200, 200, "ms", 200.0f), P("tone", "Tone", -6, 6, 0, "dB"),
                 P("blend", "Blend", 0, 100, 100, "%"), P("level", "Level", -12, 12, 0, "dB") };
    }
    UILayout ui() const override
    {
        UILayout l;
        l.displays = { Display::VUGainReduction };
        l.rows.push_back({ { { "COMP", { "L:sustain", "attack", "release" } }, { "OUTPUT", { "tone", "blend", "L:level" } } } });
        return l;
    }
    const char* meterLabel() const override { return "GR"; }
    float meterValue() const override { return meter.get(); }
    void prepare(double s, int mb) override
    {
        sr = s; maxBlock = mb;
        scHp.setup(FilterType::HighPass, sr, 120.0f, 0.7f);
        mixer.prepare(sr);
        reset();
    }
    void reset() override { sm.reset(); scHp.reset(); tiltLo.reset(); tiltHi.reset(); }
    void process(float* const* io, int nch, int n) override
    {
        nch = chans(nch);
        const float s = knob(p(kSustain));
        gc.threshold = -8.0f - 32.0f * s; gc.ratio = 2.0f + 8.0f * s; gc.knee = 10.0f;
        sm.setTimes(p(kAttack), p(kRelease), sr);
        const float makeup = -gc.compress(-12.0f) * 0.7f;
        tiltLo.setup(FilterType::LowShelf, sr, 700.0f, 0.5f, -p(kTone));
        tiltHi.setup(FilterType::HighShelf, sr, 1400.0f, 0.5f, p(kTone));
        mixer.set(p(kBlend), p(kLevel));
        float maxGr = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            float d = 0.0f;
            for (int c = 0; c < nch; ++c) d = std::max(d, std::fabs(scHp.process(io[c][i], c)));
            const float gr = sm.processGR(gc.compress(gainToDb(d)));
            maxGr = std::max(maxGr, -gr);
            const float g = dbToGain(gr + makeup);
            mixer.tick();
            for (int c = 0; c < nch; ++c)
            {
                const float x = io[c][i];
                io[c][i] = mixer.apply(x, tiltHi.process(tiltLo.process(x * g, c), c));
            }
        }
        meter.pushMax(maxGr);
        meter.endBlock();
    }

private:
    GainComputer gc;
    BranchingSmoother sm;
    SVF scHp, tiltLo, tiltHi;
    MixStage mixer;
    MeterValue meter;
};

// ================================================================================================
// OCR SILENCER (original)
//   Noise gate that doesn't chop notes: hysteresis (opens 5 dB above where it closes), a short hold, and a
//   program-dependent decay. TRACK mode turns it into a smooth 1:4 downward expander that follows the note
//   tail instead of slamming shut. RANGE sets how far it closes.
// ================================================================================================
class PedalSilencer : public EffectBase
{
public:
    enum { kThresh, kDecay, kRange, kMode };
    std::vector<ParamSpec> params() const override
    {
        return { P("thresh", "Threshold", -90, -20, -60, "dB"), P("decay", "Decay", 10, 2000, 180, "ms", 200.0f),
                 P("range", "Range", -90, 0, -80, "dB"), C("mode", "Mode", { "Gate", "Track" }, 0) };
    }
    UILayout ui() const override
    {
        UILayout l;
        l.displays = { Display::VUGainReduction };
        l.rows.push_back({ { { "GATE", { "L:thresh", "L:decay", "range", "mode" } } } });
        return l;
    }
    const char* meterLabel() const override { return "GR"; }
    float meterMax() const override { return 60.0f; }
    float meterValue() const override { return meter.get(); }
    void prepare(double s, int mb) override
    {
        sr = s; maxBlock = mb;
        env.setup(0.3f, 25.0f, sr);
        reset();
    }
    void reset() override { env.reset(); gDb = 0.0f; holdLeft = 0; open = false; }
    void process(float* const* io, int nch, int n) override
    {
        nch = chans(nch);
        const float thr = p(kThresh), range = p(kRange);
        const bool track = pi(kMode) == 1;
        const float atk = timeCoef(0.8f, sr), dec = timeCoef(p(kDecay), sr);
        const int hold = (int) (sr * 0.025);
        float maxGr = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            float a = 0.0f;
            for (int c = 0; c < nch; ++c) a = std::max(a, std::fabs(io[c][i]));
            const float lv = gainToDb(env.process(a));
            float target;
            if (track)
                target = lv >= thr ? 0.0f : std::max(range, (lv - thr) * 3.0f);
            else
            {
                if (lv > thr + 5.0f) { open = true; holdLeft = hold; }
                else if (lv < thr) { if (holdLeft > 0) --holdLeft; else open = false; }
                target = open ? 0.0f : range;
            }
            const float c = target > gDb ? atk : dec;
            gDb = c * gDb + (1.0f - c) * target;
            maxGr = std::max(maxGr, -gDb);
            const float g = dbToGain(gDb);
            for (int ch = 0; ch < nch; ++ch) io[ch][i] *= g;
        }
        meter.pushMax(maxGr);
        meter.endBlock();
    }

private:
    EnvFollower env;
    float gDb = 0.0f;
    int holdLeft = 0;
    bool open = false;
    MeterValue meter;
};

} // namespace fx
