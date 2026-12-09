// OCR Pedalboard - the board engine
// Twelve pedal slots in signal order, any of the 30 pedals (+ the OCR amp head) in any slot.
//
// ROUTING: every slot has a LANE - MAIN, PATH A or PATH B. Consecutive A/B pedals form a parallel split: the
// signal is copied to both paths, the A pedals run on one copy and the B pedals on the other, then the two are
// blended (A/B BLEND) and latency-aligned before the next MAIN pedal. A split with only A pedals is a classic
// wet/dry rig (B = the dry signal). A board can hold several splits.
//
// TRAILS: when a delay or reverb pedal is switched off, its echoes / tail ring out instead of cutting.
//
// Realtime safety (same scheme as the Effects Rack): a slot's pedal is built and prepared on the message thread
// and published to the audio thread with one atomic pointer swap; old pedals are freed once the audio thread
// has provably moved on (epoch counter). Nothing allocates on the audio thread.
#pragma once
#include "FxDSP.h"
#include "pedals/Pedals.h"
#include <atomic>
#include <mutex>

namespace fx {

class PedalEngine : public EffectBase
{
public:
    static constexpr int kSlots = 12;
    static constexpr int kSlotParams = 12;
    static constexpr int kMaxSplits = kSlots / 2;
    static constexpr int kTunerSize = 8192;
    enum Lane { Main = 0, PathA = 1, PathB = 2 };
    enum { kInput, kOutput, kBlend, kGlobalCount };
    static int onIndex(int s) { return kGlobalCount + s * 2; }
    static int laneIndex(int s) { return kGlobalCount + s * 2 + 1; }
    static int slotParamIndex(int s, int k) { return kGlobalCount + kSlots * 2 + s * kSlotParams + k; }

    struct Range
    {
        float min = 0, max = 1, skew = 1, step = 0;
        ParamKind kind = ParamKind::Float;
        int choices = 0;
        // identical to juce::NormalisableRange (with setSkewForCentre) so host text and DSP agree
        float denorm(float n) const
        {
            n = clampv(n, 0.0f, 1.0f);
            if (kind == ParamKind::Toggle) return n >= 0.5f ? 1.0f : 0.0f;
            if (kind == ParamKind::Choice) return (float) std::lround(n * (float) std::max(1, choices - 1));
            if (skew != 1.0f && n > 0.0f) n = std::exp(std::log(n) / skew);
            float v = min + (max - min) * n;
            if (step > 0.0f) v = min + step * std::round((v - min) / step);
            return clampv(v, min, max);
        }
        float norm(float v) const
        {
            if (kind == ParamKind::Toggle) return v >= 0.5f ? 1.0f : 0.0f;
            if (kind == ParamKind::Choice) return choices > 1 ? clampv(v / (float) (choices - 1), 0.0f, 1.0f) : 0.0f;
            float n = clampv((v - min) / (max - min), 0.0f, 1.0f);
            if (skew != 1.0f && n > 0.0f) n = std::pow(n, skew);
            return n;
        }
        static Range from(const ParamSpec& s)
        {
            Range r;
            r.min = s.min; r.max = s.max; r.step = s.kind == ParamKind::Float ? s.step : 0.0f; r.kind = s.kind;
            r.choices = (int) s.choices.size();
            if (s.kind == ParamKind::Float && std::isfinite(s.centre) && s.centre > s.min && s.centre < s.max)
                r.skew = (float) (std::log(0.5) / std::log((s.centre - s.min) / (s.max - s.min)));
            return r;
        }
    };

    struct Unit
    {
        int type = -1;
        std::unique_ptr<EffectBase> fx;
        std::vector<ParamSpec> specs;
        std::vector<Range> ranges;
        DryDelay dry;                       // keeps a bypassed pedal's latency so the board stays in time
        std::vector<float> trail[2];        // scratch for the trails of a switched-off delay / reverb
        std::atomic<int> latency { 0 };
        bool hasTrails = false, wasOn = true;
        int trailLeft = 0;
    };

    PedalEngine() { for (int s = 0; s < kSlots; ++s) order[s] = s; }
    ~PedalEngine() override
    {
        for (auto& u : units) delete u.exchange(nullptr);
        for (auto& g : graveyard) delete g.unit;
    }

    // ---- description -------------------------------------------------------------------------------
    std::vector<ParamSpec> params() const override
    {
        std::vector<ParamSpec> v { P("input", "Input", -24, 24, 0, "dB"), P("output", "Output", -24, 24, 0, "dB"), P("blend", "A/B Blend", 0, 100, 50, "%") };
        for (int s = 0; s < kSlots; ++s)
        {
            v.push_back(T("s" + std::to_string(s + 1) + "on", "Pedal " + std::to_string(s + 1) + " On", true));
            v.push_back(C("s" + std::to_string(s + 1) + "lane", "Pedal " + std::to_string(s + 1) + " Lane", { "Main", "Path A", "Path B" }, 0));
        }
        for (int s = 0; s < kSlots; ++s)
            for (int k = 0; k < kSlotParams; ++k)
                v.push_back(P("s" + std::to_string(s + 1) + "p" + std::to_string(k + 1), "P" + std::to_string(s + 1) + " " + std::to_string(k + 1), 0, 1, 0));
        return v;
    }
    UILayout ui() const override
    {
        UILayout l;
        l.rows.push_back({ { { "BOARD", { "input", "output", "blend" } } } });
        return l;
    }
    int latencySamples() const override { return totalLatency.load(); }
    double tailSeconds() const override { return tail.load(); }
    bool canSleep() const override { return sleepOk.load(); }

    // ---- message thread ------------------------------------------------------------------------------
    std::vector<ParamSpec> setSlotType(int s, int type)
    {
        std::lock_guard<std::mutex> lock(setupMutex);
        Unit* u = nullptr;
        const auto& cat = pedal::catalogue();
        if (type >= 0 && type < (int) cat.size())
        {
            u = new Unit();
            u->type = type;
            u->fx.reset(cat[(size_t) type].create());
            u->fx->initDefaults();
            u->specs = u->fx->params();
            for (auto& sp : u->specs) u->ranges.push_back(Range::from(sp));
            u->hasTrails = u->fx->tailSeconds() >= 0.25;
            prepareUnit(*u);
        }
        retire(units[s].exchange(u));
        collectGarbage();
        return u ? u->specs : std::vector<ParamSpec>();
    }
    int slotType(int s) const { auto* u = units[s].load(); return u ? u->type : -1; }
    std::vector<ParamSpec> slotSpecs(int s) const { auto* u = units[s].load(); return u ? u->specs : std::vector<ParamSpec>(); }
    UILayout slotLayout(int s) const { auto* u = units[s].load(); return u ? u->fx->ui() : UILayout(); }
    const Range* slotRange(int s, int k) const
    {
        auto* u = units[s].load();
        return (u && k < (int) u->ranges.size()) ? &u->ranges[(size_t) k] : nullptr;
    }
    float slotMeter(int s) const { auto* u = units[s].load(); return u ? u->fx->meterValue() : 0.0f; }
    bool slotHasMeter(int s) const { auto* u = units[s].load(); return u && u->fx->meterLabel() != nullptr; }

    void setOrder(const int* o)
    {
        uint64_t packed = 0;
        for (int i = 0; i < kSlots; ++i) packed |= (uint64_t) (clampv(o[i], 0, kSlots - 1)) << (4 * i);
        orderPacked.store(packed);
        for (int i = 0; i < kSlots; ++i) order[i] = o[i];
    }
    const int* getOrder() const { return order; }

    void collectGarbage()
    {
        const uint64_t e = epoch.load();
        for (auto& g : graveyard)
            if (g.unit && ((e & 1) == 0 || e > g.stamp)) { delete g.unit; g.unit = nullptr; }
        graveyard.erase(std::remove_if(graveyard.begin(), graveyard.end(), [](const Dead& d) { return d.unit == nullptr; }), graveyard.end());
    }

    // ---- tuner (the editor reads the input tap; TUNER mutes the output like a real tuner pedal) -------------
    void setTunerMute(bool m) { tunerMute.store(m); }
    bool tunerMuted() const { return tunerMute.load(); }
    // copies the newest n samples (n <= kTunerSize) of the mono input into dst; returns the sample rate
    double readTuner(float* dst, int n) const
    {
        n = std::min(n, kTunerSize);
        const int w = tunerWrite.load(std::memory_order_acquire);
        for (int i = 0; i < n; ++i) dst[i] = tunerRing[(size_t) ((w - n + i) & (kTunerSize - 1))];
        return sr;
    }

    // ---- lifecycle -----------------------------------------------------------------------------------------
    void prepare(double s, int mb) override
    {
        std::lock_guard<std::mutex> lock(setupMutex);
        sr = s; maxBlock = mb;
        for (auto& lane : laneBuf) for (auto& b : lane) b.assign((size_t) mb, 0.0f);
        for (auto& sp : splitDelay) for (auto& d : sp) d.prepare((int) (sr * 0.25) + 16);
        inG.reset(sr, 30.0f); outG.reset(sr, 30.0f); blendS.reset(sr, 30.0f);
        for (auto& u : units) if (auto* p = u.load()) prepareUnit(*p);
    }
    void reset() override
    {
        for (auto& sp : splitDelay) for (auto& d : sp) d.reset();
        for (auto& u : units) if (auto* p = u.load()) { p->fx->reset(); p->dry.reset(); p->trailLeft = 0; }
    }

    // ---- audio thread ------------------------------------------------------------------------------------
    void process(float* const* io, int nch, int n) override
    {
        epoch.fetch_add(1);                                    // odd: inside process()
        nch = std::min(nch, 2);
        inG.setTarget(dbToGain(p(kInput))); outG.setTarget(dbToGain(p(kOutput)));
        blendS.setTarget(p(kBlend) * 0.01f);
        for (int i = 0; i < n; ++i)
        {
            const float g = inG.next();
            float mono = 0.0f;
            for (int c = 0; c < nch; ++c) { mono += io[c][i]; io[c][i] *= g; }
            const int w = tunerWrite.load(std::memory_order_relaxed);
            tunerRing[(size_t) (w & (kTunerSize - 1))] = mono / (float) nch;
            tunerWrite.store((w + 1) & 0x3fffffff, std::memory_order_release);
        }
        float* laneA[2] { laneBuf[0][0].data(), laneBuf[0][1].data() };
        float* laneB[2] { laneBuf[1][0].data(), laneBuf[1][1].data() };
        const uint64_t packed = orderPacked.load();
        bool inSplit = false;
        int split = -1, latA = 0, latB = 0, mainLat = 0, maxSplitLat = 0;
        double t = 0.0; bool sl = true;

        auto mergeSplit = [&]() {
            const int target = std::min(std::max(latA, latB), (int) (sr * 0.2));
            latA = std::min(latA, target); latB = std::min(latB, target);
            for (int i = 0; i < n; ++i)
            {
                const float b = blendS.next();
                for (int c = 0; c < nch; ++c)
                {
                    const float a = splitDelay[split][0].process(laneA[c][i], c, target - latA);
                    const float bb = splitDelay[split][1].process(laneB[c][i], c, target - latB);
                    io[c][i] = a * (1.0f - b) + bb * b;
                }
            }
            maxSplitLat += target;
            inSplit = false;
        };

        for (int pos = 0; pos < kSlots; ++pos)
        {
            const int s = (int) ((packed >> (4 * pos)) & 15u);
            Unit* u = units[s].load();
            if (u == nullptr) continue;
            const int lane = clampv((int) std::lround(values[(size_t) laneIndex(s)]), 0, 2);
            if (lane == Main && inSplit) mergeSplit();
            if (lane != Main && ! inSplit && split + 1 < kMaxSplits)
            {
                ++split;
                inSplit = true;
                latA = latB = 0;
                for (int c = 0; c < nch; ++c)
                {
                    std::copy(io[c], io[c] + n, laneA[c]);
                    std::copy(io[c], io[c] + n, laneB[c]);
                }
            }
            float* const* buf = ! inSplit ? io : (lane == PathB ? laneB : laneA);
            const int ul = runUnit(*u, s, buf, nch, n);
            if (! inSplit) mainLat += ul; else if (lane == PathB) latB += ul; else latA += ul;
            t = std::max(t, u->fx->tailSeconds());
            sl = sl && u->fx->canSleep();
        }
        if (inSplit) mergeSplit();
        if (tunerMute.load())
            for (int c = 0; c < nch; ++c) std::fill(io[c], io[c] + n, 0.0f);
        for (int i = 0; i < n; ++i)
        {
            const float g = outG.next();
            for (int c = 0; c < nch; ++c) io[c][i] *= g;
        }
        totalLatency.store(mainLat + maxSplitLat, std::memory_order_relaxed);
        tail.store(t, std::memory_order_relaxed);
        sleepOk.store(sl, std::memory_order_relaxed);
        epoch.fetch_add(1);                                    // even: outside
    }

private:
    struct Dead { Unit* unit; uint64_t stamp; };

    // runs one pedal in place on buf; returns the latency it adds
    int runUnit(Unit& u, int s, float* const* buf, int nch, int n)
    {
        const bool on = values[(size_t) onIndex(s)] >= 0.5f;
        const int np = std::min((int) u.ranges.size(), kSlotParams);
        for (int k = 0; k < np; ++k) u.fx->setParam(k, u.ranges[(size_t) k].denorm(values[(size_t) slotParamIndex(s, k)]));
        u.fx->setTransport(bpm, hostPpq, hostPlaying);
        const int nl = std::min(u.fx->latencySamples(), (int) (sr * 0.2));
        u.latency.store(nl, std::memory_order_relaxed);
        if (on)
        {
            u.wasOn = true;
            u.trailLeft = 0;
            u.fx->process(buf, nch, n);
            return nl;
        }
        if (u.wasOn && u.hasTrails) u.trailLeft = (int) (sr * std::min(30.0, u.fx->tailSeconds()));
        u.wasOn = false;
        if (u.trailLeft > 0)
        {
            // bypassed with trails: the pedal keeps running on silence and its tail is added to the dry signal
            float* tr[2] { u.trail[0].data(), u.trail[1].data() };
            for (int c = 0; c < nch; ++c) std::fill(tr[c], tr[c] + n, 0.0f);
            u.fx->process(tr, nch, n);
            for (int c = 0; c < nch; ++c) for (int i = 0; i < n; ++i) buf[c][i] += tr[c][i];
            u.trailLeft -= n;
        }
        if (nl > 0)
            for (int c = 0; c < nch; ++c) for (int i = 0; i < n; ++i) buf[c][i] = u.dry.process(buf[c][i], c, nl);
        return nl;
    }

    void prepareUnit(Unit& u)
    {
        u.fx->prepare(sr, maxBlock);
        u.latency.store(u.fx->latencySamples());
        u.dry.prepare(std::max(u.latency.load(), (int) (sr * 0.2)) + 8);
        for (auto& b : u.trail) b.assign((size_t) maxBlock, 0.0f);
    }
    void retire(Unit* u)
    {
        if (u == nullptr) return;
        graveyard.push_back({ u, epoch.load() + 1 });
    }

    std::atomic<Unit*> units[kSlots] {};
    std::atomic<uint64_t> orderPacked { 0xBA9876543210ull };
    int order[kSlots] {};
    std::atomic<uint64_t> epoch { 0 };
    std::vector<Dead> graveyard;
    std::mutex setupMutex;
    std::vector<float> laneBuf[2][2];
    DryDelay splitDelay[kMaxSplits][2];
    Smoothed inG, outG, blendS;
    std::atomic<int> totalLatency { 0 };
    std::atomic<double> tail { 0.0 };
    std::atomic<bool> sleepOk { true };
    std::atomic<bool> tunerMute { false };
    float tunerRing[kTunerSize] {};
    std::atomic<int> tunerWrite { 0 };
};

// ================================================================================================
// Factory boards: the pedals, their lanes and their settings (real units, not 0..1).
// ================================================================================================
namespace pedal {
struct BoardSlot
{
    const char* pedal;
    int lane;
    std::vector<std::pair<std::string, float>> values;
    bool on = true;
};
struct Board
{
    const char* name;
    std::vector<BoardSlot> slots;
    float blend = 50.0f;
    float output = 0.0f;       // board output trim (dB) so every factory board lands at a similar loudness
};

inline const std::vector<Board>& factoryBoards()
{
    static const std::vector<Board> b {
        { "Init - Empty Board", {} },
        { "Classic Rock Crunch", {
            { "od808", 0, { { "drive", 2.5f }, { "tone", 6.0f }, { "level", 7.0f } } },
            { "amphead", 0, { { "channel", 1 }, { "gain", 62 }, { "bass", 5 }, { "mid", 7 }, { "treble", 6 } } },
            { "cathedral", 0, { { "type", 0 }, { "decay", 1.1f }, { "mix", 14 } } } }, 50.0f, -2.5f },
        { "Blues Lead", {
            { "goldhorse", 0, { { "gain", 4.0f }, { "treble", 6.0f }, { "output", 6.0f } } },
            { "cobaltdrive", 0, { { "gain", 3.5f }, { "tone", 5.0f }, { "level", 6.0f } } },
            { "amphead", 0, { { "channel", 0 }, { "gain", 55 }, { "mid", 6 } } },
            { "bucketecho", 0, { { "repeat", 6.0f }, { "echo", 3.5f }, { "intensity", 3.0f } } },
            { "dripspring", 0, { { "mix", 3.0f } } } }, 50.0f, -7.0f },
        { "Shoegaze Wall", {
            { "ramsfuzz", 0, { { "sustain", 8.5f }, { "tone", 6.0f }, { "volume", 5.5f } } },
            { "silverjet", 0, { { "rate", 2.0f }, { "range", 7.0f }, { "color", 6.0f } } },
            { "amphead", 0, { { "channel", 0 }, { "gain", 40 } } },
            { "nebula", 0, { { "time", 520 }, { "feedback", 55 }, { "mix", 40 }, { "mod", 55 }, { "mode", 1 } } },
            { "halo", 0, { { "decay", 11 }, { "shimmer", 55 }, { "mix", 55 } } } }, 50.0f, -7.5f },
        { "Funk Clean", {
            { "redsqueeze", 0, { { "sens", 6.5f }, { "output", 6.0f } } },
            { "quantum", 0, { { "sens", 70 }, { "reso", 65 }, { "range", 2600 } } },
            { "aquachorus", 0, { { "rate", 3.0f }, { "depth", 4.0f } } },
            { "amphead", 0, { { "channel", 0 }, { "gain", 30 }, { "treble", 7 } } } }, 50.0f, -5.5f },
        { "Modern Metal Rhythm", {
            { "silencer", 0, { { "thresh", -58 }, { "decay", 90 } } },
            { "royalboost", 0, { { "boost", 4 }, { "colour", 0 }, { "bass", -4 } } },
            { "monarch", 0, { { "gain", 72 }, { "tight", 190 }, { "mid", -3 }, { "gate", -90 } } },
            { "amphead", 0, { { "channel", 0 }, { "gain", 25 }, { "bass", 6 }, { "cab", 3 } } },
            { "precisioneq", 0, { { "b100", 1 }, { "b400", -2 }, { "b3k2", 1.5f } } } }, 50.0f, -5.0f },
        { "Parallel Wet / Dry", {
            { "od808", 0, { { "drive", 4.0f }, { "level", 6.0f } } },
            { "amphead", 0, { { "channel", 1 }, { "gain", 50 } } },
            { "nebula", 1, { { "time", 380 }, { "feedback", 45 }, { "mix", 90 }, { "mode", 1 } } },
            { "halo", 2, { { "decay", 7 }, { "shimmer", 35 }, { "mix", 85 } } } }, 50.0f, -1.0f },
        { "Electric Ladyland", {
            { "weeperwah", 0, { { "pedal", 55 }, { "auto", 35 } } },
            { "roundfuzz", 0, { { "fuzz", 8.5f }, { "volume", 6.0f } } },
            { "lampvibe", 0, { { "speed", 4.5f }, { "intensity", 8.0f } } },
            { "amphead", 0, { { "channel", 1 }, { "gain", 48 } } } }, 50.0f, -5.0f },
        { "Surf Spring", {
            { "velvettrem", 0, { { "rate", 5.5f }, { "depth", 55 }, { "shape", 1 } } },
            { "amphead", 0, { { "channel", 0 }, { "gain", 35 }, { "treble", 7 } } },
            { "dripspring", 0, { { "dwell", 7.5f }, { "mix", 6.0f }, { "tone", 6.5f } } } }, 50.0f, -2.0f },
        { "Dub Space Echo", {
            { "amphead", 0, { { "channel", 0 }, { "gain", 28 } } },
            { "spacetape", 0, { { "mode", 7 }, { "intensity", 6.5f }, { "echo", 6.0f }, { "reverb", 4.0f }, { "wow", 55 } } } }, 50.0f, -5.5f },
        { "Octave Lead", {
            { "octavecrown", 0, { { "fuzz", 75 }, { "up", 70 }, { "sub", 20 } } },
            { "amphead", 0, { { "channel", 2 }, { "gain", 45 } } },
            { "bucketecho", 0, { { "repeat", 4.5f }, { "echo", 4.0f } } } }, 50.0f, 0.0f },
        { "Harmonized Lead", {
            { "crowncomp", 0, { { "sustain", 40 } } },
            { "sovereign", 0, { { "gain", 55 }, { "voice", 2 }, { "mid", 4 } } },
            { "amphead", 0, { { "channel", 2 }, { "gain", 50 } } },
            { "harmony", 0, { { "interval", 7 }, { "mix", 35 } } },
            { "nebula", 0, { { "time", 450 }, { "mix", 25 }, { "mode", 2 } } },
            { "cathedral", 0, { { "type", 2 }, { "mix", 20 } } } }, 50.0f, 5.0f },
    };
    return b;
}
} // namespace pedal

#ifndef FX_NO_PLUGIN_ALIAS
using PluginEffect = PedalEngine;
#endif
} // namespace fx
