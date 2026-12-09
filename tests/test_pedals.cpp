// Headless tests for the Pedalboard: every pedal on its own, then the engine (routing, latency, trails, threads).
//   g++ -std=c++17 -O2 -Ishared/dsp -Iplugins/Pedalboard tests/test_pedals.cpp -o build-tests/Pedalboard
// Exit code != 0 on failure. Also prints each pedal's CPU and its level change at default settings.
#include "Effect.h"
#include "../shared/pedalboard/PitchDetect.h"
#include <atomic>
#include <chrono>
#include <cstdio>
#include <memory>
#include <new>
#include <set>
#include <string>
#include <thread>

static thread_local bool g_trackAllocs = false;
static long g_allocs = 0;
void* operator new(std::size_t n)
{
    if (g_trackAllocs) ++g_allocs;
    if (void* p = std::malloc(n ? n : 1)) return p;
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }

using namespace fx;
using namespace fx::pedal;

static int failures = 0;
#define CHECK(cond, ...) do { if (!(cond)) { std::printf("  FAIL: " __VA_ARGS__); std::printf("\n"); ++failures; } } while (0)

struct Buf
{
    std::vector<float> ch[2];
    explicit Buf(int n) { ch[0].assign((size_t) n, 0.0f); ch[1].assign((size_t) n, 0.0f); }
    int size() const { return (int) ch[0].size(); }
};

static bool run(EffectBase& e, Buf& b, int nch, int block)
{
    bool ok = true;
    for (int s = 0; s < b.size(); s += block)
    {
        const int n = std::min(block, b.size() - s);
        float* io[2] { b.ch[0].data() + s, b.ch[1].data() + s };
        e.process(io, nch, n);
        for (int c = 0; c < nch; ++c) for (int i = 0; i < n; ++i) if (! std::isfinite(io[c][i])) ok = false;
    }
    return ok;
}

// guitar-ish test signal: plucked notes (harmonic-rich, decaying) at about -12 dBFS peaks, plus a little noise
static void guitar(Buf& b, double sr, float level, uint32_t seed)
{
    Random r(seed);
    const double notes[] { 82.4, 110.0, 146.8, 196.0, 246.9, 329.6 };
    for (int i = 0; i < b.size(); ++i)
    {
        const int noteLen = (int) (sr * 0.5);
        const int k = i / noteLen;
        const double t = (i % noteLen) / sr;
        const double f = notes[k % 6];
        const double env = std::exp(-t * 4.0);
        double v = 0.0;
        for (int h = 1; h <= 8; ++h) v += std::sin(kTwoPi * f * h * t) / (h * 1.3) * std::exp(-t * h * 1.5);
        const float x = (float) (v * env * 0.45) * level + 0.002f * r.bipolar();
        b.ch[0][(size_t) i] = x;
        b.ch[1][(size_t) i] = x;
    }
}
static float rmsDb(const std::vector<float>& v, int from, int to)
{
    double s = 0.0;
    for (int i = from; i < to; ++i) s += (double) v[(size_t) i] * v[(size_t) i];
    return gainToDb((float) std::sqrt(s / std::max(1, to - from)));
}
static float peakAbs(const std::vector<float>& v, int from, int to)
{
    float p = 0.0f;
    for (int i = from; i < to; ++i) p = std::max(p, std::fabs(v[(size_t) i]));
    return p;
}

static std::unique_ptr<EffectBase> makePedal(int idx, double sr, int block)
{
    std::unique_ptr<EffectBase> e(catalogue()[(size_t) idx].create());
    e->initDefaults();
    e->prepare(sr, block);
    return e;
}

static void testPedal(int idx)
{
    const auto& info = catalogue()[(size_t) idx];
    std::printf("[%s] %s%s%s\n", info.id, info.name, isReal(info) ? "  (based on " : "", isReal(info) ? (std::string(info.basedOn) + ")").c_str() : "");
    std::unique_ptr<EffectBase> e0(info.create());
    const auto ps = e0->params();
    CHECK((int) ps.size() <= PedalEngine::kSlotParams, "%zu params, the board allows %d", ps.size(), PedalEngine::kSlotParams);
    std::vector<std::string> ids;
    for (auto& s : ps)
    {
        for (char ch : s.id) CHECK(std::isalnum((unsigned char) ch) || ch == '_', "bad char in id %s", s.id.c_str());
        CHECK(std::find(ids.begin(), ids.end(), s.id) == ids.end(), "duplicate id %s", s.id.c_str());
        ids.push_back(s.id);
        CHECK(s.max > s.min && s.def >= s.min && s.def <= s.max, "%s: bad range/default", s.id.c_str());
        if (std::isfinite(s.centre)) CHECK(s.centre > s.min && s.centre < s.max, "%s: skew centre outside range", s.id.c_str());
    }
    std::vector<std::string> seen;
    for (auto& row : e0->ui().rows)
        for (auto& panel : row.panels)
            for (auto id : panel.params)
            {
                if (id.size() > 2 && id[1] == ':') id = id.substr(2);
                CHECK(std::find(ids.begin(), ids.end(), id) != ids.end(), "UI refers to unknown param %s", id.c_str());
                CHECK(std::find(seen.begin(), seen.end(), id) == seen.end(), "param %s on the panel twice", id.c_str());
                seen.push_back(id);
            }
    for (auto& id : ids) CHECK(std::find(seen.begin(), seen.end(), id) != seen.end(), "param %s missing from the panel", id.c_str());
    {
        std::string face = info.face, tok;
        std::set<std::string> fs;
        for (size_t i = 0; i <= face.size(); ++i)
        {
            if (i == face.size() || face[i] == ',') { CHECK(std::find(ids.begin(), ids.end(), tok) != ids.end(), "face param %s unknown", tok.c_str()); fs.insert(tok); tok.clear(); }
            else tok += face[i];
        }
        CHECK(fs.size() <= 8, "too many controls on the face");
    }

    // robustness: rates, odd blocks, mono/stereo, hot input
    for (double sr : { 44100.0, 48000.0, 96000.0 })
        for (int block : { 1, 37, 512 })
            for (int nch : { 1, 2 })
            {
                if (block == 1 && sr != 48000.0) continue;
                auto e = makePedal(idx, sr, block);
                Buf b((int) (sr * (block == 1 ? 0.4 : 1.2)));
                guitar(b, sr, 2.0f, 1);
                const bool ok = run(*e, b, nch, block);
                CHECK(ok, "non-finite output sr=%g block=%d ch=%d", sr, block, nch);
                const float pk = std::max(peakAbs(b.ch[0], 0, b.size()), peakAbs(b.ch[1], 0, b.size()));
                CHECK(pk < 16.0f, "output blew up (peak %.2f) sr=%g block=%d ch=%d", pk, sr, block, nch);
            }

    // random automation every block, extremes included
    {
        const double sr = 48000.0;
        auto e = makePedal(idx, sr, 256);
        Random r(99 + (uint32_t) idx);
        Buf b((int) (sr * 3.0));
        guitar(b, sr, 1.5f, 7);
        bool ok = true;
        float pk = 0.0f;
        g_allocs = 0;
        for (int s = 0; s < b.size(); s += 256)
        {
            for (size_t k = 0; k < ps.size(); ++k)
            {
                if (r.uniform() < 0.3f) continue;
                const float u = r.uniform();
                float v = u < 0.15f ? ps[k].min : (u < 0.3f ? ps[k].max : ps[k].min + r.uniform() * (ps[k].max - ps[k].min));
                if (ps[k].kind != ParamKind::Float) v = std::round(v);
                e->setParam((int) k, v);
            }
            float* io[2] { b.ch[0].data() + s, b.ch[1].data() + s };
            const int n = std::min(256, b.size() - s);
            g_trackAllocs = true;
            e->process(io, 2, n);
            g_trackAllocs = false;
            for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) { if (! std::isfinite(io[c][i])) ok = false; pk = std::max(pk, std::fabs(io[c][i])); }
        }
        CHECK(ok && pk < 1.0e3f, "automation stress: non-finite or runaway (peak %.1f)", pk);
        CHECK(g_allocs == 0, "process() allocated %ld times", g_allocs);
    }

    // silence in -> (near) silence out at defaults
    {
        const double sr = 48000.0;
        auto e = makePedal(idx, sr, 512);
        Buf b((int) sr);
        run(*e, b, 2, 512);
        const float pk = peakAbs(b.ch[0], (int) (sr * 0.5), b.size());
        CHECK(pk < 2e-3f, "silence produced output peak %.5f", pk);
    }

    // level at defaults and CPU
    {
        const double sr = 48000.0;
        auto e = makePedal(idx, sr, 512);
        Buf b((int) (sr * 6.0));
        guitar(b, sr, 1.0f, 3);
        const float inDb = rmsDb(b.ch[0], 0, b.size());
        const auto t0 = std::chrono::steady_clock::now();
        run(*e, b, 2, 512);
        const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        const float outDb = rmsDb(b.ch[0], 0, b.size());
        const float pk = peakAbs(b.ch[0], 0, b.size());
        std::printf("  level %+5.1f dB  peak %5.1f dBFS  CPU %.2f%%  latency %d\n", outDb - inDb, gainToDb(pk), secs / 6.0 * 100.0, e->latencySamples());
        CHECK(std::fabs(outDb - inDb) < 14.0f, "default level change %.1f dB is too big", outDb - inDb);
    }
}

static void setSlot(PedalEngine& eng, int s, const char* id, int lane = 0)
{
    const auto specs = eng.setSlotType(s, findPedal(id));
    for (size_t k = 0; k < specs.size(); ++k) eng.setParam(PedalEngine::slotParamIndex(s, (int) k), eng.slotRange(s, (int) k)->norm(specs[k].def));
    eng.setParam(PedalEngine::onIndex(s), 1.0f);
    eng.setParam(PedalEngine::laneIndex(s), (float) lane);
}

static void testEngine()
{
    std::printf("[engine]\n");
    const double sr = 48000.0;
    const auto& cat = catalogue();
    int real = 0;
    std::set<std::string> idset;
    for (auto& c : cat) { real += isReal(c) ? 1 : 0; idset.insert(c.id); }
    std::printf("  %zu pedals: %d modelled on real pedals, %zu OCR originals (incl. amp head)\n", cat.size(), real, cat.size() - (size_t) real);
    CHECK(real == 15, "expected 15 real-pedal models, found %d", real);
    CHECK(idset.size() == cat.size(), "duplicate pedal ids");

    // every pedal loads and plays inside the engine
    {
        auto eng = std::make_unique<PedalEngine>();
        eng->initDefaults();
        eng->prepare(sr, 512);
        for (size_t t = 0; t < cat.size(); ++t)
        {
            const int s = (int) (t % PedalEngine::kSlots);
            setSlot(*eng, s, cat[t].id, (int) (t % 3));
            Buf b((int) (sr * 0.2)); guitar(b, sr, 1.0f, (uint32_t) t + 1);
            CHECK(run(*eng, b, 2, 512), "%s inside the board produced non-finite output", cat[t].id);
        }
    }

    // parallel routing: OD-808 alone on PATH A. Blend 100% (all B = dry) must give the dry signal, delayed by the
    // board's reported latency (the A path's oversampling latency) - i.e. the lanes are time-aligned.
    {
        PedalEngine eng;
        eng.initDefaults();
        eng.prepare(sr, 256);
        setSlot(eng, 0, "od808", PedalEngine::PathA);
        eng.setParam(PedalEngine::kBlend, 100.0f);
        Buf b((int) (sr * 0.5)); guitar(b, sr, 1.0f, 5);
        Buf ref = b;
        run(eng, b, 2, 256);
        const int lat = eng.latencySamples();
        CHECK(lat > 0, "split with an oversampled pedal should report latency");
        float err = 0.0f;
        for (int i = 2000; i < b.size(); ++i) err = std::max(err, std::fabs(b.ch[0][(size_t) i] - ref.ch[0][(size_t) (i - lat)]));
        CHECK(err < 1e-4f, "B path (dry) not time-aligned with the reported latency (err %.5f, latency %d)", err, lat);
        std::printf("  parallel split latency-aligned: latency %d samples, dry error %.1e\n", lat, err);
        // blend 0 = all A: must differ from dry (the drive is in)
        PedalEngine e2;
        e2.initDefaults();
        e2.prepare(sr, 256);
        setSlot(e2, 0, "od808", PedalEngine::PathA);
        e2.setParam(PedalEngine::kBlend, 0.0f);
        Buf c((int) (sr * 0.5)); guitar(c, sr, 1.0f, 5);
        run(e2, c, 2, 256);
        float diff = 0.0f;
        for (int i = 2000; i < c.size(); ++i) diff = std::max(diff, std::fabs(c.ch[0][(size_t) i] - ref.ch[0][(size_t) (i - lat)]));
        CHECK(diff > 1e-2f, "A path does not carry the pedal");
    }

    // trails: a delay switched off keeps ringing; a drive switched off is silent after the input stops
    {
        PedalEngine eng;
        eng.initDefaults();
        eng.prepare(sr, 512);
        setSlot(eng, 0, "nebula");
        eng.setParam(PedalEngine::slotParamIndex(0, PedalNebula::kMix), 1.0f);
        Buf b((int) (sr * 1.0)); guitar(b, sr, 1.0f, 9);
        for (int i = (int) (sr * 0.5); i < b.size(); ++i) b.ch[0][(size_t) i] = b.ch[1][(size_t) i] = 0.0f;
        for (int s = 0; s < b.size(); s += 512)
        {
            if (s >= (int) (sr * 0.5)) eng.setParam(PedalEngine::onIndex(0), 0.0f);
            float* io[2] { b.ch[0].data() + s, b.ch[1].data() + s };
            eng.process(io, 2, std::min(512, b.size() - s));
        }
        const float tailDb = rmsDb(b.ch[0], (int) (sr * 0.6), b.size());
        CHECK(tailDb > -50.0f, "no delay trail after bypass (%.1f dB)", tailDb);
        std::printf("  trails after bypass: %.1f dB\n", tailDb);
    }

    // full board under automation: no allocation, finite
    {
        auto eng = std::make_unique<PedalEngine>();
        eng->initDefaults();
        eng->prepare(sr, 512);
        for (int s = 0; s < PedalEngine::kSlots; ++s) setSlot(*eng, s, cat[(size_t) ((s * 7 + 2) % cat.size())].id, s % 3);
        Random r(8);
        Buf b((int) (sr * 2.0)); guitar(b, sr, 1.0f, 77);
        g_allocs = 0;
        bool ok = true;
        for (int st = 0; st + 512 <= b.size(); st += 512)
        {
            for (int k = 0; k < 30; ++k) eng->setParam(PedalEngine::slotParamIndex((int) (r.uniform() * 12), (int) (r.uniform() * 12)), r.uniform());
            for (int k = 0; k < 3; ++k) { const int s = (int) (r.uniform() * 12); eng->setParam(PedalEngine::laneIndex(s), std::floor(r.uniform() * 3.0f)); eng->setParam(PedalEngine::onIndex(s), r.uniform() < 0.8f ? 1.0f : 0.0f); }
            float* io[2] { b.ch[0].data() + st, b.ch[1].data() + st };
            g_trackAllocs = true;
            eng->process(io, 2, 512);
            g_trackAllocs = false;
            for (int i = 0; i < 512; ++i) ok = ok && std::isfinite(io[0][i]) && std::isfinite(io[1][i]);
        }
        CHECK(g_allocs == 0, "full board allocated %ld times on the audio thread", g_allocs);
        CHECK(ok, "full board produced non-finite output under automation");
        const auto t0 = std::chrono::steady_clock::now();
        Buf c((int) (sr * 5.0)); guitar(c, sr, 1.0f, 3);
        run(*eng, c, 2, 512);
        std::printf("  full 12-pedal board CPU %.1f%% of one core\n", std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() / 5.0 * 100.0);

        // swap pedals and reorder from another thread while audio runs
        std::atomic<bool> stop { false };
        std::thread ui([&] {
            Random rr(3);
            int o[PedalEngine::kSlots];
            for (int i = 0; i < PedalEngine::kSlots; ++i) o[i] = i;
            for (int it = 0; it < 80 && ! stop.load(); ++it)
            {
                eng->setSlotType((int) (rr.uniform() * 12), (int) (rr.uniform() * (float) cat.size()) - (rr.uniform() < 0.2f ? 1000 : 0));
                std::swap(o[(int) (rr.uniform() * 12)], o[(int) (rr.uniform() * 12)]);
                eng->setOrder(o);
                eng->collectGarbage();
            }
        });
        for (int rep = 0; rep < 6; ++rep) { guitar(c, sr, 1.0f, (uint32_t) rep); ok = run(*eng, c, 2, 256) && ok; }
        stop.store(true);
        ui.join();
        CHECK(ok, "board went non-finite while pedals were swapped");
    }

    // factory boards: known pedals, known params, values in range, and each plays clean
    for (auto& board : factoryBoards())
    {
        CHECK((int) board.slots.size() <= PedalEngine::kSlots, "board '%s' has too many pedals", board.name);
        PedalEngine eng;
        eng.initDefaults();
        eng.prepare(sr, 512);
        int s = 0;
        for (auto& bs : board.slots)
        {
            const int t = findPedal(bs.pedal);
            CHECK(t >= 0, "board '%s': unknown pedal %s", board.name, bs.pedal);
            if (t < 0) continue;
            setSlot(eng, s, bs.pedal, bs.lane);
            const auto specs = eng.slotSpecs(s);
            for (auto& kv : bs.values)
            {
                auto it = std::find_if(specs.begin(), specs.end(), [&](const ParamSpec& sp) { return sp.id == kv.first; });
                CHECK(it != specs.end(), "board '%s': %s has no param %s", board.name, bs.pedal, kv.first.c_str());
                if (it == specs.end()) continue;
                CHECK(kv.second >= it->min && kv.second <= it->max, "board '%s': %s.%s = %.2f out of range", board.name, bs.pedal, kv.first.c_str(), kv.second);
                eng.setParam(PedalEngine::slotParamIndex(s, (int) (it - specs.begin())), eng.slotRange(s, (int) (it - specs.begin()))->norm(kv.second));
            }
            ++s;
        }
        eng.setParam(PedalEngine::kBlend, board.blend);
        eng.setParam(PedalEngine::kOutput, board.output);
        Buf b((int) (sr * 2.0)); guitar(b, sr, 1.0f, 4);
        const float inDb = rmsDb(b.ch[0], 0, b.size());
        CHECK(run(eng, b, 2, 512), "board '%s' produced non-finite output", board.name);
        const float pk = peakAbs(b.ch[0], 0, b.size());
        std::printf("  board %-22s level %+5.1f dB  peak %5.1f dBFS\n", board.name, rmsDb(b.ch[0], 0, b.size()) - inDb, gainToDb(pk));
        CHECK(pk < dbToGain(3.0f), "board '%s' is too loud", board.name);
        CHECK(std::fabs(rmsDb(b.ch[0], 0, b.size()) - inDb) < 6.0f, "board '%s' level is far from the others", board.name);
    }
}

static void testTuner()
{
    std::printf("[tuner]\n");
    PitchDetector pd;
    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        const int n = fs > 60000.0 ? 4096 : 2048;
        std::vector<float> x((size_t) n);
        Random r(3);
        float worst = 0.0f;
        for (double f0 : { 82.41, 110.0, 146.83, 196.0, 246.94, 329.63, 440.0, 659.26, 112.0 })
        {
            for (int i = 0; i < n; ++i)
            {
                const double t = i / fs;
                double v = 0.0;
                for (int h = 1; h <= 12; ++h) v += std::sin(kTwoPi * f0 * h * t + h) / (h * 0.8) * (h == 12 ? 3.0 : 1.0);   // loud 12th harmonic
                x[(size_t) i] = (float) (0.3 * v) + 0.01f * r.bipolar();
            }
            const float g = pd.detect(x.data(), n, fs);
            worst = std::max(worst, (float) std::fabs(1200.0 * std::log2(std::max(1.0f, g) / f0)));
        }
        std::printf("  %g Hz: worst error %.2f cents over the open strings + A440 + E5\n", fs, worst);
        CHECK(worst < 1.0f, "tuner off by %.2f cents at %g Hz", worst, fs);
        for (auto& v : x) v = 0.3f * r.bipolar();
        CHECK(pd.detect(x.data(), n, fs) == 0.0f, "tuner reads a pitch from white noise");
    }
}

int main(int argc, char** argv)
{
    const auto& cat = catalogue();
    for (size_t i = 0; i < cat.size(); ++i)
    {
        if (argc > 1 && std::string(argv[1]) != cat[i].id && std::string(argv[1]) != "engine") continue;
        if (argc > 1 && std::string(argv[1]) == "engine") break;
        testPedal((int) i);
    }
    if (argc == 1 || std::string(argv[1]) == "engine") { testEngine(); testTuner(); }
    std::printf(failures ? "  -> %d FAILURE(S)\n" : "  -> ok\n", failures);
    return failures ? 1 : 0;
}
