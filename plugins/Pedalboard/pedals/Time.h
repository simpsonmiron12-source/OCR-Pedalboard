// OCR Pedalboard - delay and reverb pedals.
#pragma once
#include "PedalDSP.h"

namespace fx {

using namespace fx::pedal;

// ================================================================================================
// Boss DM-2 Delay
//   MN3005 bucket-brigade delay (20-300 ms). The repeats are band-limited to ~3 kHz, softly compressed by the
//   compander and get darker and grittier every pass; INTENSITY past ~8 runs away into oscillation like the
//   real one. Turning REPEAT RATE while it plays bends the pitch (the clock changes, not a jump).
// ================================================================================================
class PedalDM2 : public EffectBase
{
public:
    enum { kRepeat, kEcho, kIntensity };
    std::vector<ParamSpec> params() const override
    {
        return { P("repeat", "Repeat Rate", 0, 10, 5), P("echo", "Echo", 0, 10, 5), P("intensity", "Intensity", 0, 10, 4) };
    }
    UILayout ui() const override
    {
        UILayout l;
        l.rows.push_back({ { { "DM-2", { "L:repeat", "L:echo", "L:intensity" } } } });
        return l;
    }
    double tailSeconds() const override { return 0.3 * 12.0; }
    bool canSleep() const override { return p(kIntensity) < 8.0f; }
    void prepare(double s, int mb) override
    {
        sr = s; maxBlock = mb;
        bbd.prepare(sr, 420.0f, 3200.0f);
        loopHp.setup(sr, 90.0f);
        time.reset(sr, 220.0f);
        reset();
    }
    void reset() override { bbd.reset(); loopHp.reset(); lfo.reset(); fb[0] = fb[1] = 0.0f; }
    void process(float* const* io, int nch, int n) override
    {
        nch = chans(nch);
        const float t = p(kRepeat) * 0.1f;
        time.setTarget((float) (sr * 0.001 * logMap(t, 20.0f, 300.0f)));
        const float echo = std::pow(p(kEcho) * 0.1f, 1.5f) * 1.2f;
        const float fbk = 1.12f * p(kIntensity) * 0.1f;
        lfo.setRate(0.35f, sr);
        for (int i = 0; i < n; ++i)
        {
            const float d = time.next() * (1.0f + 0.0015f * lfo.valueAt(LfoShape::Sine, 0.0));
            lfo.advance();
            for (int c = 0; c < nch; ++c)
            {
                const float x = io[c][i];
                const float wet = bbd.read(d, c);
                fb[c] = loopHp.hp(shape::fastTanh(wet * fbk * 1.4f) / 1.4f, c);
                bbd.write(x + fb[c], c);
                io[c][i] = x + wet * echo;
            }
        }
    }

private:
    BBDLine bbd;
    OnePole loopHp;
    Smoothed time;
    LFO lfo;
    float fb[2] {};
};

// ================================================================================================
// Roland RE-201 Space Echo
//   A tape loop past one record head and three playback heads (spaced roughly 1:2:3), a 12-position MODE
//   selector choosing which heads (and the spring reverb) you hear, REPEAT RATE = motor speed, INTENSITY =
//   feedback, the preamp's BASS / TREBLE on the echoes, tape saturation, and WOW & FLUTTER from the motor and
//   a worn loop.
// ================================================================================================
class PedalSpaceEcho : public EffectBase
{
public:
    enum { kMode, kRate, kIntensity, kEcho, kReverb, kBass, kTreble, kWow };
    static const std::vector<std::string>& modeNames()
    {
        static const std::vector<std::string> m { "1: Head 1", "2: Head 2", "3: Head 3", "4: Heads 2+3", "5: Heads 1+2 +Rev", "6: Heads 2+3 +Rev",
                                                  "7: Heads 1+3 +Rev", "8: All Heads +Rev", "9: Head 1 +Rev", "10: Head 2 +Rev", "11: Head 3 +Rev",
                                                  "12: Reverb Only" };
        return m;
    }
    std::vector<ParamSpec> params() const override
    {
        return { C("mode", "Mode", modeNames(), 3), P("rate", "Repeat Rate", 0, 10, 5), P("intensity", "Intensity", 0, 10, 4),
                 P("echo", "Echo Vol", 0, 10, 5), P("reverb", "Reverb Vol", 0, 10, 3), P("bass", "Bass", -10, 10, 0),
                 P("treble", "Treble", -10, 10, 0), P("wow", "Tape Wear", 0, 100, 35, "%") };
    }
    UILayout ui() const override
    {
        UILayout l;
        l.rows.push_back({ { { "ECHO", { "mode", "L:rate", "L:intensity", "echo" } }, { "TONE", { "bass", "treble", "wow", "reverb" } } } });
        return l;
    }
    double tailSeconds() const override { return 8.0; }
    bool canSleep() const override { return p(kIntensity) < 8.0f; }
    void prepare(double s, int mb) override
    {
        sr = s; maxBlock = mb;
        for (auto& d : tape) d.prepare((int) (sr * 1.4) + 64);
        recHp.setup(sr, 110.0f);
        loopLp.setup(FilterType::LowPass, sr, 5200.0f, 0.6f);
        spring.prepare(sr);
        spring.setDecay(2.2f);
        speed.reset(sr, 350.0f);
        wow.setRate(0.55f, sr); flutter.setRate(6.3f, sr); drift.setRate(0.13f, sr);
        reset();
    }
    void reset() override
    {
        for (auto& d : tape) d.reset();
        recHp.reset(); loopLp.reset(); bass.reset(); treble.reset(); spring.reset(); wow.reset(); flutter.reset(); drift.reset();
        fb[0] = fb[1] = 0.0f;
    }
    void process(float* const* io, int nch, int n) override
    {
        nch = chans(nch);
        static const unsigned heads[12] { 1, 2, 4, 6, 3, 6, 5, 7, 1, 2, 4, 0 };      // bit 0..2 = head 1..3
        static const bool rev[12] { false, false, false, false, true, true, true, true, true, true, true, true };
        const int mode = clampv(pi(kMode), 0, 11);
        const unsigned hm = heads[mode];
        const int nHeads = (int) ((hm & 1) + ((hm >> 1) & 1) + ((hm >> 2) & 1));
        speed.setTarget((float) (sr * 0.001 * logMap(1.0f - p(kRate) * 0.1f, 62.0f, 210.0f)));    // head 1 delay
        const float fbk = 1.1f * p(kIntensity) * 0.1f / std::max(1.0f, std::sqrt((float) nHeads));
        const float echo = p(kEcho) * 0.1f * 1.2f;
        const float revAmt = rev[mode] ? p(kReverb) * 0.1f * 1.4f : 0.0f;
        bass.setup(FilterType::LowShelf, sr, 200.0f, 0.6f, p(kBass) * 1.2f);
        treble.setup(FilterType::HighShelf, sr, 2500.0f, 0.6f, p(kTreble) * 1.2f);
        const float wear = knob(p(kWow));
        for (int i = 0; i < n; ++i)
        {
            const float mod = 1.0f + wear * (0.0035f * wow.valueAt(LfoShape::Sine, 0.0) + 0.0009f * flutter.valueAt(LfoShape::Sine, 0.0)
                                              + 0.002f * drift.valueAt(LfoShape::Random, 0.0));
            wow.advance(); flutter.advance(); drift.advance();
            const float h1 = speed.next() * mod;
            for (int c = 0; c < nch; ++c)
            {
                const float x = io[c][i];
                float sum = 0.0f;
                if (hm & 1) sum += tape[c].read(h1);
                if (hm & 2) sum += tape[c].read(h1 * 1.96f);
                if (hm & 4) sum += tape[c].read(h1 * 2.93f);
                fb[c] = loopLp.process(sum, c) * fbk;
                // record head: tape saturation on what goes onto the loop
                tape[c].push(flushDenormal(shape::fastTanh(recHp.hp(x * 1.2f + fb[c], c) * 1.5f) / 1.5f));
                const float e = treble.process(bass.process(sum, c), c) * echo;
                const float r = revAmt > 0.0f ? spring.process(x * 0.5f + e * 0.3f, c) * revAmt : 0.0f;
                io[c][i] = x + e + r;
            }
        }
    }

private:
    DelayLine tape[2];
    OnePole recHp;
    SVF loopLp, bass, treble;
    SpringTank spring;
    Smoothed speed;
    LFO wow, flutter, drift;
    float fb[2] {};
};

// ================================================================================================
// OCR NEBULA DELAY (original)
//   Stereo delay with everything a single-mode pedal is missing: STEREO / PING-PONG / DUAL (dotted-eighth
//   right side) modes, tempo sync, tape-style modulation, a TONE filter in the loop, LOW CUT, and DUCKING
//   that pulls the echoes down while you play and lets them bloom when you stop.
// ================================================================================================
class PedalNebula : public EffectBase
{
public:
    enum { kTime, kSync, kDiv, kFeedback, kMix, kMode, kMod, kTone, kLowCut, kDuck };
    std::vector<ParamSpec> params() const override
    {
        return { P("time", "Time", 20, 2000, 420, "ms", 400.0f), T("sync", "Sync", false), C("div", "Division", noteDivisionNames(), 6),
                 P("feedback", "Feedback", 0, 100, 38, "%"), P("mix", "Mix", 0, 100, 30, "%"),
                 C("mode", "Mode", { "Stereo", "Ping-Pong", "Dual" }, 1), P("mod", "Mod", 0, 100, 20, "%"),
                 P("tone", "Tone", 800, 16000, 6000, "Hz", 4000.0f), P("lowcut", "Low Cut", 20, 800, 120, "Hz", 150.0f),
                 P("duck", "Ducking", 0, 100, 0, "%") };
    }
    UILayout ui() const override
    {
        UILayout l;
        l.rows.push_back({ { { "DELAY", { "L:time", "sync", "div", "L:feedback", "L:mix" } },
                             { "CHARACTER", { "mode", "mod", "tone", "lowcut", "duck" } } } });
        return l;
    }
    double tailSeconds() const override { return 2.0 * 12.0; }
    void prepare(double s, int mb) override
    {
        sr = s; maxBlock = mb;
        for (auto& d : dl) d.prepare((int) (sr * 2.6) + 64);
        time.reset(sr, 120.0f);
        mix.reset(sr, 30.0f);
        env.setup(5.0f, 250.0f, sr);
        lfo.setRate(0.9f, sr);
        reset();
    }
    void reset() override { for (auto& d : dl) d.reset(); lp.reset(); hp.reset(); env.reset(); lfo.reset(); duckG = 1.0f; }
    void process(float* const* io, int nch, int n) override
    {
        const int nc = chans(nch);
        const float ms = pb(kSync) ? (float) (60000.0 / bpm * noteDivisionBeats(pi(kDiv))) : p(kTime);
        time.setTarget((float) (sr * 0.001 * clampv(ms, 5.0f, 2400.0f)));
        const float fbk = knob(p(kFeedback)) * 1.0f;
        mix.setTarget(knob(p(kMix)));
        const int mode = clampv(pi(kMode), 0, 2);
        const float mod = knob(p(kMod));
        lp.setup(FilterType::LowPass, sr, p(kTone), 0.6f);
        hp.setup(FilterType::HighPass, sr, p(kLowCut), 0.6f);
        const float duck = knob(p(kDuck));
        for (int i = 0; i < n; ++i)
        {
            const float inL = io[0][i], inR = nc > 1 ? io[1][i] : inL;
            const float e = env.process(std::max(std::fabs(inL), std::fabs(inR)));
            duckG = 1.0f - duck * std::min(1.0f, e * 6.0f);
            const float base = time.next() * (1.0f + mod * 0.004f * lfo.valueAt(LfoShape::Sine, 0.0));
            lfo.advance();
            const float dL = base, dR = mode == 2 ? base * 0.75f : base;
            const float yl = dl[0].read(dL), yr = dl[1].read(dR);
            const float fl = hp.process(lp.process(yl, 0), 0) * fbk;
            const float fr = hp.process(lp.process(yr, 1), 1) * fbk;
            if (mode == 1)
            {
                dl[0].push(flushDenormal(shape::fastTanh(0.5f * (inL + inR) + fr)));
                dl[1].push(flushDenormal(shape::fastTanh(fl)));
            }
            else
            {
                dl[0].push(flushDenormal(shape::fastTanh(inL + fl)));
                dl[1].push(flushDenormal(shape::fastTanh(inR + fr)));
            }
            const float m = mix.next() * duckG;
            if (nc > 1) { io[0][i] = inL + yl * m; io[1][i] = inR + yr * m; }
            else io[0][i] = inL + 0.5f * (yl + yr) * m;
        }
    }

private:
    DelayLine dl[2];
    Smoothed time, mix;
    SVF lp, hp;
    EnvFollower env;
    LFO lfo;
    float duckG = 1.0f;
};

// ================================================================================================
// OCR HALO SHIMMER (original)
//   A lush 8-line FDN reverb with a pitch shifter inside the feedback loop, so every pass climbs another
//   interval (octave, fifth, octave+fifth, two octaves or an octave down) and the tail blooms into a pad.
//   SHIMMER sets how much pitched signal is fed back; TONE damps the highs; PRE-DELAY keeps the attack clear.
// ================================================================================================
class PedalHalo : public EffectBase
{
public:
    enum { kDecay, kShimmer, kInterval, kTone, kPre, kMix };
    std::vector<ParamSpec> params() const override
    {
        return { P("decay", "Decay", 0.5f, 20, 6, "s", 4.0f), P("shimmer", "Shimmer", 0, 100, 45, "%"),
                 C("interval", "Interval", { "+Octave", "+Fifth", "+Oct +5th", "+2 Octaves", "-Octave" }, 0),
                 P("tone", "Tone", 1500, 16000, 7000, "Hz", 5000.0f), P("pre", "Pre-Delay", 0, 250, 30, "ms"), P("mix", "Mix", 0, 100, 40, "%") };
    }
    UILayout ui() const override
    {
        UILayout l;
        l.rows.push_back({ { { "REVERB", { "L:decay", "tone", "pre", "L:mix" } }, { "SHIMMER", { "L:shimmer", "interval" } } } });
        return l;
    }
    double tailSeconds() const override { return p(kDecay) * 1.6 + 1.0; }
    void prepare(double s, int mb) override
    {
        sr = s; maxBlock = mb;
        fdn.prepare(sr);
        for (auto& d : pre) d.prepare((int) (sr * 0.3) + 8);
        shifter.prepare(sr, 120.0f);
        mix.reset(sr, 30.0f);
        reset();
    }
    void reset() override { fdn.reset(); for (auto& d : pre) d.reset(); shifter.reset(); last[0] = last[1] = 0.0f; hp.reset(); }
    void process(float* const* io, int nch, int n) override
    {
        const int nc = chans(nch);
        static const float ratios[5] { 2.0f, 1.4983f, 2.9966f, 4.0f, 0.5f };
        shifter.set(ratios[clampv(pi(kInterval), 0, 4)], 90.0f, 0.15f);
        fdn.set(0.85f, p(kDecay), p(kTone), 0.8f, 0.45f, 1.0f);
        const float shim = knob(p(kShimmer)) * 0.55f;
        const float preS = (float) (sr * 0.001 * p(kPre));
        hp.setup(FilterType::HighPass, sr, 250.0f, 0.6f);
        mix.setTarget(knob(p(kMix)));
        for (int i = 0; i < n; ++i)
        {
            const float inL = io[0][i], inR = nc > 1 ? io[1][i] : inL;
            pre[0].push(inL); pre[1].push(inR);
            const float a = pre[0].readAny(preS), b = pre[1].readAny(preS);
            const float sl = shifter.process(hp.process(last[0], 0), 0), sr2 = shifter.process(hp.process(last[1], 1), 1);
            float ol, orr;
            fdn.process(a + shape::fastTanh(sl * shim), b + shape::fastTanh(sr2 * shim), ol, orr);
            last[0] = ol; last[1] = orr;
            const float m = mix.next();
            if (nc > 1) { io[0][i] = inL * (1.0f - m) + ol * m; io[1][i] = inR * (1.0f - m) + orr * m; }
            else io[0][i] = inL * (1.0f - m) + 0.5f * (ol + orr) * m;
        }
    }

private:
    FDNReverb fdn;
    DelayLine pre[2];
    GrainPitchShifter shifter;
    SVF hp;
    Smoothed mix;
    float last[2] {};
};

// ================================================================================================
// OCR CATHEDRAL (original)
//   Four reverb spaces from one modulated FDN engine: ROOM, PLATE (dense, bright, instant), HALL and
//   CATHEDRAL, with decay, pre-delay, high damping, chorus-like modulation and mix.
// ================================================================================================
class PedalCathedral : public EffectBase
{
public:
    enum { kType, kDecay, kPre, kTone, kMod, kMix };
    std::vector<ParamSpec> params() const override
    {
        return { C("type", "Space", { "Room", "Plate", "Hall", "Cathedral" }, 2), P("decay", "Decay", 0.2f, 12, 2.4f, "s", 2.0f),
                 P("pre", "Pre-Delay", 0, 200, 20, "ms"), P("tone", "Tone", 1000, 16000, 6500, "Hz", 5000.0f),
                 P("mod", "Mod", 0, 100, 30, "%"), P("mix", "Mix", 0, 100, 30, "%") };
    }
    UILayout ui() const override
    {
        UILayout l;
        l.rows.push_back({ { { "REVERB", { "type", "L:decay", "pre", "tone", "mod", "L:mix" } } } });
        return l;
    }
    double tailSeconds() const override { return p(kDecay) * 1.5 + 0.3; }
    void prepare(double s, int mb) override
    {
        sr = s; maxBlock = mb;
        fdn.prepare(sr);
        for (auto& d : pre) d.prepare((int) (sr * 0.25) + 8);
        mix.reset(sr, 30.0f);
        reset();
    }
    void reset() override { fdn.reset(); for (auto& d : pre) d.reset(); }
    void process(float* const* io, int nch, int n) override
    {
        const int nc = chans(nch);
        static const float size[4] { 0.18f, 0.42f, 0.7f, 1.0f }, diff[4] { 0.7f, 1.0f, 0.8f, 0.85f };
        const int t = clampv(pi(kType), 0, 3);
        fdn.set(size[t], p(kDecay), p(kTone) * (t == 1 ? 1.4f : 1.0f), diff[t], knob(p(kMod)), t == 3 ? 1.3f : 1.0f);
        const float preS = (float) (sr * 0.001 * p(kPre));
        mix.setTarget(knob(p(kMix)));
        for (int i = 0; i < n; ++i)
        {
            const float inL = io[0][i], inR = nc > 1 ? io[1][i] : inL;
            pre[0].push(inL); pre[1].push(inR);
            float ol, orr;
            fdn.process(pre[0].readAny(preS), pre[1].readAny(preS), ol, orr);
            const float m = mix.next();
            if (nc > 1) { io[0][i] = inL * (1.0f - m) + ol * m; io[1][i] = inR * (1.0f - m) + orr * m; }
            else io[0][i] = inL * (1.0f - m) + 0.5f * (ol + orr) * m;
        }
    }

private:
    FDNReverb fdn;
    DelayLine pre[2];
    Smoothed mix;
};

// ================================================================================================
// OCR DRIP SPRING (original)
//   Two-spring tank with the dispersive "chirp", DWELL (how hard the tank is driven - push it for drip and
//   splash), DECAY, a TONE control and MIX. Built for surf, but just as good as a subtle amp-style reverb.
// ================================================================================================
class PedalSpring : public EffectBase
{
public:
    enum { kDwell, kDecay, kTone, kMix };
    std::vector<ParamSpec> params() const override
    {
        return { P("dwell", "Dwell", 0, 10, 5), P("decay", "Decay", 0.5f, 5, 2.2f, "s"), P("tone", "Tone", 0, 10, 5), P("mix", "Mix", 0, 10, 4) };
    }
    UILayout ui() const override
    {
        UILayout l;
        l.rows.push_back({ { { "SPRING", { "L:dwell", "decay", "tone", "L:mix" } } } });
        return l;
    }
    double tailSeconds() const override { return p(kDecay) + 0.5; }
    void prepare(double s, int mb) override
    {
        sr = s; maxBlock = mb;
        tank.prepare(sr);
        mix.reset(sr, 30.0f);
        reset();
    }
    void reset() override { tank.reset(); tone.reset(); }
    void process(float* const* io, int nch, int n) override
    {
        const int nc = chans(nch);
        tank.setDecay(p(kDecay));
        const float dwell = 0.3f + 2.4f * p(kDwell) * 0.1f;
        tone.setup(FilterType::HighShelf, sr, 2200.0f, 0.6f, (p(kTone) - 5.0f) * 2.0f);
        mix.setTarget(p(kMix) * 0.1f);
        for (int i = 0; i < n; ++i)
        {
            const float m = mix.next();
            for (int c = 0; c < nc; ++c)
            {
                const float x = io[c][i];
                const float w = tone.process(tank.process(shape::fastTanh(x * dwell), c), c) * 0.9f;
                io[c][i] = x * (1.0f - 0.5f * m) + w * m;
            }
        }
    }

private:
    SpringTank tank;
    SVF tone;
    Smoothed mix;
};

} // namespace fx
