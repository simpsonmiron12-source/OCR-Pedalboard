// OCR Pedalboard - wah, envelope filter, pitch and EQ pedals.
#pragma once
#include "PedalDSP.h"

namespace fx {

using namespace fx::pedal;

// ================================================================================================
// Dunlop Cry Baby GCB95 Wah
//   An inductor + capacitor resonator in a transistor feedback loop: a resonant peak swept from ~350 Hz (heel)
//   to ~2.2 kHz (toe) on an audio-taper pot, with some lowpass body left under the peak. PEDAL is meant to be
//   automated or MIDI-learned in your DAW; AUTO turns it into an envelope-following auto-wah.
// ================================================================================================
class PedalCryBaby : public EffectBase
{
public:
    enum { kPedal, kQ, kAuto };
    std::vector<ParamSpec> params() const override
    {
        return { P("pedal", "Pedal", 0, 100, 50, "%"), P("q", "Q Mod", 0, 100, 40, "%"), P("auto", "Auto Sens", 0, 100, 0, "%") };
    }
    UILayout ui() const override
    {
        UILayout l;
        l.rows.push_back({ { { "WAH", { "L:pedal", "q", "auto" } } } });
        return l;
    }
    double tailSeconds() const override { return 0.05; }
    void prepare(double s, int mb) override
    {
        sr = s; maxBlock = mb;
        pos.reset(sr, 25.0f);
        env.setup(4.0f, 140.0f, sr);
        reset();
    }
    void reset() override { svf.reset(); env.reset(); ctr = 0; }
    void process(float* const* io, int nch, int n) override
    {
        nch = chans(nch);
        const float q = 2.5f + 6.0f * knob(p(kQ));
        const float sens = knob(p(kAuto));
        pos.setTarget(knob(p(kPedal)));
        for (int i = 0; i < n; ++i)
        {
            float a = 0.0f;
            for (int c = 0; c < nch; ++c) a = std::max(a, std::fabs(io[c][i]));
            const float e = env.process(a);
            const float pp = clampv(pos.next() + sens * std::min(1.0f, e * 5.0f), 0.0f, 1.0f);
            if ((ctr++ & 15) == 0) { svf.setup(FilterType::BandPass, sr, logMap(pp * pp * 0.6f + pp * 0.4f, 350.0f, 2200.0f), q); k = 1.0f / q; }
            for (int c = 0; c < nch; ++c)
            {
                float lp, bp, hp;
                svf.processMulti(io[c][i], c, lp, bp, hp, k);
                io[c][i] = shape::fastTanh((bp * 0.75f + lp * 0.22f) * 0.9f) / 0.9f;
            }
        }
    }

private:
    SVF svf;
    Smoothed pos;
    EnvFollower env;
    float k = 0.25f;
    unsigned ctr = 0;
};

// ================================================================================================
// OCR QUANTUM FILTER (original)
//   Envelope filter with the controls the classics lack: lowpass / bandpass / highpass, sweep UP or DOWN,
//   adjustable RANGE and resonance, a SPEED (envelope decay) control, and MIX so the low end stays solid.
// ================================================================================================
class PedalQuantum : public EffectBase
{
public:
    enum { kSens, kRange, kReso, kDir, kType, kSpeed, kMix };
    std::vector<ParamSpec> params() const override
    {
        return { P("sens", "Sensitivity", 0, 100, 60, "%"), P("range", "Range", 400, 6000, 2400, "Hz", 1600.0f), P("reso", "Resonance", 0, 100, 55, "%"),
                 C("dir", "Sweep", { "Up", "Down" }, 0), C("type", "Filter", { "Low-Pass", "Band-Pass", "High-Pass" }, 0),
                 P("speed", "Decay", 20, 600, 120, "ms", 120.0f), P("mix", "Mix", 0, 100, 100, "%") };
    }
    UILayout ui() const override
    {
        UILayout l;
        l.rows.push_back({ { { "ENVELOPE", { "L:sens", "range", "speed", "dir" } }, { "FILTER", { "L:reso", "type", "mix" } } } });
        return l;
    }
    double tailSeconds() const override { return 0.1; }
    void prepare(double s, int mb) override { sr = s; maxBlock = mb; mix.reset(sr, 30.0f); reset(); }
    void reset() override { svf.reset(); env.reset(); ctr = 0; }
    void process(float* const* io, int nch, int n) override
    {
        nch = chans(nch);
        env.setup(3.0f, p(kSpeed), sr);
        const float sens = 0.5f + 20.0f * knob(p(kSens)) * knob(p(kSens));
        const float q = 0.7f + 11.0f * knob(p(kReso));
        const bool down = pi(kDir) == 1;
        const int type = clampv(pi(kType), 0, 2);
        mix.setTarget(knob(p(kMix)));
        const float lo = 180.0f, hi = p(kRange);
        for (int i = 0; i < n; ++i)
        {
            float a = 0.0f;
            for (int c = 0; c < nch; ++c) a = std::max(a, std::fabs(io[c][i]));
            float t = clampv(env.process(a) * sens, 0.0f, 1.0f);
            if (down) t = 1.0f - t;
            if ((ctr++ & 15) == 0) { svf.setup(FilterType::LowPass, sr, logMap(t, lo, std::max(lo * 1.5f, hi)), q); k = 1.0f / q; }
            const float m = mix.next();
            for (int c = 0; c < nch; ++c)
            {
                float lp, bp, hp;
                const float x = io[c][i];
                svf.processMulti(x, c, lp, bp, hp, k);
                const float y = type == 0 ? lp : (type == 1 ? bp * k * 2.0f : hp);
                io[c][i] = x * (1.0f - m) + shape::fastTanh(y * 0.8f) / 0.8f * m;
            }
        }
    }

private:
    SVF svf;
    EnvFollower env;
    Smoothed mix;
    float k = 1.0f;
    unsigned ctr = 0;
};

// ================================================================================================
// OCR HARMONY CROWN (original)
//   Two-voice pitch shifter: INTERVAL anywhere from two octaves down to two octaves up, FINE detune in cents
//   (set a few cents for a doubler), an optional second voice, a TONE filter and MIX. Low-latency grain engine.
// ================================================================================================
class PedalHarmony : public EffectBase
{
public:
    enum { kInterval, kFine, kVoice2, kTone, kMix };
    std::vector<ParamSpec> params() const override
    {
        return { P("interval", "Interval", -24, 24, 12, "st", std::numeric_limits<float>::quiet_NaN(), 1.0f),
                 P("fine", "Fine", -50, 50, 0, "ct"), C("voice2", "Voice 2", { "Off", "-1 Oct", "+1 Oct", "+5th", "-4th" }, 0),
                 P("tone", "Tone", 1000, 18000, 9000, "Hz", 5000.0f), P("mix", "Mix", 0, 100, 50, "%") };
    }
    UILayout ui() const override
    {
        UILayout l;
        l.rows.push_back({ { { "PITCH", { "L:interval", "fine", "voice2" } }, { "OUTPUT", { "tone", "L:mix" } } } });
        return l;
    }
    double tailSeconds() const override { return 0.1; }
    void prepare(double s, int mb) override
    {
        sr = s; maxBlock = mb;
        a.prepare(sr, 60.0f); b.prepare(sr, 60.0f);
        mix.reset(sr, 30.0f);
        reset();
    }
    void reset() override { a.reset(); b.reset(); tone.reset(); }
    void process(float* const* io, int nch, int n) override
    {
        nch = chans(nch);
        a.set(std::pow(2.0f, (std::round(p(kInterval)) + p(kFine) * 0.01f) / 12.0f), 34.0f, 0.0f);
        static const float v2[5] { 0.0f, -12.0f, 12.0f, 7.0f, -5.0f };
        const int vi = clampv(pi(kVoice2), 0, 4);
        b.set(std::pow(2.0f, v2[vi] / 12.0f), 38.0f, 0.0f);
        tone.setup(FilterType::LowPass, sr, p(kTone), 0.6f);
        mix.setTarget(knob(p(kMix)));
        for (int i = 0; i < n; ++i)
        {
            const float m = mix.next();
            for (int c = 0; c < nch; ++c)
            {
                const float x = io[c][i];
                float w = a.process(x, c);
                if (vi > 0) w = 0.7f * (w + b.process(x, c));
                io[c][i] = x * (1.0f - m) + tone.process(w, c) * m;
            }
        }
    }

private:
    GrainPitchShifter a, b;
    SVF tone;
    Smoothed mix;
};

// ================================================================================================
// OCR PRECISION EQ (original)
//   Seven-band graphic EQ on the octave centres guitarists actually use (100 Hz - 6.4 kHz), +-15 dB with
//   proportional-Q bells (narrower when boosted hard, so big cuts stay musical), plus a level fader.
// ================================================================================================
class PedalEQ7 : public EffectBase
{
public:
    static constexpr int kBands = 7;
    std::vector<ParamSpec> params() const override
    {
        static const char* ids[kBands] { "b100", "b200", "b400", "b800", "b1k6", "b3k2", "b6k4" };
        static const char* nm[kBands] { "100", "200", "400", "800", "1.6k", "3.2k", "6.4k" };
        std::vector<ParamSpec> v;
        for (int b = 0; b < kBands; ++b) v.push_back(P(ids[b], nm[b], -15, 15, 0, "dB"));
        v.push_back(P("level", "Level", -15, 15, 0, "dB"));
        return v;
    }
    UILayout ui() const override
    {
        UILayout l;
        UIPanel f { "GRAPHIC EQ", { "b100", "b200", "b400", "b800", "b1k6", "b3k2", "b6k4", "level" }, true };
        l.rows.push_back({ { f } });
        return l;
    }
    bool hasResponse() const override { return true; }
    double responseDb(const float* v, double f, double) const override
    {
        double db = v[kBands];
        for (int b = 0; b < kBands; ++b)
        {
            const double fc = 100.0 * std::pow(2.0, b);
            const double q = 1.1 + std::fabs(v[b]) * 0.06;
            db += 20.0 * std::log10(std::abs(analog::bell(std::complex<double>(0.0, f / fc), v[b], q)));
        }
        return db;
    }
    void prepare(double s, int mb) override { sr = s; maxBlock = mb; level.reset(sr, 30.0f); reset(); }
    void reset() override { for (auto& f : bands) f.reset(); for (auto& l : lastDb) l = 999.0f; }
    void process(float* const* io, int nch, int n) override
    {
        nch = chans(nch);
        for (int b = 0; b < kBands; ++b)
            if (std::fabs(p(b) - lastDb[b]) > 1.0e-6f)
            {
                lastDb[b] = p(b);
                bands[b].setup(FilterType::Bell, sr, (float) (100.0 * std::pow(2.0, b)), 1.1f + std::fabs(p(b)) * 0.06f, p(b));
            }
        level.setTarget(dbToGain(p(kBands)));
        for (int i = 0; i < n; ++i)
        {
            const float g = level.next();
            for (int c = 0; c < nch; ++c)
            {
                float x = io[c][i];
                for (int b = 0; b < kBands; ++b) if (std::fabs(lastDb[b]) > 1.0e-6f) x = bands[b].process(x, c);
                io[c][i] = x * g;
            }
        }
    }

private:
    SVF bands[kBands];
    float lastDb[kBands] {};
    Smoothed level;
};

} // namespace fx
