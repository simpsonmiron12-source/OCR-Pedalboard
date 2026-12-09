// OCR Pedalboard - analog stompbox building blocks shared by the 30 pedal models.
// Pure C++17 on top of the OCR FX DSP library. Everything is allocated in prepare(); nothing on the audio thread.
#pragma once
#include "FxDSP.h"

namespace fx::pedal {

// ------------------------------------------------------------------------------------------------
// Diode / transistor transfer curves (input and output in "volts" around a 1.0 = 0 dBFS scale)
// ------------------------------------------------------------------------------------------------
namespace curve {

// Antiparallel silicon diodes in an op-amp feedback loop (Tube Screamer style): soft knee, the output keeps
// rising slowly (log-like) instead of flattening, which is what makes these drives feel "touch sensitive".
inline float feedbackDiode(float v, float vf = 0.55f)
{
    const float t = shape::fastTanh(v / vf) * vf;
    return t + 0.06f * std::asinh(v * 0.5f);
}

// Diodes to ground after a series resistor (RAT / DS-1 style): a harder knee, flat top.
inline float shuntDiode(float v, float vf = 0.6f, float hardness = 2.5f)
{
    const float a = std::fabs(v) / vf;
    const float y = a / std::pow(1.0f + std::pow(a, hardness), 1.0f / hardness);
    return std::copysign(y * vf, v);
}

// Germanium diodes: lower forward voltage, rounder knee.
inline float germanium(float v, float vf = 0.32f) { return shuntDiode(v, vf, 1.6f); }

// Red LEDs: ~1.7 V forward voltage, so they clip late and loud.
inline float led(float v) { return shuntDiode(v, 1.7f, 3.0f); }

// Asymmetric single-ended transistor stage: saturates hard toward one rail, cuts off softly on the other.
// bias shifts the operating point (starved / "dying battery" sputter when low).
inline float transistor(float v, float bias)
{
    const float x = v + bias;
    const float pos = x > 0.0f ? shape::fastTanh(x * 1.2f) : x / (1.0f + std::fabs(x) * 0.35f);
    const float ref = bias > 0.0f ? shape::fastTanh(bias * 1.2f) : bias / (1.0f + std::fabs(bias) * 0.35f);
    return pos - ref;
}

// Dead-zone gating used for "velcro" / starved fuzz sputter.
inline float gate(float v, float threshold)
{
    const float a = std::fabs(v);
    if (a <= threshold) return 0.0f;
    return std::copysign(a - threshold, v);
}

} // namespace curve

// ------------------------------------------------------------------------------------------------
// Bucket-brigade delay line: band-limited, softly compressed, with a little clock noise.
// Used by the analog chorus, flanger and delay models.
// ------------------------------------------------------------------------------------------------
class BBDLine
{
public:
    void prepare(double sampleRate, float maxMs, float bandwidthHz)
    {
        sr = sampleRate;
        for (auto& d : dl) d.prepare((int) (sr * maxMs * 0.001) + 16);
        setBandwidth(bandwidthHz);
        reset();
    }
    void setBandwidth(float hz)
    {
        pre.setup(FilterType::LowPass, sr, hz, 0.6f);
        post.setup(FilterType::LowPass, sr, hz, 0.6f);
    }
    void reset() { for (auto& d : dl) d.reset(); pre.reset(); post.reset(); }
    inline void write(float x, int ch) { dl[ch].push(flushDenormal(shape::fastTanh(pre.process(x, ch) * 0.9f) / 0.9f)); }
    inline float read(float delaySamples, int ch)
    {
        const float y = dl[ch].readAny(std::max(1.0f, delaySamples));
        return post.process(y + 0.0004f * rng.bipolar(), ch);
    }

private:
    double sr = 48000.0;
    DelayLine dl[kMaxChannels];
    SVF pre, post;
    Random rng { 0xBBD0u };
};

// ------------------------------------------------------------------------------------------------
// Passive "Big Muff style" tone: crossfade between a lowpass and a highpass -> mid scoop in between.
// ------------------------------------------------------------------------------------------------
class ScoopTone
{
public:
    void setup(double sr, float lpHz, float hpHz)
    {
        lp.setup(sr, lpHz);
        hp.setup(sr, hpHz);
    }
    void reset() { lp.reset(); hp.reset(); }
    inline float process(float x, int ch, float tone)   // tone 0 = dark (LP), 1 = bright (HP)
    {
        const float l = lp.lp(x, ch);
        const float h = hp.hp(x, ch);
        return l * (1.0f - tone) + h * tone * 1.1f;
    }

private:
    OnePole lp, hp;
};

// ------------------------------------------------------------------------------------------------
// Three-band active EQ (bass shelf, sweepable mid bell, treble shelf) used by the OCR originals.
// ------------------------------------------------------------------------------------------------
class ThreeBand
{
public:
    void setup(double sr, float bassDb, float midDb, float midHz, float trebleDb, float bassHz = 120.0f, float trebHz = 3200.0f)
    {
        b.setup(FilterType::LowShelf, sr, bassHz, 0.7f, bassDb);
        m.setup(FilterType::Bell, sr, midHz, 0.8f, midDb);
        t.setup(FilterType::HighShelf, sr, trebHz, 0.7f, trebleDb);
    }
    void reset() { b.reset(); m.reset(); t.reset(); }
    inline float process(float x, int ch) { return t.process(m.process(b.process(x, ch), ch), ch); }

private:
    SVF b, m, t;
};

// ------------------------------------------------------------------------------------------------
// Simple dry/wet + output level stage for time-based pedals (no latency).
// ------------------------------------------------------------------------------------------------
inline float knob(float pct) { return clampv(pct * 0.01f, 0.0f, 1.0f); }   // 0..100 % -> 0..1

// exponential knob mapping: 0..1 -> lo..hi (log taper)
inline float logMap(float t, float lo, float hi) { return lo * std::pow(hi / lo, clampv(t, 0.0f, 1.0f)); }

// Stereo helper: when the host gives us mono, process only channel 0.
inline int chans(int nch) { return std::min(nch, kMaxChannels); }

// Tempo-synced LFO rate from a note division index
inline float syncedHz(double bpm, int division) { return (float) (bpm / 60.0 / noteDivisionBeats(division)); }

} // namespace fx::pedal
