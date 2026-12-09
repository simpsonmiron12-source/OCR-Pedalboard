#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>

namespace ocrui
{
// Stereo LED ladder (IN / OUT columns). `source(ch)` returns the peak since the last call (linear).
class LedMeter : public juce::Component
{
public:
    LedMeter(juce::String label, std::function<float(int)> source);
    void tick();   // 30 Hz from the editor
    void paint(juce::Graphics&) override;

private:
    juce::String label;
    std::function<float(int)> src;
    float level[2] { -90.0f, -90.0f }, peak[2] { -90.0f, -90.0f };
    int peakHold[2] {};
};

// Analog VU meter with a needle: gain reduction (needle falls left from 0) or level (-20..+3 VU, 0 VU = -18 dBFS).
class VUMeter : public juce::Component
{
public:
    enum class Mode { GainReduction, Level };
    VUMeter(Mode m, std::function<float()> source);   // GR: positive dB of reduction. Level: linear peak.
    void tick();
    void paint(juce::Graphics&) override;
    void resized() override { face = {}; }

private:
    float valueToAngle(float v) const;
    void renderFace(float scale);
    Mode mode;
    std::function<float()> src;
    float needle = 0.0f, vel = 0.0f, ballisticIn = 0.0f;
    juce::Image face;
};

// Stereo vectorscope (phosphor dots) with a correlation bar.
class Goniometer : public juce::Component
{
public:
    // fill(dstL, dstR, n) copies the newest n stereo samples; correlation() returns -1..1
    Goniometer(std::function<int(float*, float*, int)> fill, std::function<float()> correlation);
    void tick();
    void paint(juce::Graphics&) override;

private:
    std::function<int(float*, float*, int)> fill;
    std::function<float()> corr;
    std::vector<float> l, r;
    int count = 0;
    float corrShown = 1.0f;
};
}
