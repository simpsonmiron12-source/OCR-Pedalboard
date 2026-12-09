// FxSuite shared DSP core - granular (time-domain) pitch shifter.
// Two Hann-windowed read heads sweep a delay line; their windows sum to one.
// Low latency and musical in feedback loops (shimmer, granular delay).
#pragma once

#include "Delay.h"

namespace fx {

class GrainPitchShifter
{
public:
    void prepare(double sampleRate, float maxGrainMs)
    {
        sr = sampleRate;
        for (int c = 0; c < kMaxChannels; ++c)
        {
            dl[c].prepare((int) (sr * maxGrainMs * 0.001 * 2.5) + 64);
            for (int h = 0; h < 2; ++h) { phase[c][h] = h * 0.5; offset[c][h] = 0.0f; }
        }
        maxGrain = (float) (sr * maxGrainMs * 0.001);
    }
    void reset()
    {
        for (int c = 0; c < kMaxChannels; ++c)
        {
            dl[c].reset();
            for (int h = 0; h < 2; ++h) { phase[c][h] = h * 0.5; offset[c][h] = 0.0f; }
        }
    }
    // ratio = 2^(semitones/12); spray 0..1 randomises grain start position
    void set(float pitchRatio, float grainMs, float sprayAmt)
    {
        ratio = pitchRatio;
        grain = clampv((float) (sr * grainMs * 0.001), 64.0f, maxGrain);
        spray = clampv(sprayAmt, 0.0f, 1.0f);
    }

    inline float process(float x, int ch)
    {
        dl[ch].push(x);
        const double inc = (1.0 - (double) ratio) / (double) grain;
        float y = 0.0f;
        for (int h = 0; h < 2; ++h)
        {
            double& ph = phase[ch][h];
            ph += inc;
            if (ph >= 1.0 || ph < 0.0)
            {
                ph -= std::floor(ph);
                offset[ch][h] = spray * rng.uniform() * grain * 0.5f;
            }
            const float d = 1.0f + (float) ph * grain + offset[ch][h];
            const float w = (float) std::sin(kPi * ph);
            y += dl[ch].read(d) * w * w;
        }
        return y;
    }
    int latencySamples() const { return (int) (grain * 0.5f); }

private:
    double sr = 48000.0;
    DelayLine dl[kMaxChannels];
    double phase[kMaxChannels][2] {};
    float offset[kMaxChannels][2] {};
    float ratio = 1.0f, grain = 2048.0f, maxGrain = 4096.0f, spray = 0.0f;
    Random rng { 0xBEEFu };
};

} // namespace fx
