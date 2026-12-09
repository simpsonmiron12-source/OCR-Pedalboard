#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "Theme.h"
#include <map>

namespace ocrui
{
    class HardwareLookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        HardwareLookAndFeel();

        juce::Typeface::Ptr getTypefaceForFont (const juce::Font&) override;

        void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                               float startAngle, float endAngle, juce::Slider&) override;
        void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float sliderPos, float minPos, float maxPos,
                               juce::Slider::SliderStyle, juce::Slider&) override;
        void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
        void drawButtonText (juce::Graphics&, juce::TextButton&, bool highlighted, bool down) override;
        juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
        void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
        void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
        juce::Font getComboBoxFont (juce::ComboBox&) override;
        void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
        juce::Font getPopupMenuFont() override;
        void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
        void drawPopupMenuItem (juce::Graphics&, const juce::Rectangle<int>& area, bool isSeparator, bool isActive,
                                bool isHighlighted, bool isTicked, bool hasSubMenu, const juce::String& text,
                                const juce::String& shortcutKeyText, const juce::Drawable* icon, const juce::Colour* textColour) override;
        juce::Font getAlertWindowTitleFont() override;
        juce::Font getAlertWindowMessageFont() override;
        juce::Font getAlertWindowFont() override;
        juce::Label* createSliderTextBox (juce::Slider&) override;
        void drawBubble (juce::Graphics&, juce::BubbleComponent&, const juce::Point<float>& tip, const juce::Rectangle<float>& body) override;

        void refreshColours();   // the colours JUCE's own widgets use
        static void drawLED (juce::Graphics&, juce::Point<float> centre, float radius, bool on, juce::Colour colour = {});
        static void drawScrew (juce::Graphics&, juce::Point<float> centre, float radius, float angle);
        static void drawPanel (juce::Graphics&, juce::Rectangle<float> area, const juce::String& title);
        static void drawPanelUncached (juce::Graphics&, juce::Rectangle<float> area, const juce::String& title, float seed);
        static void drawBrushedCap (juce::Graphics&, juce::Rectangle<float> cap);   // conic-brushed aluminium, light from the top-left

    private:
        juce::Image knobBody (float arcR, float knobR, float arcW, bool big, float startAngle, float endAngle, float scale);
        std::map<int, juce::Image> knobCache;
        juce::SharedResourcePointer<theme::Fonts> fonts;   // keeps the embedded typefaces alive while the UI exists
    };
}
