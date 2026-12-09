// FxSuite shared DSP core - delay lines, allpass diffusers, LFOs.
#pragma once

#include "Common.h"

namespace fx {

// Mono circular delay line with 4-point Hermite interpolation.
class DelayLine
{
public:
    void prepare(int maxDelaySamples)
    {
        int sz = 4;
        while (sz < maxDelaySamples + 8) sz <<= 1;
        buf.assign((size_t) sz, 0.0f);
        mask = sz - 1;
        w = 0;
    }
    void reset() { std::fill(buf.begin(), buf.end(), 0.0f); w = 0; }
    int capacity() const { return mask - 4; }

    inline void push(float x) { buf[(size_t) w] = x; w = (w + 1) & mask; }

    // delay in samples (>= 1 when reading after push of the current sample counts as 1-sample delay)
    inline float readInt(int d) const { return buf[(size_t) ((w - 1 - d) & mask)]; }

    // Hermite needs one newer neighbour, so the shortest interpolated delay is 1 sample.
    inline float read(float d) const
    {
        d = clampv(d, 1.0f, (float) (mask - 4));
        const int i = (int) d;
        const float f = d - (float) i;
        const float xm1 = buf[(size_t) ((w - 1 - i + 1) & mask)];
        const float x0 = buf[(size_t) ((w - 1 - i) & mask)];
        const float x1 = buf[(size_t) ((w - 1 - i - 1) & mask)];
        const float x2 = buf[(size_t) ((w - 1 - i - 2) & mask)];
        const float c1 = 0.5f * (x1 - xm1);
        const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
        const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * f + c2) * f + c1) * f + x0;
    }
    // any delay >= 0 (cubic needs one newer sample, so the last sample of delay is linear)
    inline float readAny(float d) const { return d < 1.0f ? readLinear(std::max(0.0f, d)) : read(d); }
    inline float readLinear(float d) const
    {
        d = clampv(d, 0.0f, (float) (mask - 4));
        const int i = (int) d;
        const float f = d - (float) i;
        const float a = buf[(size_t) ((w - 1 - i) & mask)];
        const float b = buf[(size_t) ((w - 2 - i) & mask)];
        return a + f * (b - a);
    }

private:
    std::vector<float> buf;
    int mask = 0, w = 0;
};

// Schroeder allpass diffuser (fixed or modulated delay).
class AllpassDiffuser
{
public:
    void prepare(int maxDelay) { d.prepare(maxDelay + 64); }
    void reset() { d.reset(); }
    void set(float delaySamples, float g) { delay = delaySamples; gain = g; }
    inline float process(float x, float modOffset = 0.0f)
    {
        const float delayed = d.read(std::max(1.0f, delay + modOffset) - 1.0f);
        const float v = x + gain * delayed;
        d.push(flushDenormal(v));
        return delayed - gain * v;
    }

private:
    DelayLine d;
    float delay = 100.0f, gain = 0.5f;
};

enum class LfoShape { Sine, Triangle, Square, SawUp, SawDown, Random };

inline const std::vector<std::string>& lfoShapeNames()
{
    static const std::vector<std::string> n { "Sine", "Triangle", "Square", "Saw Up", "Saw Down", "Random" };
    return n;
}

class LFO
{
public:
    void setRate(float hz, double sr) { inc = (double) hz / sr; }
    void setPhase(double p) { phase = p - std::floor(p); }
    double getPhase() const { return phase; }
    void reset(double p = 0.0) { phase = p; rnd = 0.0f; rndPrev = 0.0f; }

    // returns -1..1 at given phase offset (0..1)
    inline float valueAt(LfoShape s, double offset, float squareSmooth = 0.05f)
    {
        double ph = phase + offset;
        ph -= std::floor(ph);
        switch (s)
        {
            case LfoShape::Sine: return (float) std::sin(kTwoPi * ph);
            case LfoShape::Triangle: return (float) (ph < 0.5 ? 4.0 * ph - 1.0 : 3.0 - 4.0 * ph);
            case LfoShape::Square:
            {
                // softened square: tanh-shaped sine
                const double k = 1.0 / std::max(0.001f, squareSmooth);
                return (float) (std::tanh(k * std::sin(kTwoPi * ph)) / std::tanh(k));
            }
            case LfoShape::SawUp: return (float) (2.0 * ph - 1.0);
            case LfoShape::SawDown: return (float) (1.0 - 2.0 * ph);
            case LfoShape::Random:
            {
                // smoothed sample & hold (cosine interpolation between random points)
                const float t = (float) (0.5 - 0.5 * std::cos(kPi * ph));
                return rndPrev + (rnd - rndPrev) * t;
            }
        }
        return 0.0f;
    }
    inline void advance()
    {
        phase += inc;
        if (phase >= 1.0)
        {
            phase -= 1.0;
            rndPrev = rnd;
            rnd = rng.bipolar();
        }
    }

private:
    double phase = 0.0, inc = 0.0;
    float rnd = 0.0f, rndPrev = 0.0f;
    Random rng { 0xC0FFEEu };
};

} // namespace fx
