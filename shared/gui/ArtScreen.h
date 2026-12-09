// OCR Audio FX - the signature screen: an animated picture of what the plug-in does, different per plug-in
// (tape reels, a turntable, a rotating speaker, a step sequencer, a transfer curve, an oscilloscope, a
// spectrum, echo taps, reverb tails, an LFO, a keyboard, glowing valves). It reads the live parameters, the
// output level / audio and the host beat, so it moves with the music.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "Theme.h"

namespace ocrui {

class ArtScreen : public juce::Component, private juce::Timer
{
public:
    struct Source
    {
        std::function<float(const char*)> param;        // real parameter value by id, NaN if the plug-in has none
        std::function<float()> level;                   // output peak, linear
        std::function<float()> meter;                   // the effect's meter (dB of GR, or effect-specific)
        std::function<int(float*, int)> scope;          // newest mono output samples
        std::function<double()> beat;                   // host beat position (quarter notes)
        std::function<double()> bpm;
        std::function<double()> sampleRate;
    };
    ArtScreen(theme::Art art, Source src);
    ~ArtScreen() override { stopTimer(); }
    void paint(juce::Graphics&) override;
    void setHint(const juce::String& h) { hint = h; }
    void setTitle(const juce::String& t) { title = t; }

private:
    void timerCallback() override;
    float p(const char* id, float fallback) const;
    void tapeReels(juce::Graphics&, juce::Rectangle<float>);
    void turntable(juce::Graphics&, juce::Rectangle<float>);
    void rotor(juce::Graphics&, juce::Rectangle<float>);
    void stepGrid(juce::Graphics&, juce::Rectangle<float>);
    void transfer(juce::Graphics&, juce::Rectangle<float>);
    void scopeView(juce::Graphics&, juce::Rectangle<float>);
    void spectrum(juce::Graphics&, juce::Rectangle<float>);
    void echoTaps(juce::Graphics&, juce::Rectangle<float>);
    void decayTail(juce::Graphics&, juce::Rectangle<float>, bool reverse);
    void lfoWave(juce::Graphics&, juce::Rectangle<float>);
    void keyboard(juce::Graphics&, juce::Rectangle<float>);
    void tubes(juce::Graphics&, juce::Rectangle<float>);

    theme::Art art;
    Source src;
    juce::String hint, title;
    double spin = 0.0, spin2 = 0.0, rotorHz = 0.0, drumHz = 0.0, freeBeat = 0.0;
    double lastTime = 0.0;
    float levelSm = 0.0f, glowSm = 0.0f;
    std::vector<float> buf, mag;
};

} // namespace ocrui
