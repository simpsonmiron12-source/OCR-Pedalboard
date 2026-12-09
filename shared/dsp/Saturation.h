// FxSuite shared DSP core - waveshapers. Run these inside an Oversampler to control aliasing.
#pragma once

#include "Common.h"

namespace fx::shape {

// Pade tanh approximation, exact saturation to +-1 beyond |x| = 3.
inline float fastTanh(float x)
{
    if (x > 3.0f) return 1.0f;
    if (x < -3.0f) return -1.0f;
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

// Smooth cubic soft clip, unity slope at 0, reaches +-1 at |x| = 1.5.
inline float cubic(float x)
{
    x = clampv(x * (2.0f / 3.0f), -1.0f, 1.0f);
    return 1.5f * (x - x * x * x / 3.0f);
}

inline float sineClip(float x)
{
    if (x >= 1.0f) return 1.0f;
    if (x <= -1.0f) return -1.0f;
    return std::sin((float) (kPi * 0.5) * x);
}

inline float hard(float x) { return clampv(x, -1.0f, 1.0f); }

// Soft clipper with adjustable knee: linear below (1 - knee), smooth into ceiling 1.
inline float kneeClip(float x, float knee)
{
    knee = clampv(knee, 0.0001f, 1.0f);
    const float ax = std::fabs(x);
    const float lin = 1.0f - knee;
    if (ax <= lin) return x;
    const float t = (ax - lin) / knee;            // 0.. inf
    const float y = lin + knee * fastTanh(t);     // approaches 1
    return x < 0.0f ? -y : y;
}

// Asymmetric triode-like curve: positive side compresses harder than negative -> even harmonics.
inline float triode(float x, float bias)
{
    auto curve = [](float v) { return v >= 0.0f ? fastTanh(v) : v / (1.0f + std::fabs(v) * 0.6f); };
    return curve(x + bias) - curve(bias);
}

// Pentode-like: steeper, more symmetric, more odd harmonics.
inline float pentode(float x, float bias)
{
    const float xb = x + bias;
    const float y = xb / std::pow(1.0f + std::pow(std::fabs(xb), 2.5f), 1.0f / 2.5f);
    const float b = bias / std::pow(1.0f + std::pow(std::fabs(bias), 2.5f), 1.0f / 2.5f);
    return y - b;
}

// Triangle wavefolder: reflects the signal back between -1 and 1.
inline float fold(float x)
{
    float t = (x + 1.0f) * 0.25f;
    t -= std::floor(t);
    return 4.0f * std::fabs(t - 0.5f) - 1.0f;
}

// Sine wavefolder (Buchla/Serge-like smooth folds).
inline float sineFold(float x) { return std::sin(x * (float) (kPi * 0.5)); }

} // namespace fx::shape
