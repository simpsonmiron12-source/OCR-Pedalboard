#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "EffectBase.h"
#include "FFT.h"

namespace ocrui
{
// The EQ screen: log-frequency grid, live spectrum analyser, the effect's response curve and
// draggable band nodes (drag = frequency / gain, mouse wheel = Q, double-click = reset gain).
class EQGraph : public juce::Component
{
public:
    EQGraph(fx::EffectBase& effect, std::vector<juce::RangedAudioParameter*> params,
            std::function<int(float*, int)> spectrumSource, std::function<double()> sampleRate);
    void tick();   // 30 Hz
    void paint(juce::Graphics&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseExit(const juce::MouseEvent&) override { hover = -1; repaint(); }

private:
    juce::Rectangle<float> plotArea() const;
    float freqToX(double f) const;
    double xToFreq(float x) const;
    float dbToY(double db) const;
    double yToDb(float y) const;
    juce::Point<float> nodePos(int i) const;
    int hitNode(juce::Point<float>) const;
    void readParams();
    void setParam(int index, float value);

    fx::EffectBase& fxRef;
    std::vector<juce::RangedAudioParameter*> params;
    std::vector<fx::EQNode> nodes;
    std::function<int(float*, int)> spectrumSrc;
    std::function<double()> srSrc;
    std::vector<float> values;
    float rangeDb = 18.0f;

    static constexpr int kFftOrder = 12, kFftSize = 1 << kFftOrder;
    fx::FFT fft { kFftOrder };
    std::vector<float> samples, window, spectrumDb;
    std::vector<fx::cfloat> fftBuf;
    juce::Path curvePath, curveFill, specPath;

    int hover = -1, dragging = -1;
    juce::String readout;
};
}
