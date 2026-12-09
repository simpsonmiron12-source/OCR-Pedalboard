// OCR Amp Head (from the OCR Amp Sim)
// Guitar / bass amp in a box: tight input filter and noise gate, one to three cascaded triode preamp stages
// (Clean / Crunch / Lead channels) with interstage coupling, a passive-style 3-band tone stack between
// the stages, a pentode power amp with presence and sag, and a speaker-cabinet model (1x12 open,
// 2x12 vintage, 4x12 modern) with an off-axis mic. All nonlinear stages run 4x oversampled.
#pragma once
#include "FxDSP.h"
#include "FactoryPresets.h"

namespace fx {

class AmpSim : public EffectBase
{
public:
    enum { kChannel, kGain, kBass, kMid, kTreble, kPresence, kCab, kMic, kGate, kMaster };

    UILayout ui() const override
    {
        UILayout l;
        l.displays = { Display::VULevel, Display::LCD };
        l.rows.push_back({ { { "PREAMP", { "channel", "L:gain", "gate" } }, { "TONE STACK", { "bass", "mid", "treble", "presence" } } } });
        l.rows.push_back({ { { "CABINET", { "cab", "mic" } }, { "POWER", { "L:master" } } } });
        return l;
    }
    std::vector<ParamSpec> params() const override
    {
        return { C("channel", "Channel", { "Clean", "Crunch", "Lead" }, 1),
                 P("gain", "Gain", 0, 100, 55, "%"),
                 P("bass", "Bass", 0, 10, 5, ""), P("mid", "Middle", 0, 10, 6, ""), P("treble", "Treble", 0, 10, 6, ""),
                 P("presence", "Presence", 0, 10, 5, ""),
                 C("cab", "Cabinet", { "Off (DI)", "1x12 Open", "2x12 Vintage", "4x12 Modern" }, 3),
                 P("mic", "Mic Position", 0, 100, 30, "%"),
                 P("gate", "Gate", -90, -30, -75, "dB"),
                 P("master", "Master", -30, 12, -6, "dB") };
    }
    std::vector<Preset> presets() const override { return factoryPresets_AmpSim(); }
    int latencySamples() const override { return stage.latency(); }

    void prepare(double s, int mb) override
    {
        sr = s; maxBlock = mb;
        stage.prepare(2, mb);
        osr = sr * 4.0;
        gateEnv.setup(1.0f, 80.0f, sr);
        out.reset(sr, 30.0f);
        for (auto& d : dcb) d.prepare(osr);
        reset();
    }
    void reset() override
    {
        stage.reset(); inHp.reset(); cpl1.reset(); cpl2.reset(); bass.reset(); mid.reset(); treb.reset();
        pres.reset(); cabHp.reset(); cabLp.reset(); cabRes.reset(); cabNotch.reset(); cabLp2.reset(); gateEnv.reset(); gateG = 1.0f;
        for (auto& d : dcb) d.reset();
        sag = 0.0f;
    }

    void process(float* const* io, int nch, int n) override
    {
        const int ch = clampv(pi(kChannel), 0, 2);
        const float g = p(kGain) * 0.01f;
        const float preGain = ch == 0 ? 1.0f + g * 6.0f : (ch == 1 ? 2.0f + g * 30.0f : 4.0f + g * 90.0f);
        const int stages = ch + 1;
        auto knobDb = [](float v) { return (v - 5.0f) * 2.6f; };
        inHp.setup(FilterType::HighPass, sr, ch == 2 ? 110.0f : 70.0f, 0.7f);
        cpl1.setup(FilterType::HighPass, osr, 30.0f + 80.0f * ch, 0.6f);
        cpl2.setup(FilterType::HighPass, osr, 25.0f + 60.0f * ch, 0.6f);
        bass.setup(FilterType::LowShelf, osr, 120.0f, 0.6f, knobDb(p(kBass)));
        mid.setup(FilterType::Bell, osr, 650.0f, 0.7f, knobDb(p(kMid)) - 2.5f);
        treb.setup(FilterType::HighShelf, osr, 2600.0f, 0.6f, knobDb(p(kTreble)));
        pres.setup(FilterType::HighShelf, sr, 4200.0f, 0.7f, (p(kPresence) - 5.0f) * 1.6f);
        setupCab();
        const float gateTh = dbToGain(p(kGate));
        out.setTarget(dbToGain(p(kMaster)) / std::sqrt(preGain) * 2.2f);

        // gate + tight input at base rate
        for (int i = 0; i < n; ++i)
        {
            float pk = 0.0f;
            for (int c = 0; c < nch; ++c) { io[c][i] = inHp.process(io[c][i], c); pk = std::max(pk, std::fabs(io[c][i])); }
            const float e = gateEnv.process(pk);
            const float target = e > gateTh ? 1.0f : 0.0f;
            gateG += (target - gateG) * (target > gateG ? 0.02f : 0.0015f);
            for (int c = 0; c < nch; ++c) io[c][i] *= gateG;
        }
        stage.run(io, nch, n, [&](float* u, int len, int c) {
            for (int i = 0; i < len; ++i)
            {
                float v = u[i] * preGain;
                v = shape::triode(v, 0.18f);                                         // V1a
                v = cpl1.process(v, c);
                if (stages >= 2) v = shape::triode(v * (2.5f + g * 3.0f), 0.22f);    // V1b
                v = treb.process(mid.process(bass.process(v, c), c), c);             // tone stack
                if (stages >= 3) v = shape::triode(cpl2.process(v, c) * (2.0f + g * 4.0f), 0.25f);   // V2a (lead)
                // power amp with supply sag: sustained level pulls the headroom down a little
                sag += (std::fabs(v) - sag) * 0.0002f;
                const float head = 1.0f / (1.0f + sag * 0.5f);
                v = shape::pentode(v * 1.2f * head, 0.05f) / head;
                u[i] = dcb[c].process(v);
            }
        });
        for (int i = 0; i < n; ++i)
        {
            const float og = out.next();
            for (int c = 0; c < nch; ++c)
            {
                float v = pres.process(io[c][i], c);
                if (cabOn) v = cabLp2.process(cabNotch.process(cabRes.process(cabLp.process(cabHp.process(v, c), c), c), c), c);
                io[c][i] = v * og;
            }
        }
    }

private:
    void setupCab()
    {
        const int cab = clampv(pi(kCab), 0, 3);
        cabOn = cab > 0;
        if (! cabOn) return;
        const float mic = p(kMic) * 0.01f;    // 0 = centre of the cone (bright), 1 = edge (dark)
        static const float hpF[] { 0, 90, 75, 65 }, resF[] { 0, 140, 110, 95 }, resG[] { 0, 3.0f, 4.0f, 5.5f },
                           lpF[] { 0, 5200, 4300, 4800 }, notchF[] { 0, 2100, 1700, 2400 };
        cabHp.setup(FilterType::HighPass, sr, hpF[cab], 0.75f);
        cabRes.setup(FilterType::Bell, sr, resF[cab], 1.4f, resG[cab]);
        cabNotch.setup(FilterType::Bell, sr, notchF[cab], 2.0f, -5.0f);
        const float lp = lpF[cab] * (1.0f - 0.45f * mic);
        cabLp.setup(FilterType::LowPass, sr, std::min(lp, (float) (sr * 0.45)), 1.1f);
        cabLp2.setup(FilterType::LowPass, sr, std::min(lp * 1.6f, (float) (sr * 0.45)), 0.6f);
    }

    OSStage stage;
    double osr = 192000.0;
    SVF inHp, cpl1, cpl2, bass, mid, treb, pres, cabHp, cabLp, cabRes, cabNotch, cabLp2;
    EnvFollower gateEnv;
    DCBlocker dcb[2];
    Smoothed out;
    float gateG = 1.0f, sag = 0.0f;
    bool cabOn = true;
};

#ifndef FX_NO_PLUGIN_ALIAS
using PluginEffect = AmpSim;
#endif
} // namespace fx
