// FxSuite - framework-independent effect interface.
// Every plugin implements one class derived from EffectBase in plugins/<Name>/Effect.h
// and exposes it as `using PluginEffect = <ClassName>;`.
// The JUCE wrapper (shared/plugin) turns the ParamSpec list into host parameters automatically.
#pragma once

#include "Common.h"
#include <functional>

namespace fx {

enum class ParamKind { Float, Choice, Toggle };

struct ParamSpec
{
    std::string id;           // stable host ID - never rename after release (breaks saved sessions)
    std::string name;         // display name
    std::string unit;         // "dB", "ms", "Hz", "%", ...
    ParamKind kind = ParamKind::Float;
    float min = 0.0f, max = 1.0f, def = 0.0f;
    float centre = std::numeric_limits<float>::quiet_NaN(); // value shown at knob centre (skew)
    float step = 0.0f;
    std::vector<std::string> choices;
};

inline ParamSpec P(std::string id, std::string name, float mn, float mx, float def, std::string unit = {},
                   float centre = std::numeric_limits<float>::quiet_NaN(), float step = 0.0f)
{
    ParamSpec s;
    s.id = std::move(id); s.name = std::move(name); s.unit = std::move(unit);
    s.min = mn; s.max = mx; s.def = def; s.centre = centre; s.step = step;
    return s;
}
inline ParamSpec C(std::string id, std::string name, std::vector<std::string> choices, int def = 0)
{
    ParamSpec s;
    s.id = std::move(id); s.name = std::move(name); s.kind = ParamKind::Choice;
    s.choices = std::move(choices);
    s.min = 0.0f; s.max = (float) (s.choices.size() - 1); s.def = (float) def; s.step = 1.0f;
    return s;
}
inline ParamSpec T(std::string id, std::string name, bool def = false)
{
    ParamSpec s;
    s.id = std::move(id); s.name = std::move(name); s.kind = ParamKind::Toggle;
    s.min = 0.0f; s.max = 1.0f; s.def = def ? 1.0f : 0.0f; s.step = 1.0f;
    return s;
}

// ---------------------------------------------------------------------------------------------
// UI description. The editor builds the hardware front panel from this - no JUCE needed here.
// Param ids in a panel may carry a size prefix: "L:" large knob, "S:" small knob (default medium).
// ---------------------------------------------------------------------------------------------
enum class Display { LCD, EQGraph, VUGainReduction, VULevel, Goniometer };

struct UIPanel
{
    std::string title;
    std::vector<std::string> params;
    bool faders = false;          // vertical hardware faders instead of knobs (graphic EQ)
};
struct UIRow { std::vector<UIPanel> panels; };
struct UILayout
{
    std::vector<Display> displays { Display::LCD };   // top strip, left to right
    std::vector<UIRow> rows;
};

// A draggable point on the EQ screen. x = frequency parameter, y = gain (dB axis) or any parameter
// (whole height = its range), mouse wheel = q. visible() can hide it (e.g. band switched off).
struct EQNode
{
    int xParam = -1, yParam = -1, qParam = -1;
    bool yIsDb = true;
    std::string label;
    std::function<bool(const float*)> visible;
};

// A factory preset: parameter id -> value (anything not listed stays at its default).
struct Preset
{
    std::string name;
    std::vector<std::pair<std::string, float>> values;
    std::string group;          // menu section (e.g. "Vocal Leveler"); empty = top level
};

class EffectBase
{
public:
    virtual ~EffectBase() = default;

    // --- description -------------------------------------------------------
    virtual std::vector<ParamSpec> params() const = 0;
    virtual const char* meterLabel() const { return nullptr; } // e.g. "GR" -> editor shows a meter
    virtual float meterMin() const { return 0.0f; }
    virtual float meterMax() const { return 24.0f; }
    virtual bool wantsFile() const { return false; }           // e.g. convolution IR loader
    virtual UILayout ui() const
    {
        UILayout l;
        UIPanel p { "CONTROLS", {}, false };
        for (auto& s : params()) p.params.push_back(s.id);
        l.rows.push_back({ { p } });
        return l;
    }
    // EQ screen: magnitude (dB) at `freq` for the parameter values `v` (indexed like params()).
    virtual bool hasResponse() const { return false; }
    virtual double responseDb(const float* /*v*/, double /*freq*/, double /*sampleRate*/) const { return 0.0; }
    virtual std::vector<EQNode> eqNodes() const { return {}; }
    virtual float graphRangeDb() const { return 18.0f; }
    virtual const char* fileTypes() const { return "*.wav;*.aif;*.aiff;*.flac"; }
    virtual std::vector<Preset> presets() const { return {}; }

    // --- lifecycle (non-realtime) ---------------------------------------------
    void initDefaults()
    {
        auto ps = params();
        values.resize(ps.size());
        for (size_t i = 0; i < ps.size(); ++i) values[i] = ps[i].def;
    }
    virtual void prepare(double sampleRate, int maxBlockSize) = 0;
    virtual void reset() {}
    // Called on a background/message thread. data = [channel][sample].
    virtual void loadFile(const std::vector<std::vector<float>>& /*data*/, double /*fileSampleRate*/) {}

    // --- realtime ----------------------------------------------------------------
    virtual void process(float* const* io, int numChannels, int numSamples) = 0;
    virtual int latencySamples() const { return 0; }
    virtual double tailSeconds() const { return 0.0; }
    virtual float meterValue() const { return 0.0f; } // positive dB of gain reduction etc.
    // CPU saver: the wrapper stops calling process() once the input has been silent for longer than
    // tailSeconds(). Effects that make sound on their own (freeze, self-oscillation, noise) return false.
    virtual bool canSleep() const { return true; }

    void setParam(int index, float v) { if (index >= 0 && index < (int) values.size()) values[(size_t) index] = v; }
    float getParam(int index) const { return values[(size_t) index]; }
    int numParams() const { return (int) values.size(); }
    void setTransport(double hostBpm) { if (hostBpm > 1.0) bpm = hostBpm; }
    // Host transport (beat position in quarter notes at the start of the next block). Without a playing host
    // the beat-synced effects run on their own clock.
    void setTransport(double hostBpm, double ppqPos, bool isPlaying)
    {
        setTransport(hostBpm);
        hostPpq = ppqPos;
        hostPlaying = isPlaying;
    }

protected:
    float p(int i) const { return values[(size_t) i]; }
    int pi(int i) const { return (int) std::lround(values[(size_t) i]); }
    bool pb(int i) const { return values[(size_t) i] >= 0.5f; }

    std::vector<float> values;
    double sr = 44100.0;
    int maxBlock = 512;
    double bpm = 120.0;
    double hostPpq = 0.0;
    bool hostPlaying = false;
};

} // namespace fx
