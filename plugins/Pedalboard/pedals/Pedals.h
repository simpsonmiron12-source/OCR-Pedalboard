// OCR Pedalboard - the pedal catalogue: 15 models of real pedals, 15 OCR originals, and the bonus amp head.
//
// TRADEMARKS: the names of the real pedals (and their makers) are trademarks of their owners. They appear here
// only to describe which circuit each model is based on. OCR Audio is not affiliated with, endorsed by or
// sponsored by any of them. The enclosure artwork is OCR's own - no maker's logos or graphics are reproduced.
// To change what the pedals show, edit this table only.
#pragma once
#include "Drives.h"
#include "Fuzz.h"
#include "Dynamics.h"
#include "Modulation.h"
#include "Time.h"
#include "FilterPitch.h"
#define FX_NO_PLUGIN_ALIAS
#include "AmpHead/Effect.h"
#undef FX_NO_PLUGIN_ALIAS

namespace fx::pedal {

enum class KnobStyle { Black, Chrome, Cream, Cap, Chicken };
enum class Finish { Gloss, Hammertone, Sparkle, Brushed, Matte, Tolex };
enum class Body { Stomp, Wide, Wah, Amp };

struct PedalInfo
{
    const char* id;            // stable id saved in sessions and board presets - never rename
    const char* name;          // the model name printed on the enclosure
    const char* basedOn;       // the real pedal it models ("" = OCR original)
    const char* category;      // browser group
    const char* blurb;         // one line for the browser / detail panel
    uint32_t colour;           // enclosure paint (ARGB)
    uint32_t ink;              // printing on the enclosure
    KnobStyle knobs;
    Finish finish;
    Body body;
    const char* face;          // parameter ids on the pedal face (comma separated); the rest live in the detail panel
    EffectBase* (*create)();
};

inline bool isReal(const PedalInfo& p) { return p.basedOn != nullptr && p.basedOn[0] != 0; }

inline const std::vector<PedalInfo>& catalogue()
{
    using K = KnobStyle; using F = Finish; using B = Body;
    static const std::vector<PedalInfo> c {
        // ---------------------------------------------------------------- drive & boost
        { "od808", "OD-808", "Ibanez TS808 Tube Screamer", "Drive", "Mid-hump overdrive, feedback-diode clipping",
          0xff1f6e5a, 0xfff3ead2, K::Black, F::Sparkle, B::Stomp, "drive,tone,level", [] { return (EffectBase*) new PedalTS808(); } },
        { "goldhorse", "GOLD HORSE", "Klon Centaur", "Drive", "Clean + germanium-clipped sum, huge headroom",
          0xffa07a3c, 0xff2a1a0c, K::Cream, F::Brushed, B::Stomp, "gain,treble,output", [] { return (EffectBase*) new PedalKlon(); } },
        { "vermin", "VERMIN", "ProCo RAT", "Drive", "Op-amp distortion, hard diodes, FILTER knob",
          0xff2b3440, 0xffeef2f6, K::Black, F::Hammertone, B::Stomp, "dist,filter,volume", [] { return (EffectBase*) new PedalRAT(); } },
        { "emberdist", "EMBER DIST", "Boss DS-1 Distortion", "Drive", "Transistor + op-amp into hard clipping, scoop tone",
          0xffb8431f, 0xff111111, K::Black, F::Gloss, B::Stomp, "tone,level,dist", [] { return (EffectBase*) new PedalDS1(); } },
        { "cobaltdrive", "COBALT DRIVE", "Boss BD-2 Blues Driver", "Drive", "Two-stage discrete drive, amp-like breakup",
          0xff1d4ea8, 0xfff2f4f8, K::Black, F::Gloss, B::Stomp, "level,tone,gain", [] { return (EffectBase*) new PedalBD2(); } },
        { "royalboost", "ROYAL BOOST", "", "Drive", "Clean boost with JFET colour, bass, treble, bright",
          0xffe8e6e1, 0xff4b2a7a, K::Chrome, F::Gloss, B::Stomp, "boost,bass,treble,colour,bright", [] { return (EffectBase*) new PedalRoyalBoost(); } },
        { "sovereign", "SOVEREIGN", "", "Drive", "Four drive voices, 3-band EQ + sweepable mid, clean blend",
          0xff1b2340, 0xffe2c27a, K::Cap, F::Sparkle, B::Wide, "gain,mid,treble,level,voice", [] { return (EffectBase*) new PedalSovereign(); } },
        { "monarch", "MONARCH", "", "Drive", "High-gain amp channel: tight, 3 stages, EQ, smart gate",
          0xff2a0d10, 0xffff4a3a, K::Black, F::Matte, B::Wide, "gain,tight,bass,mid,treble,level", [] { return (EffectBase*) new PedalMonarch(); } },
        // ---------------------------------------------------------------- fuzz
        { "roundfuzz", "ROUND FUZZ", "Dallas Arbiter Fuzz Face", "Fuzz", "Germanium two-transistor fuzz, cleans up with your guitar",
          0xff8e1b1b, 0xfff4efe6, K::Chicken, F::Sparkle, B::Stomp, "fuzz,volume,guitar", [] { return (EffectBase*) new PedalFuzzFace(); } },
        { "ramsfuzz", "RAM'S FUZZ", "Electro-Harmonix Big Muff Pi (Ram's Head)", "Fuzz", "Two clipping stages and the scooped tone stack",
          0xffd9d2c0, 0xff7a1420, K::Black, F::Gloss, B::Stomp, "volume,tone,sustain", [] { return (EffectBase*) new PedalBigMuff(); } },
        { "octavecrown", "OCTAVE CROWN", "", "Fuzz", "Octave-up + sub-octave fuzz with clean blend",
          0xff8fbf2a, 0xff10180a, K::Black, F::Gloss, B::Stomp, "fuzz,up,sub,level", [] { return (EffectBase*) new PedalOctaveFuzz(); } },
        // ---------------------------------------------------------------- dynamics
        { "redsqueeze", "RED SQUEEZE", "MXR Dyna Comp", "Dynamics", "OTA compressor: squish, sustain, snappy attack",
          0xffa3162a, 0xfff5f0f0, K::Black, F::Gloss, B::Stomp, "output,sens", [] { return (EffectBase*) new PedalDynaComp(); } },
        { "crowncomp", "CROWN COMP", "", "Dynamics", "Studio compressor: attack, release, blend, auto makeup",
          0xff4b2a7a, 0xffe9ddff, K::Chrome, F::Brushed, B::Stomp, "sustain,attack,blend,level", [] { return (EffectBase*) new PedalCrownComp(); } },
        { "silencer", "SILENCER", "", "Dynamics", "Noise gate with hysteresis, hold and TRACK mode",
          0xff161618, 0xffb36bff, K::Cap, F::Matte, B::Stomp, "thresh,decay,mode", [] { return (EffectBase*) new PedalSilencer(); } },
        // ---------------------------------------------------------------- modulation
        { "aquachorus", "AQUA CHORUS", "Boss CE-2 Chorus", "Modulation", "Warm bucket-brigade chorus",
          0xff5fb3b0, 0xff0f2a2a, K::Black, F::Gloss, B::Stomp, "rate,depth", [] { return (EffectBase*) new PedalCE2(); } },
        { "swirl90", "SWIRL 90", "MXR Phase 90", "Modulation", "Four-stage phaser, script or block voicing",
          0xffe0b01d, 0xff1b1406, K::Black, F::Gloss, B::Stomp, "speed,script", [] { return (EffectBase*) new PedalPhase90(); } },
        { "silverjet", "SILVER JET", "Electro-Harmonix Electric Mistress", "Modulation", "BBD flanger with filter-matrix freeze",
          0xffb9bcc2, 0xff1b1c22, K::Black, F::Brushed, B::Stomp, "rate,range,color,matrix", [] { return (EffectBase*) new PedalMistress(); } },
        { "lampvibe", "LAMP VIBE", "Shin-ei Uni-Vibe", "Modulation", "Lamp-and-photocell phase swirl, chorus or vibrato",
          0xff5a3a24, 0xfff1dfb2, K::Chicken, F::Hammertone, B::Wide, "speed,intensity,volume,mode", [] { return (EffectBase*) new PedalUniVibe(); } },
        { "prism", "PRISM", "", "Modulation", "Stereo tri-chorus, up to 3 voices, vibrato mode",
          0xff2e6f86, 0xffe6fbff, K::Chrome, F::Sparkle, B::Stomp, "rate,depth,mix,voices", [] { return (EffectBase*) new PedalPrismChorus(); } },
        { "velvettrem", "VELVET TREM", "", "Modulation", "Opto / bias / harmonic / square / pan tremolo, tempo sync",
          0xff6e1430, 0xfff6e3c8, K::Cream, F::Sparkle, B::Stomp, "rate,depth,shape,sync", [] { return (EffectBase*) new PedalVelvetTrem(); } },
        // ---------------------------------------------------------------- delay
        { "bucketecho", "BUCKET ECHO", "Boss DM-2 Delay", "Delay", "Dark analog bucket-brigade delay",
          0xff8c3c6e, 0xfff7ecf3, K::Black, F::Gloss, B::Stomp, "repeat,echo,intensity", [] { return (EffectBase*) new PedalDM2(); } },
        { "spacetape", "SPACE TAPE 201", "Roland RE-201 Space Echo", "Delay", "Three-head tape echo with spring reverb",
          0xff434a34, 0xffe8e2c8, K::Chicken, F::Hammertone, B::Wide, "rate,intensity,echo,reverb,mode", [] { return (EffectBase*) new PedalSpaceEcho(); } },
        { "nebula", "NEBULA", "", "Delay", "Stereo / ping-pong / dual delay, sync, mod, ducking",
          0xff1a1f4d, 0xff9fd3ff, K::Cap, F::Sparkle, B::Wide, "time,feedback,mix,mod,mode", [] { return (EffectBase*) new PedalNebula(); } },
        // ---------------------------------------------------------------- reverb
        { "halo", "HALO", "", "Reverb", "Shimmer reverb: pitch in the feedback loop",
          0xffd8d2ec, 0xff3a2456, K::Chrome, F::Gloss, B::Stomp, "decay,shimmer,mix,interval", [] { return (EffectBase*) new PedalHalo(); } },
        { "cathedral", "CATHEDRAL", "", "Reverb", "Room / plate / hall / cathedral reverb",
          0xff4a4e57, 0xffe9e4d8, K::Cap, F::Hammertone, B::Stomp, "decay,tone,mix,type", [] { return (EffectBase*) new PedalCathedral(); } },
        { "dripspring", "DRIP SPRING", "", "Reverb", "Two-spring tank with dwell and drip",
          0xff2bb3a6, 0xff0b1f1d, K::Cream, F::Gloss, B::Stomp, "dwell,tone,mix", [] { return (EffectBase*) new PedalSpring(); } },
        // ---------------------------------------------------------------- filter, pitch, EQ, amp
        { "weeperwah", "WEEPER", "Dunlop Cry Baby GCB95", "Filter & Pitch", "Inductor wah - automate or MIDI-learn the pedal",
          0xff151515, 0xffd9d9d9, K::Black, F::Matte, B::Wah, "pedal,q,auto", [] { return (EffectBase*) new PedalCryBaby(); } },
        { "quantum", "QUANTUM", "", "Filter & Pitch", "Envelope filter: LP/BP/HP, up/down, range, mix",
          0xffc2266e, 0xffffe6f2, K::Black, F::Sparkle, B::Stomp, "sens,reso,range,mix,type", [] { return (EffectBase*) new PedalQuantum(); } },
        { "harmony", "HARMONY", "", "Filter & Pitch", "Two-voice pitch shifter, +-2 octaves",
          0xffc49a2a, 0xff1d1406, K::Chrome, F::Brushed, B::Stomp, "interval,fine,mix,voice2", [] { return (EffectBase*) new PedalHarmony(); } },
        { "precisioneq", "PRECISION EQ", "", "EQ & Amp", "Seven-band graphic EQ",
          0xff8a9099, 0xff101216, K::Black, F::Brushed, B::Stomp, "b100,b200,b400,b800,b1k6,b3k2,b6k4,level", [] { return (EffectBase*) new PedalEQ7(); } },
        // ---------------------------------------------------------------- bonus: the OCR amp at the end of the board
        { "amphead", "OCR AMP HEAD", "", "EQ & Amp", "Three-channel amp + cabinet (bonus, end of board)",
          0xff1c1a18, 0xffe9dcc2, K::Chicken, F::Tolex, B::Amp, "gain,bass,mid,treble,master,channel", [] { return (EffectBase*) new AmpSim(); } },
    };
    return c;
}

inline int findPedal(const std::string& id)
{
    const auto& c = catalogue();
    for (size_t i = 0; i < c.size(); ++i) if (id == c[i].id) return (int) i;
    return -1;
}

inline const std::vector<std::string>& categories()
{
    static const std::vector<std::string> c { "Drive", "Fuzz", "Dynamics", "Modulation", "Delay", "Reverb", "Filter & Pitch", "EQ & Amp" };
    return c;
}

} // namespace fx::pedal
