// OCR Audio FX - the hardware controls (metal knobs, faders, LED switches, keycap rows / LCD menus) and the
// panel layout engine that arranges them from an fx::UILayout. Shared by every plug-in editor and by the
// Effects Rack (which builds one panel set per loaded effect). Controls bind straight to
// juce::RangedAudioParameter, so they work with any parameter source.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "EffectBase.h"

namespace ocrui {

constexpr int kPanelTop = 34, kPanelBottom = 12, kPanelSide = 14, kPanelGap = 10;

struct Cell : juce::Component
{
    int naturalW = 80, naturalH = 100;
    int paramIndex = -1;
    bool isKnob = false, hasLabel = false;   // hasLabel: a caption above the control
};

using TouchFn = std::function<void(int)>;

Cell* makeKnob(TouchFn, juce::RangedAudioParameter&, const fx::ParamSpec&, int size, const juce::String& shown);
Cell* makeFader(TouchFn, juce::RangedAudioParameter&, const fx::ParamSpec&);
Cell* makeToggle(TouchFn, juce::RangedAudioParameter&, const fx::ParamSpec&, const juce::String& shown);
Cell* makeChoice(TouchFn, juce::RangedAudioParameter&, const fx::ParamSpec&, const juce::String& shown);

class PanelSet
{
public:
    struct Panel { juce::String title; std::vector<Cell*> cells; juce::Rectangle<int> bounds; };

    // extra(id, cells): lets the owner add a control after a parameter (e.g. LOAD IR next to the IR menu)
    using ExtraFn = std::function<Cell*(const std::string& id)>;
    void build(juce::Component& parent, const fx::UILayout& layout, const std::vector<fx::ParamSpec>& specs,
               std::function<juce::RangedAudioParameter*(int)> param, TouchFn touched, ExtraFn extra = {});
    void clear(juce::Component& parent);
    int naturalWidth() const;
    int layout(int x, int y, int width);       // places everything; returns the bottom edge
    void paint(juce::Graphics& g) const;       // the machined panels (only where the clip needs it)
    bool empty() const { return panels.empty(); }

    juce::OwnedArray<Cell> cells;
    std::vector<Panel> panels;

private:
    struct Row { std::vector<int> panelIdx; int naturalW = 0, h = 0; };
    std::vector<Row> rows;
};

} // namespace ocrui
