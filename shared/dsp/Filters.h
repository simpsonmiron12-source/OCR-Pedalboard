// FxSuite shared DSP core - filters.
// SVF: Andrew Simper's (Cytomic) trapezoidal state-variable filter. It stays stable and click-free
// under fast modulation, which is why it is used for every EQ / filter in the suite.
#pragma once

#include "Common.h"
#include <complex>

namespace fx {

enum class FilterType { LowPass, HighPass, BandPass, Notch, Bell, LowShelf, HighShelf, AllPass };

class SVF
{
public:
    void setup(FilterType t, double sr, float freq, float q, float gainDb = 0.0f)
    {
        type = t;
        freq = clampv(freq, 5.0f, (float) (sr * 0.49));
        q = std::max(q, 0.025f);
        const double w = std::tan(kPi * freq / sr);
        const double A = std::pow(10.0, gainDb / 40.0);
        double g = w, k = 1.0 / q;
        switch (t)
        {
            case FilterType::LowPass:   m0 = 0; m1 = 0; m2 = 1; break;
            case FilterType::HighPass:  m0 = 1; m1 = (float) -k; m2 = -1; break;
            case FilterType::BandPass:  m0 = 0; m1 = (float) k; m2 = 0; break; // unity peak gain
            case FilterType::Notch:     m0 = 1; m1 = (float) -k; m2 = 0; break;
            case FilterType::AllPass:   m0 = 1; m1 = (float) (-2.0 * k); m2 = 0; break;
            case FilterType::Bell:
                k = 1.0 / (q * A);
                m0 = 1; m1 = (float) (k * (A * A - 1.0)); m2 = 0; break;
            case FilterType::LowShelf:
                g = w / std::sqrt(A);
                m0 = 1; m1 = (float) (k * (A - 1.0)); m2 = (float) (A * A - 1.0); break;
            case FilterType::HighShelf:
                g = w * std::sqrt(A);
                m0 = (float) (A * A); m1 = (float) (k * (1.0 - A) * A); m2 = (float) (1.0 - A * A); break;
        }
        a1 = (float) (1.0 / (1.0 + g * (g + k)));
        a2 = (float) (g * a1);
        a3 = (float) (g * a2);
    }
    void reset() { for (int c = 0; c < kMaxChannels; ++c) ic1[c] = ic2[c] = 0.0f; }

    inline float process(float v0, int ch)
    {
        const float v3 = v0 - ic2[ch];
        const float v1 = a1 * ic1[ch] + a2 * v3;
        const float v2 = ic2[ch] + a2 * ic1[ch] + a3 * v3;
        ic1[ch] = flushDenormal(2.0f * v1 - ic1[ch]);
        ic2[ch] = flushDenormal(2.0f * v2 - ic2[ch]);
        return m0 * v0 + m1 * v1 + m2 * v2;
    }
    // Returns lp/bp/hp simultaneously (for resonant filter and crossovers).
    inline void processMulti(float v0, int ch, float& lp, float& bp, float& hp, float k)
    {
        const float v3 = v0 - ic2[ch];
        const float v1 = a1 * ic1[ch] + a2 * v3;
        const float v2 = ic2[ch] + a2 * ic1[ch] + a3 * v3;
        ic1[ch] = flushDenormal(2.0f * v1 - ic1[ch]);
        ic2[ch] = flushDenormal(2.0f * v2 - ic2[ch]);
        lp = v2; bp = v1; hp = v0 - k * v1 - v2;
    }

private:
    FilterType type = FilterType::LowPass;
    float a1 = 0, a2 = 0, a3 = 0, m0 = 0, m1 = 0, m2 = 1;
    float ic1[kMaxChannels] {}, ic2[kMaxChannels] {};
};

// N-th order Butterworth-style HP/LP built from cascaded SVF sections (slope = 12 dB * sections).
class CascadeFilter
{
public:
    void setup(bool highpass, double sr, float freq, int slopeDbPerOct)
    {
        int order = clampv(slopeDbPerOct / 6, 1, 8);
        sections = order / 2;
        hasFirst = (order % 2) == 1;
        for (int i = 0; i < sections; ++i)
        {
            // Butterworth pole-pair Q values
            const double theta = hasFirst ? kPi * (i + 1) / order : kPi * (2.0 * i + 1.0) / (2.0 * order);
            const float q = (float) (1.0 / (2.0 * std::cos(theta)));
            s[i].setup(highpass ? FilterType::HighPass : FilterType::LowPass, sr, freq, q);
        }
        if (hasFirst)
        {
            const float g = (float) std::tan(kPi * clampv(freq, 5.0f, (float) (sr * 0.49)) / sr);
            fG = g / (1.0f + g);
            hp1 = highpass;
        }
    }
    void reset() { for (auto& f : s) f.reset(); for (auto& z : z1) z = 0.0f; }
    inline float process(float x, int ch)
    {
        if (hasFirst)
        {
            const float v = (x - z1[ch]) * fG;
            const float lp = v + z1[ch];
            z1[ch] = flushDenormal(lp + v);
            x = hp1 ? x - lp : lp;
        }
        for (int i = 0; i < sections; ++i) x = s[i].process(x, ch);
        return x;
    }

private:
    SVF s[4];
    int sections = 1;
    bool hasFirst = false, hp1 = false;
    float fG = 0.0f, z1[kMaxChannels] {};
};

// One-pole lowpass / highpass (TPT).
class OnePole
{
public:
    void setup(double sr, float freq)
    {
        const float g = (float) std::tan(kPi * clampv(freq, 1.0f, (float) (sr * 0.49)) / sr);
        G = g / (1.0f + g);
    }
    void reset() { for (auto& z : s) z = 0.0f; }
    inline float lp(float x, int ch)
    {
        const float v = (x - s[ch]) * G;
        const float y = v + s[ch];
        s[ch] = flushDenormal(y + v);
        return y;
    }
    inline float hp(float x, int ch) { return x - lp(x, ch); }

private:
    float G = 0.5f, s[kMaxChannels] {};
};

// Linkwitz-Riley 4th-order two-way crossover (LP + HP sum to an allpass, flat magnitude).
class LR4Crossover
{
public:
    void setup(double sr, float freq)
    {
        constexpr float q = 0.70710678f;
        lp1.setup(FilterType::LowPass, sr, freq, q); lp2.setup(FilterType::LowPass, sr, freq, q);
        hp1.setup(FilterType::HighPass, sr, freq, q); hp2.setup(FilterType::HighPass, sr, freq, q);
        ap.setup(FilterType::AllPass, sr, freq, q);
    }
    void reset() { lp1.reset(); lp2.reset(); hp1.reset(); hp2.reset(); ap.reset(); }
    inline void split(float x, int ch, float& low, float& high)
    {
        low = lp2.process(lp1.process(x, ch), ch);
        high = hp2.process(hp1.process(x, ch), ch);
    }
    // Phase-matching allpass for bands that do not pass through this crossover.
    inline float allpass(float x, int ch) { return ap.process(x, ch); }

private:
    SVF lp1, lp2, hp1, hp2, ap;
};

// Analog-prototype magnitude responses (no high-frequency cramping) used to design
// the linear-phase EQ and to draw curves.
namespace analog {
using cd = std::complex<double>;

inline cd bell(cd s, double gainDb, double q)
{
    const double A = std::pow(10.0, gainDb / 40.0);
    return (s * s + s * (1.0 / q) * A + 1.0) / (s * s + s * (1.0 / q) / A + 1.0);
}
inline cd lowShelf(cd s, double gainDb, double q)
{
    const double A = std::pow(10.0, gainDb / 40.0), sa = std::sqrt(A);
    return A * (s * s + s * (sa / q) + A) / (A * s * s + s * (sa / q) + 1.0);
}
inline cd highShelf(cd s, double gainDb, double q)
{
    const double A = std::pow(10.0, gainDb / 40.0), sa = std::sqrt(A);
    return A * (A * s * s + s * (sa / q) + 1.0) / (s * s + s * (sa / q) + A);
}
inline double butterMag(double f, double fc, int order, bool highpass)
{
    const double r = highpass ? fc / std::max(f, 1e-6) : f / fc;
    return 1.0 / std::sqrt(1.0 + std::pow(r, 2.0 * order));
}
} // namespace analog

} // namespace fx
