// FxSuite shared DSP core - small helpers shared by many effects.
#pragma once

#include "Delay.h"

namespace fx {

// Delays the dry signal by the effect's latency so dry/wet mixing stays phase-aligned.
class DryDelay
{
public:
    void prepare(int maxLatency) { for (auto& d : dl) d.prepare(std::max(1, maxLatency) + 4); }
    void reset() { for (auto& d : dl) d.reset(); }
    inline float process(float x, int ch, int latency)
    {
        dl[ch].push(x);
        return dl[ch].readInt(latency);
    }

private:
    DelayLine dl[kMaxChannels];
};

// Equal-power-ish dry/wet + output gain with smoothing.
class MixStage
{
public:
    void prepare(double sr) { mix.reset(sr, 30.0f); out.reset(sr, 30.0f); mix.setImmediate(1.0f); out.setImmediate(1.0f); }
    void set(float mixPercent, float outDb) { mix.setTarget(clampv(mixPercent * 0.01f, 0.0f, 1.0f)); out.setTarget(dbToGain(outDb)); }
    // call once per sample frame, then apply() for each channel
    inline void tick() { m = mix.next(); g = out.next(); }
    inline float apply(float dry, float wet) const { return (dry + (wet - dry) * m) * g; }

private:
    Smoothed mix, out;
    float m = 1.0f, g = 1.0f;
};

} // namespace fx
