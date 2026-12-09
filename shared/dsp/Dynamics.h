// FxSuite shared DSP core - dynamics building blocks.
// Gain computer and smooth-branching detector follow Giannoulis, Massberg & Reiss,
// "Digital Dynamic Range Compressor Design - A Tutorial and Analysis" (JAES 2012).
#pragma once

#include "Common.h"

namespace fx {

// Static curve. Returns gain change in dB (<= 0 for compression) for an input level in dB.
struct GainComputer
{
    float threshold = -18.0f, ratio = 4.0f, knee = 6.0f;

    inline float compress(float xDb) const
    {
        const float over = xDb - threshold;
        const float slope = 1.0f / ratio - 1.0f;
        if (knee > 0.0f && 2.0f * std::fabs(over) <= knee)
        {
            const float t = over + knee * 0.5f;
            return slope * t * t / (2.0f * knee);
        }
        return over > 0.0f ? slope * over : 0.0f;
    }
    // Downward expansion below threshold (ratio > 1 means 1:ratio expansion).
    inline float expand(float xDb) const
    {
        const float under = xDb - threshold;
        const float slope = ratio - 1.0f;
        if (knee > 0.0f && 2.0f * std::fabs(under) <= knee)
        {
            const float t = under - knee * 0.5f;
            return slope * t * t / (2.0f * knee) * -1.0f;
        }
        return under < 0.0f ? slope * under : 0.0f;
    }
};

// Smooth branching attack/release follower operating on a control signal (e.g. gain reduction in dB).
class BranchingSmoother
{
public:
    void setTimes(float attackMs, float releaseMs, double sr)
    {
        aA = timeCoef(attackMs, sr);
        aR = timeCoef(releaseMs, sr);
    }
    void reset(float v = 0.0f) { y = v; }
    // For gain reduction (values <= 0): "attack" when going more negative.
    inline float processGR(float target)
    {
        const float a = target < y ? aA : aR;
        y = a * y + (1.0f - a) * target;
        return y;
    }
    // For level envelopes (values >= 0): "attack" when rising.
    inline float processLevel(float target)
    {
        const float a = target > y ? aA : aR;
        y = a * y + (1.0f - a) * target;
        return y;
    }
    float value() const { return y; }

private:
    float aA = 0.0f, aR = 0.0f, y = 0.0f;
};

// RMS detector with a sliding time constant.
class RMSDetector
{
public:
    void setup(float windowMs, double sr) { a = timeCoef(windowMs, sr); }
    void reset() { ms = 0.0f; }
    inline float process(float x)
    {
        ms = a * ms + (1.0f - a) * x * x;
        return std::sqrt(ms + 1.0e-20f);
    }

private:
    float a = 0.99f, ms = 0.0f;
};

// Thread-safe-ish meter value holder (written by audio thread, read by UI).
class MeterValue
{
public:
    void pushMax(float v) { if (v > blockMax) blockMax = v; }
    void endBlock()
    {
        // fast attack, slow fall
        shown = blockMax > shown ? blockMax : shown * 0.85f + blockMax * 0.15f;
        blockMax = 0.0f;
    }
    float get() const { return shown; }

private:
    float blockMax = 0.0f;
    volatile float shown = 0.0f;
};

} // namespace fx
