#include "PanelCells.h"
#include "HardwareLookAndFeel.h"
#include "Neon.h"
#include "Theme.h"

using namespace juce;
namespace theme = ocrui::theme;
namespace neon = ocrui::neon;

namespace ocrui {
namespace {

void touch(const TouchFn& f, int idx) { if (f) f(idx); }

// ---------------------------------------------------------------------------------------------- knob
struct KnobCell : Cell
{
    KnobCell(TouchFn t, RangedAudioParameter& p, const fx::ParamSpec& spec, int size, const String& shown) : param(p), touched(std::move(t))
    {
        const int knob = size == 2 ? 92 : (size == 0 ? 50 : 68);
        naturalW = knob + (size == 2 ? 26 : 16);
        isKnob = true;
        naturalH = knob + 44;
        slider.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle(Slider::NoTextBox, false, 0, 0);
        slider.getProperties().set("big", size == 2);
        slider.getProperties().set("bipolar", spec.min < 0.0f && spec.max > 0.0f && spec.kind == fx::ParamKind::Float);
        slider.setPopupDisplayEnabled(false, false, nullptr);
        slider.setTooltip(String(spec.name));
        addAndMakeVisible(slider);
        att = std::make_unique<SliderParameterAttachment>(p, slider);
        slider.setDoubleClickReturnValue(true, (double) spec.def);
        slider.onValueChange = [this] { repaint(); if (slider.isMouseOverOrDragging()) touch(touched, paramIndex); };
        slider.onDragStart = [this] { touch(touched, paramIndex); };
        label = shown.toUpperCase();
        big = size == 2;
    }
    void resized() override { slider.setBounds(getLocalBounds().withTrimmedTop(18).withTrimmedBottom(22)); }
    void paint(Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setFont(theme::font(big ? 13.5f : 12.0f, theme::Weight::Bold));
        g.setColour(theme::lightFace ? Colours::white.withAlpha(0.55f) : Colours::black.withAlpha(0.6f));
        g.drawFittedText(label, r.removeFromTop(18.0f).translated(0, 1).toNearestInt(), Justification::centred, 1);
        g.setColour(theme::silk);
        g.drawFittedText(label, r.withHeight(18.0f).translated(0, -18.0f).toNearestInt(), Justification::centred, 1);
        neon::glowText(g, param.getCurrentValueAsText(), getLocalBounds().toFloat().removeFromBottom(22.0f),
                       theme::font(big ? 15.0f : 13.0f, theme::Weight::Bold), theme::accent, Justification::centred, 4.0f, 0.6f);
    }
    RangedAudioParameter& param;
    TouchFn touched;
    Slider slider;
    std::unique_ptr<SliderParameterAttachment> att;
    String label;
    bool big = false;
};

// ---------------------------------------------------------------------------------------------- fader
struct FaderCell : Cell
{
    FaderCell(TouchFn t, RangedAudioParameter& p, const fx::ParamSpec& spec) : touched(std::move(t))
    {
        naturalW = 26;
        naturalH = 236;
        slider.setSliderStyle(Slider::LinearVertical);
        slider.setTextBoxStyle(Slider::NoTextBox, false, 0, 0);
        slider.setTooltip(String(spec.name));
        addAndMakeVisible(slider);
        att = std::make_unique<SliderParameterAttachment>(p, slider);
        slider.setDoubleClickReturnValue(true, (double) spec.def);
        slider.onValueChange = [this] { if (slider.isMouseOverOrDragging()) touch(touched, paramIndex); };
        slider.onDragStart = [this] { touch(touched, paramIndex); };
        label = String(spec.name).upToFirstOccurrenceOf(" ", false, false);
        if (label.equalsIgnoreCase("Step")) label = String(spec.name).fromFirstOccurrenceOf(" ", false, false);   // "Step 5" -> "5"
    }
    void resized() override { slider.setBounds(getLocalBounds().withTrimmedBottom(18)); }
    void paint(Graphics& g) override
    {
        g.setFont(theme::font(10.0f, theme::Weight::Bold));
        g.setColour(theme::silkDim);
        g.drawFittedText(label, getLocalBounds().removeFromBottom(16), Justification::centred, 1, 0.6f);
    }
    TouchFn touched;
    Slider slider;
    std::unique_ptr<SliderParameterAttachment> att;
    String label;
};

// ---------------------------------------------------------------------------------------------- switch
struct ToggleCell : Cell
{
    ToggleCell(TouchFn t, RangedAudioParameter& p, const String& shown) : touched(std::move(t))
    {
        button.setButtonText(shown);
        button.getProperties().set("led", true);
        button.getProperties().set("ledAmber", true);
        button.setClickingTogglesState(true);
        addAndMakeVisible(button);
        att = std::make_unique<ButtonParameterAttachment>(p, button);
        button.onClick = [this] { touch(touched, paramIndex); };
        naturalW = jmax(96, GlyphArrangement::getStringWidthInt(theme::font(13.0f, theme::Weight::Bold), button.getButtonText().toUpperCase()) + 40);
        naturalH = 48;
    }
    void resized() override { button.setBounds(getLocalBounds().withSizeKeepingCentre(getWidth(), 32)); }
    TouchFn touched;
    TextButton button;
    std::unique_ptr<ButtonParameterAttachment> att;
};

// ---------------------------------------------------------------------------------------------- choice: keycap row or LCD menu
struct ChoiceCell : Cell
{
    ChoiceCell(TouchFn t, RangedAudioParameter& p, const fx::ParamSpec& spec, const String& shown) : touched(std::move(t)), param(p)
    {
        label = shown.toUpperCase();
        size_t chars = 0;
        bool shortLabels = spec.choices.size() <= 5;
        for (auto& c : spec.choices) { shortLabels = shortLabels && c.size() <= 7; chars += c.size(); }
        keycaps = shortLabels && chars <= 26;
        hasLabel = true;
        naturalH = 18 + 34;
        const int count = (int) spec.choices.size();
        if (keycaps)
        {
            int w = 0;
            for (int i = 0; i < count; ++i)
            {
                auto* b = buttons.add(new TextButton(String(spec.choices[(size_t) i])));
                b->setClickingTogglesState(false);
                b->onClick = [this, i] {
                    param.beginChangeGesture();
                    param.setValueNotifyingHost(param.convertTo0to1((float) i));
                    param.endChangeGesture();
                    touch(touched, paramIndex);
                };
                addAndMakeVisible(b);
                const int bw = jmax(44, GlyphArrangement::getStringWidthInt(theme::font(13.0f, theme::Weight::Bold), b->getButtonText().toUpperCase()) + 18);
                widths.push_back(bw);
                w += bw + 4;
            }
            naturalW = w - 4;
            attach = std::make_unique<ParameterAttachment>(param, [this, count](float v) {
                // v is the denormalised value: the choice index
                const int idx = roundToInt(v);
                for (int i = 0; i < buttons.size(); ++i) buttons[i]->setToggleState(i == idx, dontSendNotification);
                juce::ignoreUnused(count);
            });
            attach->sendInitialUpdate();
        }
        else
        {
            for (int i = 0; i < count; ++i) combo.addItem(String(spec.choices[(size_t) i]), i + 1);
            addAndMakeVisible(combo);
            catt = std::make_unique<ComboBoxParameterAttachment>(param, combo);
            combo.onChange = [this] { touch(touched, paramIndex); };
            int w = 0;
            for (auto& c : spec.choices) w = jmax(w, GlyphArrangement::getStringWidthInt(theme::font(14.0f, theme::Weight::Bold), String(c)));
            naturalW = jlimit(110, 190, w + 40);
        }
    }
    void resized() override
    {
        auto r = getLocalBounds().withTrimmedTop(18);
        r = r.withSizeKeepingCentre(r.getWidth(), 30);
        if (keycaps)
        {
            int total = 0;
            for (auto w : widths) total += w + 4;
            int x = (getWidth() - (total - 4)) / 2;
            for (int i = 0; i < buttons.size(); ++i) { buttons[i]->setBounds(x, r.getY(), widths[(size_t) i], 30); x += widths[(size_t) i] + 4; }
        }
        else combo.setBounds(r);
    }
    void paint(Graphics& g) override
    {
        auto r = getLocalBounds().removeFromTop(18).toFloat();
        g.setFont(theme::font(12.0f, theme::Weight::Bold));
        g.setColour(theme::lightFace ? Colours::white.withAlpha(0.55f) : Colours::black.withAlpha(0.6f));
        g.drawText(label, r.translated(0, 1), Justification::centred);
        g.setColour(theme::silk);
        g.drawText(label, r, Justification::centred);
    }
    TouchFn touched;
    RangedAudioParameter& param;
    String label;
    bool keycaps = false;
    OwnedArray<TextButton> buttons;
    std::vector<int> widths;
    std::unique_ptr<ParameterAttachment> attach;
    ComboBox combo;
    std::unique_ptr<ComboBoxParameterAttachment> catt;
};
} // namespace

Cell* makeKnob(TouchFn t, RangedAudioParameter& p, const fx::ParamSpec& s, int size, const String& shown) { return new KnobCell(std::move(t), p, s, size, shown); }
Cell* makeFader(TouchFn t, RangedAudioParameter& p, const fx::ParamSpec& s) { return new FaderCell(std::move(t), p, s); }
Cell* makeToggle(TouchFn t, RangedAudioParameter& p, const fx::ParamSpec&, const String& shown) { return new ToggleCell(std::move(t), p, shown); }
Cell* makeChoice(TouchFn t, RangedAudioParameter& p, const fx::ParamSpec& s, const String& shown) { return new ChoiceCell(std::move(t), p, s, shown); }

// ================================================================================================ panel set
void PanelSet::clear(Component& parent)
{
    for (auto* c : cells) parent.removeChildComponent(c);
    cells.clear();
    panels.clear();
    rows.clear();
}

void PanelSet::build(Component& parent, const fx::UILayout& layout, const std::vector<fx::ParamSpec>& specs,
                     std::function<RangedAudioParameter*(int)> param, TouchFn touched, ExtraFn extra)
{
    clear(parent);
    auto indexOf = [&](const std::string& id) {
        for (size_t i = 0; i < specs.size(); ++i) if (specs[i].id == id) return (int) i;
        return -1;
    };
    size_t pi = 0;
    for (auto& row : layout.rows)
    {
        Row g;
        for (auto& pnl : row.panels)
        {
            Panel info;
            info.title = String(pnl.title);
            for (auto id : pnl.params)
            {
                int size = 1;
                if (id.size() > 2 && id[1] == ':') { size = id[0] == 'L' ? 2 : 0; id = id.substr(2); }
                const int idx = indexOf(id);
                if (idx < 0) continue;
                auto* rp = param(idx);
                if (rp == nullptr) continue;
                const auto& spec = specs[(size_t) idx];
                // "Band 1 Freq" inside the "BAND 1" panel reads as "FREQ"
                String shown(spec.name);
                if (shown.startsWithIgnoreCase(String(pnl.title) + " ") && shown.length() > (int) pnl.title.size() + 1)
                    shown = shown.substring((int) pnl.title.size() + 1);
                else if (shown.equalsIgnoreCase(String(pnl.title)) && spec.kind == fx::ParamKind::Choice)
                    shown = {};
                Cell* c = nullptr;
                if (pnl.faders) c = makeFader(touched, *rp, spec);
                else if (spec.kind == fx::ParamKind::Float) c = makeKnob(touched, *rp, spec, size, shown);
                else if (spec.kind == fx::ParamKind::Toggle) c = makeToggle(touched, *rp, spec, shown);
                else c = makeChoice(touched, *rp, spec, shown);
                c->paramIndex = idx;
                cells.add(c);
                parent.addAndMakeVisible(c);
                info.cells.push_back(c);
                if (extra)
                    if (auto* ex = extra(id))
                    {
                        cells.add(ex);
                        parent.addAndMakeVisible(ex);
                        info.cells.push_back(ex);
                    }
            }
            // natural size of the panel
            int w = 0, h = 0;
            for (auto* c : info.cells) { w += c->naturalW; h = jmax(h, c->naturalH); }
            const int gaps = info.cells.empty() ? 0 : (int) info.cells.size() - 1;
            const int cellGap = info.cells.size() > 12 ? 2 : 10;
            w += gaps * cellGap + 2 * kPanelSide;
            const int minTitle = GlyphArrangement::getStringWidthInt(theme::font(13.0f, theme::Weight::Black), info.title.toUpperCase()) + 60;
            w = jmax(w, minTitle);
            info.bounds.setWidth(w);
            g.panelIdx.push_back((int) pi++);
            g.naturalW += w + (g.panelIdx.size() > 1 ? kPanelGap : 0);
            g.h = jmax(g.h, h + kPanelTop + kPanelBottom);
            panels.push_back(info);
        }
        rows.push_back(g);
    }
}

int PanelSet::naturalWidth() const
{
    int w = 0;
    for (auto& r : rows) w = jmax(w, r.naturalW);
    return w;
}

int PanelSet::layout(int x0, int y, int bodyW)
{
    for (auto& r : rows)
    {
        const int extra = bodyW - r.naturalW;
        int x = x0, natSum = 0;
        for (int pi : r.panelIdx) natSum += panels[(size_t) pi].bounds.getWidth();
        for (size_t k = 0; k < r.panelIdx.size(); ++k)
        {
            auto& pnl = panels[(size_t) r.panelIdx[k]];
            int w = pnl.bounds.getWidth() + (natSum > 0 ? extra * pnl.bounds.getWidth() / natSum : 0);
            if (k == r.panelIdx.size() - 1) w = x0 + bodyW - x;
            pnl.bounds = { x, y, w, r.h };
            x += w + kPanelGap;
            // spread the controls evenly inside the panel, vertically centred
            int used = 0;
            for (auto* c : pnl.cells) used += c->naturalW;
            const int inner = w - 2 * kPanelSide;
            const int n = (int) pnl.cells.size();
            const int gap = n > 1 ? jmax(2, jmin(36, (inner - used) / (n - 1))) : 0;
            int cx = pnl.bounds.getX() + kPanelSide + (inner - (used + gap * (n - 1))) / 2;
            const int areaTop = y + kPanelTop, areaH = r.h - kPanelTop - kPanelBottom;
            int knobH = 0;
            for (auto* c : pnl.cells) if (c->isKnob) knobH = jmax(knobH, c->naturalH);
            const int knobTop = areaTop + (areaH - knobH) / 2;
            for (auto* c : pnl.cells)
            {
                // knobs share one label line; menus and switches sit on the knobs' centre line
                const int knobCentre = knobTop + 18 + (knobH - 40) / 2;
                const int centreOff = c->hasLabel ? 18 + (c->naturalH - 18) / 2 : c->naturalH / 2;
                const int cy = knobH > 0 ? knobCentre - centreOff : areaTop + (areaH - c->naturalH) / 2;
                c->setBounds(cx, c->isKnob ? knobTop : jlimit(areaTop, jmax(areaTop, areaTop + areaH - c->naturalH), cy), c->naturalW, c->naturalH);
                cx += c->naturalW + gap;
            }
        }
        y += r.h + kPanelGap;
    }
    return y - kPanelGap;
}

void PanelSet::paint(Graphics& g) const
{
    for (auto& pnl : panels)
        if (g.clipRegionIntersects(pnl.bounds.expanded(8)))
            HardwareLookAndFeel::drawPanel(g, pnl.bounds.toFloat(), pnl.title);
}

} // namespace ocrui
