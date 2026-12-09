#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace ocrui
{
    // Amber dot-matrix LCD. Unlit dots stay faintly visible, like real hardware.
    class LCDDisplay : public juce::Component, private juce::Timer
    {
    public:
        LCDDisplay (int numRows, int numColumns);

        void setLine (int row, const juce::String& text);
        void paint (juce::Graphics& g) override;
        void mouseUp (const juce::MouseEvent& e) override;

        std::function<void()> onClick;
        // Output level (0..1) for the bar graph in the bottom-right corner (columns 16-20 of rows 2-3)
        std::function<float()> levelSource;
        static constexpr int barCols = 4;

    private:
        void timerCallback() override;
        int rows, cols;
        juce::StringArray lines;
        float bars[12] {};
        juce::Image textCache, glassCache;
        juce::String cacheKey;
    };
}
