// FxSuite shared DSP core - 8-line feedback delay network reverb.
// Input diffusion (allpass chain) -> FDN with Hadamard mixing, per-line RT60-matched absorption,
// HF damping and slow delay modulation to avoid metallic ringing.
#pragma once

#include "Delay.h"
#include "Filters.h"

namespace fx {

class FDNReverb
{
public:
    static constexpr int kLines = 8;

    void prepare(double sampleRate)
    {
        sr = sampleRate;
        const double scale = sr / 48000.0;
        for (int i = 0; i < kLines; ++i)
        {
            lines[i].prepare((int) (baseLen[i] * 2.6 * scale) + 256);
            mod[i].reset(i * 0.137);
            damp[i] = 0.0f;
        }
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < 4; ++i)
                diff[c][i].prepare((int) (diffLen[i] * 2.0 * scale) + 64);
        update();
        reset();
    }
    void reset()
    {
        for (auto& l : lines) l.reset();
        for (auto& c : diff) for (auto& d : c) d.reset();
        for (auto& d : damp) d = 0.0f;
        for (auto& d : lowState) d = 0.0f;
    }

    // size 0..1, decaySec, dampHz (HF absorption corner), diffusion 0..1, modulation 0..1
    void set(float size, float decaySec, float dampHz, float diffusion, float modulation, float lowDecayMult = 1.0f)
    {
        sizeP = size; decay = std::max(0.05f, decaySec); dampF = dampHz; diffP = diffusion; modP = modulation;
        lowMult = lowDecayMult;
        update();
    }
    void setFreeze(bool f) { if (f != freeze) { freeze = f; update(); } }

    // Process one stereo sample. inL/inR -> wet outL/outR. Optional per-sample insert on the feedback path.
    inline void process(float inL, float inR, float& outL, float& outR)
    {
        // input diffusion
        float a = inL, b = inR;
        for (int i = 0; i < 4; ++i) { a = diff[0][i].process(a); b = diff[1][i].process(b); }

        float v[kLines];
        for (int i = 0; i < kLines; ++i)
        {
            const float m = modP > 0.0f ? mod[i].valueAt(LfoShape::Sine, 0.0) * modDepth : 0.0f;
            v[i] = lines[i].read(len[i] + m);
            mod[i].advance();
        }
        // absorption: one-pole lowpass whose DC gain = g (RT60) and HF rolls toward damping
        for (int i = 0; i < kLines; ++i)
        {
            const float x = v[i];
            damp[i] = flushDenormal(x + dampCoef * (damp[i] - x));
            float y = damp[i];
            // low-band decay multiplier: shelve the lows separately
            lowState[i] = flushDenormal(lowState[i] + lowCoef * (y - lowState[i]));
            y = (y - lowState[i]) * gHigh[i] + lowState[i] * gLow[i];
            v[i] = y;
        }
        // stereo out taps (before mixing)
        outL = (v[0] - v[2] + v[4] - v[6] + 0.5f * (v[1] + v[5])) * 0.35f;
        outR = (v[1] - v[3] + v[5] - v[7] + 0.5f * (v[2] + v[6])) * 0.35f;

        hadamard8(v);
        const float inG = freeze ? 0.0f : 1.0f;
        for (int i = 0; i < kLines; ++i)
        {
            const float in = (i & 1) ? b : a;
            lines[i].push(flushDenormal(v[i] + in * inG * 0.5f));
        }
    }

private:
    static inline void hadamard8(float* x)
    {
        for (int h = 1; h < kLines; h <<= 1)
            for (int i = 0; i < kLines; i += h << 1)
                for (int j = i; j < i + h; ++j)
                {
                    const float u = x[j], w = x[j + h];
                    x[j] = u + w; x[j + h] = u - w;
                }
        const float n = 0.35355339f; // 1/sqrt(8)
        for (int i = 0; i < kLines; ++i) x[i] *= n;
    }

    void update()
    {
        const double scale = sr / 48000.0;
        const double sz = 0.25 + 0.75 * clampv(sizeP, 0.0f, 1.0f) * 2.0;
        for (int i = 0; i < kLines; ++i)
        {
            len[i] = (float) (baseLen[i] * sz * scale);
            const double secs = len[i] / sr;
            const float effDecay = freeze ? 1.0e6f : decay;
            gHigh[i] = (float) std::pow(10.0, -3.0 * secs / effDecay);
            gLow[i] = (float) std::pow(10.0, -3.0 * secs / (freeze ? 1.0e6f : effDecay * lowMult));
            gHigh[i] = std::min(gHigh[i], 0.99995f);
            gLow[i] = std::min(gLow[i], 0.99995f);
            mod[i].setRate((float) (0.1 + 0.07 * i) * (0.5f + modP), sr);
        }
        modDepth = modP * (float) (12.0 * scale);
        dampCoef = freeze ? 0.0f : (float) std::exp(-kTwoPi * clampv(dampF, 200.0f, 20000.0f) / sr);
        lowCoef = (float) (1.0 - std::exp(-kTwoPi * 250.0 / sr));
        const float g = 0.45f + 0.3f * clampv(diffP, 0.0f, 1.0f);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < 4; ++i)
                diff[c][i].set((float) (diffLen[i] * (c ? 1.07 : 1.0) * scale * (0.5 + sz * 0.5)), diffP > 0.001f ? g : 0.0f);
    }

    double sr = 48000.0;
    // mutually prime-ish lengths in samples @48k
    const double baseLen[kLines] { 1427, 1601, 1867, 2053, 2251, 2399, 2617, 2797 };
    const double diffLen[4] { 142, 107, 379, 277 };
    DelayLine lines[kLines];
    AllpassDiffuser diff[2][4];
    LFO mod[kLines];
    float len[kLines] {}, gHigh[kLines] {}, gLow[kLines] {}, damp[kLines] {}, lowState[kLines] {};
    float sizeP = 0.5f, decay = 2.0f, dampF = 8000.0f, diffP = 0.7f, modP = 0.3f, lowMult = 1.0f;
    float modDepth = 0.0f, dampCoef = 0.0f, lowCoef = 0.0f;
    bool freeze = false;
};

} // namespace fx
