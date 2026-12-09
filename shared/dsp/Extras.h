// OCR Audio FX shared DSP: building blocks added for the second wave of effects (rhythm, mastering,
// creative delays). Pure C++17, preallocated in prepare(), nothing allocates on the audio thread.
#pragma once

#include "Common.h"
#include "Delay.h"
#include "Filters.h"
#include "Saturation.h"
#include "Oversampler.h"
#include "Helpers.h"

namespace fx {

// ------------------------------------------------------------------------------------------------
// Beat clock: follows the host's beat position while it plays, runs on its own when it doesn't.
// ------------------------------------------------------------------------------------------------
class BeatClock
{
public:
    void prepare(double sampleRate) { sr = sampleRate; beat = 0.0; }
    void sync(double hostBpm, double hostPpq, bool playing)
    {
        bpm = clampv(hostBpm, 20.0, 999.0);
        if (playing) beat = hostPpq;
        following = playing;
    }
    inline double now() const { return beat; }
    inline void tick() { beat += bpm / (60.0 * sr); }
    double samplesPerBeat() const { return sr * 60.0 / bpm; }
    bool isFollowingHost() const { return following; }
    double tempo() const { return bpm; }

private:
    double sr = 48000.0, bpm = 120.0, beat = 0.0;
    bool following = false;
};

// ------------------------------------------------------------------------------------------------
// Peak envelope follower (attack / release, linear domain)
// ------------------------------------------------------------------------------------------------
class EnvFollower
{
public:
    void setup(float attackMs, float releaseMs, double sr) { a = timeCoef(attackMs, sr); r = timeCoef(releaseMs, sr); }
    void reset() { y = 0.0f; }
    inline float process(float x)
    {
        const float ax = std::fabs(x);
        const float c = ax > y ? a : r;
        y = flushDenormal(c * y + (1.0f - c) * ax);
        return y;
    }
    float value() const { return y; }

private:
    float a = 0.0f, r = 0.0f, y = 0.0f;
};

// ------------------------------------------------------------------------------------------------
// 4x inter-sample peak estimator (ITU-R BS.1770 style true-peak, windowed-sinc polyphase)
// ------------------------------------------------------------------------------------------------
class TruePeakDetector
{
public:
    static constexpr int kTaps = 12, kPhases = 4;
    TruePeakDetector()
    {
        const int N = kTaps * kPhases;
        const double c = (N - 1) * 0.5;
        for (int i = 0; i < N; ++i)
        {
            const double t = (i - c) / kPhases;
            const double sinc = std::fabs(t) < 1e-9 ? 1.0 : std::sin(kPi * t) / (kPi * t);
            const double w = 0.42 - 0.5 * std::cos(kTwoPi * i / (N - 1)) + 0.08 * std::cos(2.0 * kTwoPi * i / (N - 1));
            coef[i % kPhases][i / kPhases] = (float) (sinc * w);
        }
    }
    void reset() { for (auto& h : hist) h.fill(0.0f); pos = 0; }
    // push one sample per channel; returns the largest |inter-sample value| around it
    inline float process(float x, int ch)
    {
        auto& h = hist[ch];
        h[(size_t) pos] = x;
        h[(size_t) (pos + kTaps)] = x;
        float pk = std::fabs(x);
        for (int ph = 0; ph < kPhases; ++ph)
        {
            float acc = 0.0f;
            for (int k = 0; k < kTaps; ++k) acc += coef[ph][k] * h[(size_t) (pos + 1 + k)];
            pk = std::max(pk, std::fabs(acc));
        }
        return pk;
    }
    void advance() { pos = (pos + 1) % kTaps; }

private:
    float coef[kPhases][kTaps] {};
    std::array<float, 2 * kTaps + 1> hist[kMaxChannels] {};
    int pos = 0;
};

// ------------------------------------------------------------------------------------------------
// Lookahead brickwall limiter (stereo linked). Sliding-window minimum of the needed gain, release
// smoothing, then an attack box filter: the gain is always down before the peak arrives.
// ------------------------------------------------------------------------------------------------
class LookaheadLimiter
{
public:
    void prepare(double sampleRate, float maxLookaheadMs)
    {
        sr = sampleRate;
        maxL = std::max(2, (int) std::ceil(sr * maxLookaheadMs * 0.001));
        for (auto& d : dl) d.prepare(maxL + 8);
        ringV.assign((size_t) maxL + 2, 1.0f);
        ringI.assign((size_t) maxL + 2, 0);
        box.assign((size_t) maxL + 1, 1.0f);
        setLookahead(maxLookaheadMs);
        reset();
    }
    void setLookahead(float ms)
    {
        const int l = clampv((int) std::lround(sr * ms * 0.001), 2, maxL);
        if (l != L) { L = l; reset(); }
    }
    void setRelease(float ms) { relC = timeCoef(std::max(1.0f, ms), sr); }
    void setCeiling(float lin) { ceiling = clampv(lin, 1.0e-4f, 4.0f); }
    void reset()
    {
        for (auto& d : dl) d.reset();
        head = tail = 0; n = 0;
        std::fill(box.begin(), box.end(), 1.0f);
        boxSum = (double) L; boxPos = 0;
        rel = 1.0f; gain = 1.0f;
    }
    int latency() const { return L; }
    float gainReductionDb() const { return -gainToDb(gain); }

    // detectPeak: the level to keep under the ceiling (e.g. a true-peak estimate). io: one frame.
    inline void process(float* frame, int nch, float detectPeak)
    {
        const float need = detectPeak > ceiling ? ceiling / detectPeak : 1.0f;
        // sliding minimum over the last L+1 needs (monotonic queue in a ring)
        const int cap = (int) ringV.size();
        while (head != tail && ringV[(size_t) ((tail - 1 + cap) % cap)] >= need) tail = (tail - 1 + cap) % cap;
        ringV[(size_t) tail] = need; ringI[(size_t) tail] = n; tail = (tail + 1) % cap;
        while (ringI[(size_t) head] <= n - (L + 1)) head = (head + 1) % cap;
        const float m = ringV[(size_t) head];
        ++n;
        if (n > (1 << 30)) rebase();
        // release (upwards only, never above the minimum)
        rel = m < rel ? m : std::min(m, rel + (m - rel) * (1.0f - relC));
        // attack: average of the last L values
        boxSum += (double) rel - (double) box[(size_t) boxPos];
        box[(size_t) boxPos] = rel;
        boxPos = (boxPos + 1) % L;
        gain = (float) std::min(1.0, boxSum / L);
        for (int c = 0; c < nch; ++c)
        {
            dl[c].push(frame[c]);
            float y = dl[c].readInt(L) * gain;
            frame[c] = clampv(y, -ceiling, ceiling);     // float-rounding safety, inaudible
        }
    }

private:
    void rebase()
    {
        const int cap = (int) ringV.size();
        for (int i = head; i != tail; i = (i + 1) % cap) ringI[(size_t) i] -= (1 << 29);
        n -= (1 << 29);
    }

    double sr = 48000.0;
    int maxL = 64, L = 0, head = 0, tail = 0, n = 0, boxPos = 0;
    DelayLine dl[kMaxChannels];
    std::vector<float> ringV, box;
    std::vector<int> ringI;
    double boxSum = 0.0;
    float rel = 1.0f, relC = 0.999f, ceiling = 1.0f, gain = 1.0f;
};

// ------------------------------------------------------------------------------------------------
// Hilbert transformer: two allpass chains with ~90 degrees phase difference (20 Hz - 20 kHz at 44.1k+)
// ------------------------------------------------------------------------------------------------
class Hilbert
{
public:
    void reset() { for (auto& s : st) s = {}; }
    inline void process(float x, int ch, float& re, float& im)
    {
        static const float a[4] { 0.6923878f, 0.9360654322959f, 0.9882295226860f, 0.9987488452737f };
        static const float b[4] { 0.4021921162426f, 0.8561710882420f, 0.9722909545651f, 0.9952884791278f };
        auto& s = st[ch];
        float u = x;
        for (int k = 0; k < 4; ++k)
        {
            const float c = a[k] * a[k];
            const float y = c * (u + s.ay2[k]) - s.ax2[k];
            s.ax2[k] = s.ax1[k]; s.ax1[k] = u;
            s.ay2[k] = s.ay1[k]; s.ay1[k] = flushDenormal(y);
            u = y;
        }
        re = s.prev; s.prev = u;   // one-sample delay on this path
        float v = x;
        for (int k = 0; k < 4; ++k)
        {
            const float c = b[k] * b[k];
            const float y = c * (v + s.by2[k]) - s.bx2[k];
            s.bx2[k] = s.bx1[k]; s.bx1[k] = v;
            s.by2[k] = s.by1[k]; s.by1[k] = flushDenormal(y);
            v = y;
        }
        im = v;
    }

private:
    struct State { float ax1[4] {}, ax2[4] {}, ay1[4] {}, ay2[4] {}, bx1[4] {}, bx2[4] {}, by1[4] {}, by2[4] {}; float prev = 0.0f; };
    State st[kMaxChannels];
};

// ------------------------------------------------------------------------------------------------
// Spring tank: dispersive allpass chain ("chirp") inside a damped feedback loop with a little drip.
// ------------------------------------------------------------------------------------------------
class SpringTank
{
public:
    void prepare(double sampleRate)
    {
        sr = sampleRate;
        for (int c = 0; c < kMaxChannels; ++c)
        {
            loop[c].prepare((int) (sr * 0.12) + 8);
            for (auto& ap : chirp[c]) ap.prepare(8);
        }
        lp.setup(FilterType::LowPass, sr, 4200.0f, 0.7f);
        hp.setup(FilterType::HighPass, sr, 180.0f, 0.7f);
        lfo.setRate(0.7f, sr);
        reset();
    }
    void reset()
    {
        for (int c = 0; c < kMaxChannels; ++c) { loop[c].reset(); for (auto& ap : chirp[c]) ap.reset(); }
        lp.reset(); hp.reset(); lfo.reset();
    }
    void setDecay(float seconds) { fb = clampv((float) std::pow(0.001, (0.045 + 0.02) / std::max(0.2f, seconds)), 0.0f, 0.93f); }
    inline float process(float x, int ch)
    {
        const float len = (float) (sr * (ch == 0 ? 0.041 : 0.047)) * (1.0f + 0.004f * lfo.valueAt(LfoShape::Sine, ch * 0.25));
        if (ch == 0) lfo.advance();
        float v = x + loop[ch].read(len) * fb;
        for (int k = 0; k < kStages; ++k) { chirp[ch][k].set(1.0f, 0.62f); v = chirp[ch][k].process(v); }
        v = hp.process(lp.process(v, ch), ch);
        v = shape::fastTanh(v);
        loop[ch].push(flushDenormal(v));
        return v;
    }

private:
    static constexpr int kStages = 12;
    double sr = 48000.0;
    DelayLine loop[kMaxChannels];
    AllpassDiffuser chirp[kMaxChannels][kStages];
    SVF lp, hp;
    LFO lfo;
    float fb = 0.7f;
};

// ------------------------------------------------------------------------------------------------
// Smooth speed-controlled playback head on a delay line: delay = how far behind "now" it reads.
// Jumps are cross-faded so beat-mangling never clicks.
// ------------------------------------------------------------------------------------------------
class XFadeHead
{
public:
    void prepare(double sr, float fadeMs) { fadeLen = std::max(16, (int) (sr * fadeMs * 0.001)); reset(); }
    void setFade(double sr, float fadeMs) { fadeLen = std::max(16, (int) (sr * fadeMs * 0.001)); }
    void reset() { prevD = -1.0f; oldD = 0.0f; fadeLeft = 0; }
    // returns the sample for delay d (samples) on line dl; maxJump: |dD| per sample above which we fade
    inline float read(const DelayLine& dl, float d, float maxJump = 4.0f)
    {
        const float cap = (float) dl.capacity() - 4.0f;
        d = clampv(d, 0.0f, cap);
        if (prevD >= 0.0f && std::fabs(d - prevD) > maxJump)
        {
            oldD = prevD;            // keep playing the old position at normal speed while fading
            fadeLeft = fadeLen;
        }
        prevD = d;
        float y = dl.readAny(d);
        if (fadeLeft > 0)
        {
            const float t = (float) fadeLeft / (float) fadeLen;   // 1 -> 0
            const float g = std::sin(t * (float) kPi * 0.5f);
            y = y * std::cos(t * (float) kPi * 0.5f) + dl.readAny(clampv(oldD, 0.0f, cap)) * g;
            --fadeLeft;
        }
        return y;
    }
    // call once per frame after all channels read the same d (keeps the old head moving at speed 1)
    inline void advanceFrame() { /* old head keeps a constant delay => plays at normal speed */ }

private:
    float prevD = -1.0f, oldD = 0.0f;
    int fadeLen = 256, fadeLeft = 0;
};

// ------------------------------------------------------------------------------------------------
// Oversampled nonlinear stage with a latency-matched dry copy (for dry/wet mixing).
//   stage.saveDry(io, nch, n);  stage.run(io, nch, n, [&](float* u, int len, int ch) { ...waveshape... });
//   then mix with stage.dry(c, i)
// ------------------------------------------------------------------------------------------------
class OSStage
{
public:
    void prepare(int factorLog2, int maxBlock)
    {
        os.prepare(factorLog2, maxBlock);
        dl.prepare(128);
        for (auto& b : dryBuf) b.assign((size_t) maxBlock, 0.0f);
    }
    void reset() { os.reset(); dl.reset(); }
    int latency() const { return os.latencySamples(); }
    int factor() const { return os.factor(); }
    void saveDry(float* const* io, int nch, int n)
    {
        for (int c = 0; c < nch; ++c) std::copy(io[c], io[c] + n, dryBuf[c].begin());
    }
    template <typename Fn> void run(float* const* io, int nch, int n, Fn&& fn)
    {
        for (int c = 0; c < nch; ++c)
        {
            float* u = os.upsample(io[c], n, c);
            fn(u, n * os.factor(), c);
            os.downsample(io[c], n, c);
        }
    }
    inline float dry(int c, int i) { return dl.process(dryBuf[c][(size_t) i], c, os.latencySamples()); }

private:
    Oversampler os;
    DryDelay dl;
    std::vector<float> dryBuf[kMaxChannels];
};

} // namespace fx
