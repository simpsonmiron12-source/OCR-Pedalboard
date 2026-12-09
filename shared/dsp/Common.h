// FxSuite shared DSP core - common utilities.
// Pure C++17, no framework dependency, so every effect can be unit-tested headless.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <string>
#include <vector>
#include <memory>

namespace fx {

constexpr double kPi = 3.14159265358979323846;
constexpr double kTwoPi = 2.0 * kPi;
constexpr int kMaxChannels = 2;

inline float dbToGain(float db) { return db <= -150.0f ? 0.0f : std::pow(10.0f, db * 0.05f); }
inline float gainToDb(float g) { return g <= 1.0e-8f ? -160.0f : 20.0f * std::log10(g); }

template <typename T> inline T clampv(T v, T lo, T hi) { return v < lo ? lo : (v > hi ? hi : v); }

inline float flushDenormal(float v) { return std::fabs(v) < 1.0e-20f ? 0.0f : v; }

// One-pole coefficient for a time constant (ms) at sample rate sr.
inline float timeCoef(float ms, double sr)
{
    if (ms <= 0.0f) return 0.0f;
    return (float) std::exp(-1.0 / (0.001 * ms * sr));
}

// Linear-ramp parameter smoother (per-sample), avoids zipper noise.
class Smoothed
{
public:
    // reset() (in prepare) arms the smoother: the first setTarget() after it jumps straight to the value,
    // so nothing fades in from zero when playback starts.
    void reset(double sr, float rampMs) { steps = std::max(1, (int) (sr * rampMs * 0.001)); primed = false; }
    void setImmediate(float v) { cur = target = v; left = 0; primed = true; }
    void setTarget(float v)
    {
        if (! primed) { setImmediate(v); return; }
        if (std::fabs(v - target) < 1.0e-9f) return;
        target = v;
        left = steps;
        inc = (target - cur) / (float) steps;
    }
    inline float next()
    {
        if (left > 0) { cur += inc; if (--left == 0) cur = target; }
        return cur;
    }
    bool isSmoothing() const { return left > 0; }
    float current() const { return cur; }
    float getTarget() const { return target; }

private:
    float cur = 0.0f, target = 0.0f, inc = 0.0f;
    int steps = 64, left = 0;
    bool primed = true;
};

// DC blocker (one-pole highpass ~ 5 Hz).
class DCBlocker
{
public:
    void prepare(double sr) { R = (float) (1.0 - (kTwoPi * 5.0 / sr)); reset(); }
    void reset() { x1 = y1 = 0.0f; }
    inline float process(float x)
    {
        float y = x - x1 + R * y1;
        x1 = x; y1 = flushDenormal(y);
        return y;
    }

private:
    float R = 0.9995f, x1 = 0.0f, y1 = 0.0f;
};

// Small fast PRNG (xorshift) for noise / jitter.
class Random
{
public:
    explicit Random(uint32_t seed = 0x12345678u) : s(seed ? seed : 1u) {}
    inline uint32_t nextU()
    {
        s ^= s << 13; s ^= s >> 17; s ^= s << 5;
        return s;
    }
    inline float uniform() { return (float) (nextU() >> 8) * (1.0f / 16777216.0f); }   // [0,1)
    inline float bipolar() { return uniform() * 2.0f - 1.0f; }                         // [-1,1)
    inline float gauss() { return (uniform() + uniform() + uniform() + uniform() - 2.0f) * 1.7320508f; }

private:
    uint32_t s;
};

// Tempo-synced note divisions shared by delays / LFOs.
inline const std::vector<std::string>& noteDivisionNames()
{
    static const std::vector<std::string> n { "1/32", "1/16T", "1/16", "1/16D", "1/8T", "1/8", "1/8D",
                                              "1/4T", "1/4",   "1/4D", "1/2T",  "1/2", "1/2D", "1/1", "2/1" };
    return n;
}
inline double noteDivisionBeats(int idx)
{
    static const double b[] { 0.125, 1.0 / 6.0, 0.25, 0.375, 1.0 / 3.0, 0.5, 0.75,
                              2.0 / 3.0, 1.0, 1.5, 4.0 / 3.0, 2.0, 3.0, 4.0, 8.0 };
    return b[clampv(idx, 0, 14)];
}

} // namespace fx
