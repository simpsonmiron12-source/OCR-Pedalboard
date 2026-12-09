#include "PedalEditor.h"
#include "PedalArt.h"
#include "Neon.h"
#include "Theme.h"
#include "PitchDetect.h"

using namespace juce;
namespace theme = ocrui::theme;
namespace neon = ocrui::neon;
namespace art = ocrui::pedalart;
using fx::pedal::PedalInfo;
using fx::pedal::Body;

namespace
{
constexpr int kMargin = 12, kHeader = 70;
constexpr int kPedalW = 152, kPedalH = 214, kPedalGapX = 14, kRowGap = 40;
const Colour kLaneA { 0xff2fc4d8 }, kLaneB { 0xffff9a2e }, kCableMain { 0xff1d1c20 };

const std::vector<PedalInfo>& catalogue() { return fx::pedal::catalogue(); }
Colour laneColour(int lane) { return lane == 1 ? kLaneA : (lane == 2 ? kLaneB : kCableMain); }

// ---------------------------------------------------------------------------------------------- browser
struct Browser : Component, SettableTooltipClient
{
    struct Row { bool header; String text, sub; int index; int y, h; };

    explicit Browser(PedalEditor& e) : ed(e)
    {
        int y = 4;
        for (auto& cat : fx::pedal::categories())
        {
            rows.push_back({ true, String(cat).toUpperCase(), {}, -1, y, 24 });
            y += 24;
            for (int pass = 0; pass < 2; ++pass)       // models of real pedals first, then the OCR originals
                for (size_t i = 0; i < catalogue().size(); ++i)
                {
                    const auto& p = catalogue()[i];
                    if (cat != p.category || fx::pedal::isReal(p) != (pass == 0)) continue;
                    rows.push_back({ false, p.name, fx::pedal::isReal(p) ? String("Based on ") + p.basedOn : String("OCR original - ") + p.blurb, (int) i, y, 40 });
                    y += 40;
                }
        }
        setSize(214, y + 6);
    }
    int rowAt(int y) const
    {
        for (int i = 0; i < (int) rows.size(); ++i) if (y >= rows[(size_t) i].y && y < rows[(size_t) i].y + rows[(size_t) i].h) return i;
        return -1;
    }

    void paint(Graphics& g) override
    {
        for (size_t i = 0; i < rows.size(); ++i)
        {
            const auto& row = rows[i];
            auto r = Rectangle<int>(4, row.y, getWidth() - 8, row.h - 3).toFloat();
            if (! g.clipRegionIntersects(r.toNearestInt())) continue;
            if (row.header)
            {
                g.setFont(theme::font(11.5f, theme::Weight::Black));
                g.setColour(theme::accent);
                g.drawText(row.text, r.withTrimmedLeft(4), Justification::centredLeft);
                g.setColour(theme::accent.withAlpha(0.35f));
                g.fillRect(r.withTop(r.getBottom() - 1.0f));
                continue;
            }
            const auto& p = catalogue()[(size_t) row.index];
            const bool hot = (int) i == hover;
            g.setGradientFill(ColourGradient(hot ? theme::buttonTop.brighter(0.15f) : theme::buttonTop, 0, r.getY(), theme::buttonBottom, 0, r.getBottom(), false));
            g.fillRoundedRectangle(r, 3.0f);
            g.setColour(Colours::black.withAlpha(0.7f));
            g.drawRoundedRectangle(r, 3.0f, 1.0f);
            // a tiny stompbox swatch in the pedal's own paint
            auto sw = Rectangle<float>(r.getX() + 6.0f, r.getY() + 5.0f, 20.0f, r.getHeight() - 10.0f);
            g.setGradientFill(ColourGradient(art::paint(p).brighter(0.2f), sw.getX(), sw.getY(), art::paint(p).darker(0.4f), sw.getX(), sw.getBottom(), false));
            g.fillRoundedRectangle(sw, 3.0f);
            g.setColour(art::ink(p));
            g.fillEllipse(Rectangle<float>(5.0f, 5.0f).withCentre({ sw.getCentreX(), sw.getY() + 7.0f }));
            g.setColour(Colour(0xffd0d0d0));
            g.fillEllipse(Rectangle<float>(7.0f, 7.0f).withCentre({ sw.getCentreX(), sw.getBottom() - 6.0f }));
            g.setFont(theme::font(13.0f, theme::Weight::Black));
            g.setColour(hot ? theme::silk : theme::silk.withAlpha(0.9f));
            g.drawText(row.text, r.withTrimmedLeft(32.0f).withHeight(r.getHeight() * 0.55f).translated(0.0f, 1.0f), Justification::centredLeft);
            g.setFont(theme::font(10.0f, theme::Weight::SemiBold));
            g.setColour(fx::pedal::isReal(p) ? theme::accent.interpolatedWith(theme::silk, 0.35f) : theme::silkDim);
            g.drawFittedText(row.sub, r.withTrimmedLeft(32.0f).withTrimmedTop(r.getHeight() * 0.5f).withTrimmedRight(4.0f).toNearestInt(),
                             Justification::centredLeft, 1, 0.75f);
        }
    }
    void mouseMove(const MouseEvent& e) override
    {
        const int r = rowAt(e.y);
        if (r != hover)
        {
            hover = r;
            setTooltip(r >= 0 && ! rows[(size_t) r].header ? String(catalogue()[(size_t) rows[(size_t) r].index].blurb) : String());
            repaint();
        }
    }
    void mouseExit(const MouseEvent&) override { hover = -1; repaint(); }
    void mouseDrag(const MouseEvent& e) override
    {
        const int r = rowAt(e.getMouseDownY());
        if (r < 0 || rows[(size_t) r].header || e.getDistanceFromDragStart() < 4) return;
        if (auto* dc = DragAndDropContainer::findParentDragContainerFor(this))
            if (! dc->isDragAndDropActive())
            {
                const auto& p = catalogue()[(size_t) rows[(size_t) r].index];
                Image img(Image::ARGB, 76, 106, true);
                Graphics g(img);
                art::enclosure(g, { 6.0f, 6.0f, 64.0f, 94.0f }, p, false, theme::accent);
                g.setFont(theme::font(10.0f, theme::Weight::BlackItalic));
                g.setColour(art::ink(p));
                g.drawFittedText(p.name, 8, 46, 60, 18, Justification::centred, 2);
                art::footswitch(g, { 38.0f, 84.0f }, 7.0f, false);
                dc->startDragging("fx:" + String(rows[(size_t) r].index), this, ScaledImage(img), true);
            }
    }
    void mouseDoubleClick(const MouseEvent& e) override
    {
        const int r = rowAt(e.y);
        if (r >= 0 && ! rows[(size_t) r].header) ed.loadIntoSelected(rows[(size_t) r].index);
    }

    PedalEditor& ed;
    std::vector<Row> rows;
    int hover = -1;
};

// ---------------------------------------------------------------------------------------------- a control on a pedal
struct FaceControl : Component
{
    enum class Kind { Knob, Toggle, Choice, Fader, Treadle };

    FaceControl(PedalEditor& e, int s, int k, const fx::ParamSpec& sp, const PedalInfo& p, Kind kd)
        : ed(e), slot(s), index(k), spec(sp), info(p), kind(kd)
    {
        param = ed.processor().slotParam(slot, index);
        last = param->getValue();
        setRepaintsOnMouseActivity(true);
    }

    String label() const
    {
        String n(spec.name);
        if (n.endsWith(" Mod")) n = n.dropLastCharacters(4);
        return n.toUpperCase();
    }

    void paint(Graphics& g) override
    {
        const auto inkCol = info.body == Body::Amp ? Colour(0xff2a1f10) : art::ink(info);
        const float v = param->getValue();
        const bool showValue = dragging || isMouseOver();
        auto r = getLocalBounds().toFloat();
        switch (kind)
        {
            case Kind::Knob:
            {
                auto kr = r.withTrimmedBottom(11.0f);
                const float rad = jmax(6.0f, jmin(kr.getWidth(), kr.getHeight()) * 0.5f - 2.0f);
                art::knob(g, kr.getCentre(), rad, v, info.knobs, inkCol, art::paint(info));
                g.setFont(theme::font(jlimit(7.5f, 9.5f, rad * 0.55f), theme::Weight::Black));
                g.setColour(inkCol);
                g.drawFittedText(showValue ? param->getCurrentValueAsText() : label(), r.removeFromBottom(11.0f).toNearestInt(), Justification::centred, 1, 0.6f);
                break;
            }
            case Kind::Toggle:
            {
                auto sw = r.removeFromLeft(14.0f);
                art::miniToggle(g, sw.withSizeKeepingCentre(14.0f, jmin(22.0f, sw.getHeight())), v >= 0.5f);
                g.setFont(theme::font(8.5f, theme::Weight::Black));
                g.setColour(inkCol);
                g.drawFittedText(label() + (v >= 0.5f ? "" : ""), r.withTrimmedLeft(3.0f).toNearestInt(), Justification::centredLeft, 2, 0.6f);
                break;
            }
            case Kind::Choice:
            {
                auto win = r.reduced(1.0f, 2.0f).withTrimmedBottom(9.0f);
                g.setColour(Colour(0xff0b0b0c));
                g.fillRoundedRectangle(win, 3.0f);
                g.setColour(Colours::white.withAlpha(0.12f));
                g.drawRoundedRectangle(win, 3.0f, 0.8f);
                g.setFont(theme::font(9.0f, theme::Weight::Black));
                g.setColour(theme::accent.interpolatedWith(Colours::white, 0.3f));
                g.drawFittedText(param->getCurrentValueAsText().toUpperCase(), win.toNearestInt().reduced(2, 0), Justification::centred, 1, 0.55f);
                g.setFont(theme::font(7.5f, theme::Weight::Black));
                g.setColour(inkCol);
                g.drawText(label(), r.removeFromBottom(9.0f), Justification::centred);
                break;
            }
            case Kind::Fader:
            {
                art::miniFader(g, r.withTrimmedBottom(11.0f).reduced(2.0f, 3.0f), v, inkCol);
                g.setFont(theme::font(7.5f, theme::Weight::Black));
                g.setColour(inkCol);
                g.drawFittedText(showValue ? param->getCurrentValueAsText() : label(), r.removeFromBottom(10.0f).toNearestInt(), Justification::centred, 1, 0.5f);
                break;
            }
            case Kind::Treadle:
            {
                art::treadle(g, r.reduced(2.0f), v);
                g.setFont(theme::font(10.0f, theme::Weight::Black));
                g.setColour(Colour(0xffd9d9d9).withAlpha(0.9f));
                g.drawText(showValue ? "PEDAL " + param->getCurrentValueAsText() : String(info.name), r.withTrimmedTop(r.getHeight() * 0.55f), Justification::centred);
                g.setFont(theme::font(7.5f, theme::Weight::Bold));
                g.setColour(Colour(0xffd9d9d9).withAlpha(0.6f));
                g.drawText("DRAG  -  HEEL / TOE", r.withTrimmedTop(r.getHeight() * 0.72f), Justification::centred);
                break;
            }
        }
    }

    void set(float n)
    {
        n = jlimit(0.0f, 1.0f, n);
        if (std::abs(n - param->getValue()) < 1.0e-6f) return;
        param->setValueNotifyingHost(n);
        ed.touched(slot, index);
        repaint();
    }
    void mouseDown(const MouseEvent& e) override
    {
        ed.selectSlot(slot);
        if (e.mods.isPopupMenu() && kind == Kind::Choice) { showChoices(); return; }
        if (kind == Kind::Knob || kind == Kind::Fader || kind == Kind::Treadle)
        {
            dragging = true;
            startValue = param->getValue();
            param->beginChangeGesture();
        }
    }
    void mouseDrag(const MouseEvent& e) override
    {
        if (! dragging) return;
        const float span = kind == Kind::Treadle ? 110.0f : (kind == Kind::Fader ? (float) getHeight() - 14.0f : 180.0f);
        const float fine = e.mods.isShiftDown() ? 0.15f : 1.0f;
        set(startValue - (float) e.getDistanceFromDragStartY() / span * fine);
    }
    void mouseUp(const MouseEvent& e) override
    {
        if (dragging) { dragging = false; param->endChangeGesture(); repaint(); return; }
        if (e.mods.isPopupMenu()) return;
        if (kind == Kind::Toggle || kind == Kind::Choice)
        {
            param->beginChangeGesture();
            if (kind == Kind::Toggle) set(param->getValue() >= 0.5f ? 0.0f : 1.0f);
            else
            {
                const int nCh = jmax(2, (int) spec.choices.size());
                const int cur = roundToInt(param->getValue() * (float) (nCh - 1));
                set((float) ((cur + 1) % nCh) / (float) (nCh - 1));
            }
            param->endChangeGesture();
        }
    }
    void mouseDoubleClick(const MouseEvent&) override
    {
        if (kind == Kind::Knob || kind == Kind::Fader || kind == Kind::Treadle)
        {
            param->beginChangeGesture();
            set(param->getDefaultValue());
            param->endChangeGesture();
        }
    }
    void mouseWheelMove(const MouseEvent&, const MouseWheelDetails& w) override
    {
        if (kind == Kind::Toggle || kind == Kind::Choice) return;
        param->beginChangeGesture();
        set(param->getValue() + (w.deltaY > 0 ? 1.0f : -1.0f) * 0.02f);
        param->endChangeGesture();
    }
    void showChoices()
    {
        PopupMenu m;
        const int nCh = (int) spec.choices.size();
        const int cur = roundToInt(param->getValue() * (float) jmax(1, nCh - 1));
        for (int i = 0; i < nCh; ++i) m.addItem(i + 1, spec.choices[(size_t) i], true, i == cur);
        Component::SafePointer<FaceControl> safe(this);
        m.showMenuAsync(PopupMenu::Options().withTargetComponent(this), [safe, nCh](int r) {
            if (safe == nullptr || r == 0) return;
            safe->param->beginChangeGesture();
            safe->set((float) (r - 1) / (float) jmax(1, nCh - 1));
            safe->param->endChangeGesture();
        });
    }
    void poll() { const float v = param->getValue(); if (v != last) { last = v; repaint(); } }

    PedalEditor& ed;
    const int slot, index;
    fx::ParamSpec spec;
    const PedalInfo& info;
    Kind kind;
    RangedAudioParameter* param = nullptr;
    float last = 0.0f, startValue = 0.0f;
    bool dragging = false;
};

// ---------------------------------------------------------------------------------------------- one slot on the board
struct StompBox : Component, DragAndDropTarget
{
    StompBox(PedalEditor& e, int position) : ed(e), pos(position) {}

    int slot() const { return ed.processor().order()[(size_t) pos]; }
    int type() const { return ed.processor().slotPedal(slot()); }
    Rectangle<float> body() const { return getLocalBounds().toFloat().withTrimmedTop(8.0f).reduced(4.0f, 0.0f).withTrimmedBottom(4.0f); }
    Point<float> ledCentre() const { auto b = body(); return { b.getCentreX(), b.getBottom() - 54.0f }; }
    Point<float> footCentre() const { auto b = body(); return { b.getCentreX(), b.getBottom() - 27.0f }; }

    void rebuild()
    {
        const int s = slot(), t = type();
        if (s == builtSlot && t == builtType) return;
        builtSlot = s; builtType = t;
        controls.clear();
        if (t < 0) { repaint(); return; }
        const auto& info = catalogue()[(size_t) t];
        const auto specs = ed.processor().slotSpecs(s);
        StringArray face = StringArray::fromTokens(info.face, ",", "");
        std::vector<FaceControl*> knobs, switches;
        for (auto& id : face)
        {
            const int k = ed.processor().paramIndexFor(s, id);
            if (k < 0) continue;
            const auto& sp = specs[(size_t) k];
            FaceControl::Kind kind = sp.kind == fx::ParamKind::Toggle ? FaceControl::Kind::Toggle
                                   : sp.kind == fx::ParamKind::Choice ? FaceControl::Kind::Choice : FaceControl::Kind::Knob;
            if (info.body == Body::Wah && id == "pedal") kind = FaceControl::Kind::Treadle;
            if (String(info.id) == "precisioneq") kind = FaceControl::Kind::Fader;
            auto* c = controls.add(new FaceControl(ed, s, k, sp, info, kind));
            addAndMakeVisible(c);
            (kind == FaceControl::Kind::Toggle || kind == FaceControl::Kind::Choice ? switches : knobs).push_back(c);
        }
        layoutControls(info, knobs, switches);
        repaint();
    }

    void layoutControls(const PedalInfo& info, std::vector<FaceControl*>& knobs, std::vector<FaceControl*>& switches)
    {
        const auto b = body();
        if (info.body == Body::Wah)
        {
            std::vector<FaceControl*> small;
            for (auto* k : knobs)
                if (k->kind == FaceControl::Kind::Treadle) k->setBounds(Rectangle<float>(b.getX() + 10.0f, b.getY() + 10.0f, b.getWidth() - 20.0f, 104.0f).toNearestInt());
                else small.push_back(k);
            for (size_t i = 0; i < small.size(); ++i)
                small[i]->setBounds(Rectangle<float>(i == 0 ? b.getX() + 8.0f : b.getRight() - 46.0f, b.getBottom() - 78.0f, 38.0f, 40.0f).toNearestInt());
            return;
        }
        Rectangle<float> region = info.body == Body::Amp ? Rectangle<float>(b.getX() + 8.0f, b.getY() + 8.0f, b.getWidth() - 16.0f, (b.getHeight() - 18.0f) * 0.42f - 2.0f)
                                                         : Rectangle<float>(b.getX() + 8.0f, b.getY() + 10.0f, b.getWidth() - 16.0f, 94.0f);
        if (knobs.size() > 0 && knobs[0]->kind == FaceControl::Kind::Fader)
        {
            const float w = region.getWidth() / (float) knobs.size();
            for (size_t i = 0; i < knobs.size(); ++i) knobs[i]->setBounds(Rectangle<float>(region.getX() + w * (float) i, region.getY(), w, region.getHeight()).toNearestInt());
            return;
        }
        // amp: everything in two rows of three, switches included
        if (info.body == Body::Amp)
        {
            std::vector<FaceControl*> all(knobs);
            all.insert(all.end(), switches.begin(), switches.end());
            const int cols = 3, rowsN = ((int) all.size() + cols - 1) / cols;
            const float w = region.getWidth() / cols, h = region.getHeight() / (float) jmax(1, rowsN);
            for (size_t i = 0; i < all.size(); ++i)
                all[i]->setBounds(Rectangle<float>(region.getX() + w * (float) (i % cols), region.getY() + h * (float) (i / cols), w, h).reduced(1.0f).toNearestInt());
            return;
        }
        if (! switches.empty())
        {
            auto row = region.removeFromBottom(24.0f);
            const float w = row.getWidth() / (float) switches.size();
            for (size_t i = 0; i < switches.size(); ++i)
                switches[i]->setBounds(Rectangle<float>(row.getX() + w * (float) i, row.getY(), w, row.getHeight()).reduced(2.0f, 0.0f).toNearestInt());
            region.removeFromBottom(2.0f);
        }
        const int n = (int) knobs.size();
        if (n == 0) return;
        const int cols = n <= 3 ? n : (n == 4 ? (switches.empty() ? 2 : 4) : 3);
        const int rowsN = (n + cols - 1) / cols;
        const float h = region.getHeight() / (float) rowsN;
        for (int i = 0; i < n; ++i)
        {
            const int r = i / cols;
            const int inRow = jmin(cols, n - r * cols);
            const float w = region.getWidth() / (float) cols;
            const float x0 = region.getX() + (region.getWidth() - w * (float) inRow) * 0.5f;
            knobs[(size_t) i]->setBounds(Rectangle<float>(x0 + w * (float) (i % cols), region.getY() + h * (float) r, w, h).toNearestInt());
        }
    }

    void paint(Graphics& g) override
    {
        auto& proc = ed.processor();
        const int s = slot(), t = type();
        const bool sel = ed.selectedSlot() == s;
        auto b = body();
        if (t < 0)
        {
            const float dash[] { 6.0f, 5.0f };
            Path outline;
            outline.addRoundedRectangle(b.reduced(4.0f), 10.0f);
            Path dashed;
            PathStrokeType(1.4f).createDashedStroke(dashed, outline, dash, 2);
            g.setColour((dropHover ? theme::accent : theme::silkDim).withAlpha(dropHover ? 0.9f : 0.45f));
            g.fillPath(dashed);
            g.setFont(theme::font(30.0f, theme::Weight::Bold));
            g.drawText("+", b.withTrimmedBottom(40.0f), Justification::centred);
            g.setFont(theme::font(11.0f, theme::Weight::Black));
            g.drawFittedText("DROP A PEDAL\nHERE", b.withTrimmedTop(b.getHeight() * 0.55f).toNearestInt(), Justification::centredTop, 2);
            return;
        }
        const auto& info = catalogue()[(size_t) t];
        const bool on = proc.slotOn(s)->getValue() >= 0.5f;
        const int lane = roundToInt(proc.slotLane(s)->convertFrom0to1(proc.slotLane(s)->getValue()));
        art::sideJacks(g, b);
        if (info.body == Body::Amp) art::ampHead(g, b, info, sel, theme::accent);
        else art::enclosure(g, b, info, sel, theme::accent);
        if (dropHover)
        {
            g.setColour(theme::accent.withAlpha(0.25f));
            g.fillRoundedRectangle(b, 9.0f);
        }
        // name plate (the amp's is on its grille, the wah's name is on the treadle)
        if (info.body == Body::Stomp || info.body == Body::Wide)
            art::logo(g, Rectangle<float>(b.getX() + 8.0f, b.getY() + 106.0f, b.getWidth() - 16.0f, 40.0f), info);
        if (info.body == Body::Wah)
        {
            g.setFont(theme::font(7.5f, theme::Weight::Bold));
            g.setColour(art::ink(info).withAlpha(0.8f));
            g.drawFittedText((String("after ") + info.basedOn).toUpperCase(), Rectangle<float>(b.getX() + 48.0f, b.getBottom() - 80.0f, b.getWidth() - 96.0f, 22.0f).toNearestInt(),
                             Justification::centred, 2, 0.7f);
        }
        art::led(g, ledCentre(), 4.0f, on, info.body == Body::Amp ? Colour(0xffff3b22) : (on ? Colour(0xffff2a1a) : Colour()));
        art::footswitch(g, footCentre(), 15.0f, stomped);
        if (lane != 0)
        {
            auto tag = Rectangle<float>(46.0f, 14.0f).withCentre({ b.getCentreX(), b.getY() - 1.0f });
            g.setColour(laneColour(lane));
            g.fillRoundedRectangle(tag, 7.0f);
            g.setColour(Colours::black);
            g.setFont(theme::font(9.5f, theme::Weight::Black));
            g.drawText(lane == 1 ? "PATH A" : "PATH B", tag, Justification::centred);
        }
        if (! on)
        {
            g.setFont(theme::font(8.0f, theme::Weight::Black));
            g.setColour(Colours::black.withAlpha(0.55f));
            g.drawText("BYPASSED", Rectangle<float>(b.getX(), ledCentre().y - 16.0f, b.getWidth(), 10.0f), Justification::centred);
        }
    }

    void mouseDown(const MouseEvent& e) override
    {
        if (type() < 0) { ed.selectSlot(slot()); return; }
        if (e.mods.isPopupMenu()) { ed.showPedalMenu(slot(), this); return; }
        if (e.position.getDistanceFrom(footCentre()) < 19.0f)
        {
            stomped = true;
            auto* on = ed.processor().slotOn(slot());
            on->beginChangeGesture();
            on->setValueNotifyingHost(on->getValue() >= 0.5f ? 0.0f : 1.0f);
            on->endChangeGesture();
            ed.selectSlot(slot());
            repaint();
        }
    }
    void mouseUp(const MouseEvent& e) override
    {
        if (stomped) { stomped = false; repaint(); return; }
        if (e.mods.isPopupMenu() || e.mouseWasDraggedSinceMouseDown()) return;
        ed.selectSlot(slot());
    }
    void mouseDrag(const MouseEvent& e) override
    {
        if (stomped || type() < 0 || e.getDistanceFromDragStart() < 6) return;
        if (auto* dc = DragAndDropContainer::findParentDragContainerFor(this))
            if (! dc->isDragAndDropActive()) dc->startDragging("pos:" + String(pos), this);
    }
    bool isInterestedInDragSource(const SourceDetails& d) override
    {
        const auto s = d.description.toString();
        return s.startsWith("fx:") || s.startsWith("pos:");
    }
    void itemDragEnter(const SourceDetails&) override { dropHover = true; repaint(); }
    void itemDragExit(const SourceDetails&) override { dropHover = false; repaint(); }
    void itemDropped(const SourceDetails& d) override
    {
        dropHover = false;
        const auto s = d.description.toString();
        if (s.startsWith("fx:")) ed.loadIntoSlot(slot(), s.fromFirstOccurrenceOf("fx:", false, false).getIntValue());
        else ed.movePedal(s.fromFirstOccurrenceOf("pos:", false, false).getIntValue(), pos);
        repaint();
    }
    void poll() { for (auto* c : controls) c->poll(); }

    PedalEditor& ed;
    const int pos;
    juce::OwnedArray<FaceControl> controls;
    int builtSlot = -2, builtType = -2;
    bool dropHover = false, stomped = false;
};

// ---------------------------------------------------------------------------------------------- tuner
struct Tuner : Component, Timer
{
    explicit Tuner(PedalProcessor& p) : proc(p) { startTimerHz(15); setInterceptsMouseClicks(true, false); }

    void timerCallback() override
    {
        const double sr = proc.sampleRate();
        const int n = sr > 60000.0 ? 4096 : 2048;
        proc.readTuner(raw.data(), n);
        const float f = detector.detect(raw.data(), n, sr);
        if (f > 0.0f)
        {
            const float midi = 69.0f + 12.0f * std::log2(f / 440.0f);
            const int note = roundToInt(midi);
            const float cents = (midi - (float) note) * 100.0f;
            shownCents = note == shownNote ? shownCents * 0.6f + cents * 0.4f : cents;
            shownNote = note;
            shownHz = f;
            holdFrames = 12;
        }
        else if (holdFrames > 0) --holdFrames;
        else shownNote = -1;
        repaint();
    }

    void paint(Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour(Colours::black.withAlpha(0.72f));
        g.fillRoundedRectangle(r, 10.0f);
        auto screen = r.withSizeKeepingCentre(jmin(620.0f, r.getWidth() - 40.0f), jmin(300.0f, r.getHeight() - 40.0f));
        auto glass = neon::screenBezel(g, screen, 10.0f);
        static const char* names[] { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        const bool has = shownNote >= 0;
        const bool inTune = has && std::abs(shownCents) < 3.0f;
        const auto col = ! has ? theme::silkDim : (inTune ? Colour(0xff6dff9c) : theme::accent);
        const String note = has ? String(names[((shownNote % 12) + 12) % 12]) : String("-");
        neon::glowText(g, note, glass.withTrimmedBottom(glass.getHeight() * 0.38f), theme::font(glass.getHeight() * 0.48f, theme::Weight::Black),
                       col, Justification::centred, 10.0f, 0.9f);
        if (has)
        {
            g.setFont(theme::font(14.0f, theme::Weight::Bold));
            g.setColour(theme::silkDim);
            g.drawText(String(shownNote / 12 - 1) + "   " + String(shownHz, 1) + " Hz   " + (shownCents >= 0 ? "+" : "") + String(roundToInt(shownCents)) + " ct",
                       glass.withTrimmedTop(glass.getHeight() * 0.55f).withHeight(20.0f), Justification::centred);
        }
        // the LED cent ladder
        auto ladder = glass.withTrimmedTop(glass.getHeight() * 0.68f).withTrimmedBottom(glass.getHeight() * 0.14f).reduced(30.0f, 0.0f);
        const int segs = 21;
        const float w = ladder.getWidth() / segs;
        const int lit = has ? jlimit(0, segs - 1, roundToInt((shownCents + 50.0f) / 100.0f * (segs - 1))) : -1;
        for (int i = 0; i < segs; ++i)
        {
            auto seg = Rectangle<float>(ladder.getX() + w * (float) i, ladder.getY(), w, ladder.getHeight()).reduced(2.0f, 0.0f);
            const bool centre = i == segs / 2;
            const bool on = i == lit || (inTune && centre);
            const auto c = centre ? Colour(0xff6dff9c) : (std::abs(i - segs / 2) > 6 ? Colour(0xffff3b22) : theme::accent);
            g.setColour(on ? c : c.withAlpha(0.12f));
            g.fillRoundedRectangle(seg, 2.0f);
            if (on) neon::blurred(g, seg.expanded(8.0f), 5.0f, 0.8f, [&](Graphics& lg) { lg.setColour(c); lg.fillRoundedRectangle(seg, 2.0f); });
        }
        neon::glassOverlay(g, glass, 6.0f, true);
        g.setFont(theme::font(12.0f, theme::Weight::Black));
        g.setColour(theme::silkDim);
        g.drawText("TUNER  -  OUTPUT MUTED  -  CLICK TUNER (OR HERE) TO RETURN", screen.withY(screen.getBottom() + 6.0f).withHeight(18.0f), Justification::centred);
    }
    void mouseUp(const MouseEvent&) override { if (onClose) onClose(); }

    PedalProcessor& proc;
    std::array<float, 4096> raw {};
    fx::pedal::PitchDetector detector;
    int shownNote = -1, holdFrames = 0;
    float shownCents = 0.0f, shownHz = 0.0f;
    std::function<void()> onClose;
};
} // namespace

// ================================================================================================ editor
PedalEditor::PedalEditor(PedalProcessor& p) : AudioProcessorEditor(p), proc(p)
{
    theme::applySkin(theme::skinFor("Pedalboard"));
    applyAccent();
    setLookAndFeel(&lnf);
    addAndMakeVisible(content);
    content.setSize(kBaseW, kBaseH);

    headerArea = { 0, 0, kBaseW, kHeader };
    const int top = kHeader + kMargin;
    browserPanel = { kMargin, top, 240, kBaseH - top - kMargin };
    ioPanel = { kBaseW - kMargin - 140, top, 140, kBaseH - top - kMargin };
    const int midX = browserPanel.getRight() + 10, midW = ioPanel.getX() - 10 - midX;
    boardPanel = { midX, top, midW, 46 + 2 * kPedalH + kRowGap + 16 };
    boardArea = { boardPanel.getX() + (boardPanel.getWidth() - (6 * kPedalW + 5 * kPedalGapX)) / 2, boardPanel.getY() + 40, 6 * kPedalW + 5 * kPedalGapX, 2 * kPedalH + kRowGap };
    detailPanel = { midX, boardPanel.getBottom() + 10, midW, kBaseH - kMargin - (boardPanel.getBottom() + 10) };
    detailArea = detailPanel.reduced(14).withTrimmedTop(46);

    browser = std::make_unique<Browser>(*this);
    browserView.setViewedComponent(browser.get(), false);
    browserView.setScrollBarsShown(true, false);
    browserView.setScrollBarThickness(8);
    browserView.setBounds(browserPanel.reduced(10).withTrimmedTop(46));
    browser->setSize(browserView.getWidth() - 10, browser->getHeight());
    content.addAndMakeVisible(browserView);

    for (int i = 0; i < PedalProcessor::kSlots; ++i)
    {
        auto* s = pedals.add(new StompBox(*this, i));
        s->setBounds(slotBounds(i));
        content.addAndMakeVisible(s);
    }
    content.addAndMakeVisible(detail);

    // board I/O
    const char* names[] { "Input", "Output", "A/B Blend" };
    for (int i = 0; i < 3; ++i)
    {
        fx::ParamSpec spec = fx::P(i == 2 ? "blend" : (i == 0 ? "input" : "output"), names[i], i == 2 ? 0.0f : -24.0f, i == 2 ? 100.0f : 24.0f,
                                   i == 2 ? 50.0f : 0.0f, i == 2 ? "%" : "dB");
        auto* c = ioCells.add(ocrui::makeKnob({}, *proc.global(i), spec, 0, names[i]));
        c->setBounds(ioPanel.getX() + (ioPanel.getWidth() - c->naturalW) / 2, ioPanel.getY() + 34 + i * (c->naturalH + 2), c->naturalW, c->naturalH);
        content.addAndMakeVisible(c);
    }
    inMeter = std::make_unique<ocrui::LedMeter>("IN", [this](int c) { return proc.takeInputPeak(c); });
    outMeter = std::make_unique<ocrui::LedMeter>("OUT", [this](int c) { return proc.takeOutputPeak(c); });
    const int mTop = ioCells.getLast()->getBottom() + 14;
    const int mw = (ioPanel.getWidth() - 32) / 2;
    inMeter->setBounds(ioPanel.getX() + 12, mTop, mw, ioPanel.getBottom() - 40 - mTop);
    outMeter->setBounds(ioPanel.getX() + 20 + mw, mTop, mw, ioPanel.getBottom() - 40 - mTop);
    content.addAndMakeVisible(*inMeter);
    content.addAndMakeVisible(*outMeter);

    // header: board presets, tuner, license
    prevBoard.setBounds(424, 17, 34, 36);
    boardName.getProperties().set("screen", true);
    boardName.setBounds(462, 17, 330, 36);
    nextBoard.setBounds(796, 17, 34, 36);
    saveBoard.setBounds(836, 17, 70, 36);
    tunerButton.setBounds(922, 17, 96, 36);
    tunerButton.setClickingTogglesState(true);
    prevBoard.onClick = [this] { stepBoard(-1); };
    nextBoard.onClick = [this] { stepBoard(1); };
    boardName.onClick = [this] { showBoardMenu(); };
    saveBoard.onClick = [this] { saveBoardAs(); };
    tunerButton.onClick = [this] { setTuner(tunerButton.getToggleState()); };
    boardName.setTooltip("Boards: factory and yours");
    for (auto* b : { &prevBoard, &boardName, &nextBoard, &saveBoard, &tunerButton }) content.addAndMakeVisible(b);

    badge.getProperties().set("screen", true);
    badge.onClick = [this] { showActivation(true); };
    badge.setBounds(kBaseW - 300, 17, 286, 36);
    content.addAndMakeVisible(badge);

    content.painter = [this](Graphics& g) {
        g.setGradientFill(ColourGradient(theme::chassisTop, 0, 0, theme::chassisBottom, 0, (float) kBaseH, false));
        g.fillAll();
        if (g.clipRegionIntersects(headerArea))
        {
            auto h = headerArea.toFloat();
            g.setGradientFill(ColourGradient(theme::headerTop, 0, 0, theme::headerBottom, 0, h.getBottom(), false));
            g.fillRect(h);
            neon::neonTube(g, { 0.0f, h.getBottom() - 1.0f }, { h.getRight(), h.getBottom() - 1.0f }, theme::accent, 1.4f, 7.0f);
            const auto crown = theme::crown(theme::accent);
            if (crown.isValid())
            {
                neon::blurred(g, { 10.0f, 8.0f, 54.0f, 54.0f }, 6.0f, 0.8f, [&](Graphics& lg) { lg.drawImage(crown, { 12.0f, 10.0f, 50.0f, 50.0f }); });
                g.drawImage(crown, { 12.0f, 10.0f, 50.0f, 50.0f });
            }
            GlyphArrangement ga;
            ga.addLineOfText(theme::font(32.0f, theme::Weight::BlackItalic), "PEDALBOARD", 72.0f, 40.0f);
            Path path;
            ga.createPath(path);
            g.setColour(Colours::black.withAlpha(0.7f));
            g.fillPath(path, AffineTransform::translation(0.0f, 2.0f));
            g.setGradientFill(ColourGradient(Colour(0xfffffbf4), 0, 14.0f, Colour(0xff6d6670), 0, 42.0f, false));
            g.fillPath(path);
            g.setFont(theme::font(12.5f, theme::Weight::Black));
            g.setColour(theme::silk);
            g.drawText("OCR AUDIO", 74, 45, 200, 16, Justification::centredLeft);
            g.setFont(theme::font(12.0f, theme::Weight::Bold));
            g.setColour(theme::silkDim);
            g.drawText(String("-  30 PEDALS  -  v") + FX_VERSION, 150, 45, 260, 16, Justification::centredLeft);
        }
        auto panel = [&g](Rectangle<int> r, const String& t) {
            if (g.clipRegionIntersects(r.expanded(8))) ocrui::HardwareLookAndFeel::drawPanel(g, r.toFloat(), t);
        };
        panel(browserPanel, "PEDALS");
        panel(boardPanel, "BOARD  -  DRAG TO MOVE  -  RIGHT-CLICK FOR PATH A / B");
        panel(detailPanel, detailTitle);
        panel(ioPanel, "BOARD I/O");
        if (g.clipRegionIntersects(boardPanel)) { paintBoard(g); paintCables(g); }
        if (g.clipRegionIntersects(browserPanel))
        {
            g.setFont(theme::font(11.0f, theme::Weight::Bold));
            g.setColour(theme::silkDim);
            g.drawText("15 real-pedal models  -  15 OCR originals", browserPanel.reduced(14).withTrimmedTop(24).withHeight(16), Justification::centredLeft);
        }
        if (g.clipRegionIntersects(ioPanel))
        {
            g.setFont(theme::font(11.0f, theme::Weight::Bold));
            g.setColour(theme::silkDim);
            const double ms = proc.latency() * 1000.0 / proc.sampleRate();
            g.drawText("LATENCY " + String(ms, 2) + " ms", ioPanel.withTrimmedTop(ioPanel.getHeight() - 32).withHeight(20), Justification::centred);
        }
        if (g.clipRegionIntersects(detailPanel))
        {
            auto strip = detailPanel.reduced(14).withTrimmedTop(24).withHeight(20);
            g.setFont(theme::font(12.5f, theme::Weight::Bold));
            g.setColour(theme::silkDim);
            g.drawText(hint, strip, Justification::centredLeft);
            if (proc.slotPedal(selected) < 0)
            {
                g.setFont(theme::font(16.0f, theme::Weight::Bold));
                g.setColour(theme::silkDim.withAlpha(0.8f));
                g.drawFittedText("Drag a pedal from the list onto the board (or double-click it).\nPick a board from the menu at the top to start from a full rig.",
                                 detailArea, Justification::centred, 2);
            }
        }
    };

    proc.addChangeListener(this);
    setResizable(true, true);
    getConstrainer()->setFixedAspectRatio((double) kBaseW / (double) kBaseH);
    setResizeLimits(kBaseW / 2, kBaseH / 2, kBaseW * 2, kBaseH * 2);
    setSize(kBaseW * 7 / 8, kBaseH * 7 / 8);
    const auto o = proc.order();
    for (int i = 0; i < PedalProcessor::kSlots; ++i) if (proc.slotPedal(o[(size_t) i]) >= 0) { selected = o[(size_t) i]; break; }
    tunerButton.setToggleState(proc.tunerOn(), dontSendNotification);
    if (proc.tunerOn()) setTuner(true);
    refreshBoard();
    updateBadge();
    startTimerHz(30);
}

PedalEditor::~PedalEditor()
{
    stopTimer();
    proc.removeChangeListener(this);
    detail.set.clear(detail);
    setLookAndFeel(nullptr);
}

Rectangle<int> PedalEditor::slotBounds(int position) const
{
    const int row = position / 6, col = position % 6;
    return { boardArea.getX() + col * (kPedalW + kPedalGapX), boardArea.getY() + row * (kPedalH + kRowGap), kPedalW, kPedalH };
}

void PedalEditor::paintBoard(Graphics& g)
{
    // the board itself: black anodised aluminium with hook-and-loop covered rails under every row
    auto board = boardArea.toFloat().expanded(14.0f, 10.0f).withTrimmedTop(-4.0f);
    neon::dropShadow(g, board, 8.0f, 10.0f, { 0.0f, 6.0f }, 0.9f);
    g.setGradientFill(ColourGradient(Colour(0xff232326), board.getX(), board.getY(), Colour(0xff0c0c0e), board.getX(), board.getBottom(), false));
    g.fillRoundedRectangle(board, 8.0f);
    Random rnd(42);
    for (int row = 0; row < 2; ++row)
    {
        const float rowTop = (float) boardArea.getY() + (float) row * (kPedalH + kRowGap);
        for (int k = 0; k < 3; ++k)
        {
            auto rail = Rectangle<float>(board.getX() + 4.0f, rowTop + 26.0f + (float) k * 70.0f, board.getWidth() - 8.0f, 24.0f);
            g.setGradientFill(ColourGradient(Colour(0xff2e2e32), rail.getX(), rail.getY(), Colour(0xff151517), rail.getX(), rail.getBottom(), false));
            g.fillRoundedRectangle(rail, 3.0f);
            for (int i = 0; i < (int) (rail.getWidth() * rail.getHeight() / 14.0f); ++i)
            {
                g.setColour(Colours::white.withAlpha(0.025f + rnd.nextFloat() * 0.03f));
                g.fillRect(rail.getX() + rnd.nextFloat() * rail.getWidth(), rail.getY() + rnd.nextFloat() * rail.getHeight(), 1.0f, 1.0f);
            }
            g.setColour(Colours::white.withAlpha(0.1f));
            g.drawHorizontalLine((int) rail.getY(), rail.getX(), rail.getRight());
            g.setColour(Colours::black.withAlpha(0.6f));
            g.drawHorizontalLine((int) rail.getBottom(), rail.getX(), rail.getRight());
        }
    }
    g.setColour(Colours::white.withAlpha(0.08f));
    g.drawRoundedRectangle(board, 8.0f, 1.0f);
    // lane legend
    auto legend = Rectangle<float>((float) boardPanel.getRight() - 300.0f, (float) boardPanel.getY() + 10.0f, 280.0f, 16.0f);
    g.setFont(theme::font(10.5f, theme::Weight::Black));
    for (int lane = 1; lane <= 2; ++lane)
    {
        auto item = legend.removeFromLeft(140.0f);
        g.setColour(laneColour(lane));
        g.fillRoundedRectangle(item.removeFromLeft(26.0f).withSizeKeepingCentre(26.0f, 5.0f), 2.5f);
        g.setColour(theme::silkDim);
        g.drawText(lane == 1 ? " PATH A (parallel)" : " PATH B (parallel)", item, Justification::centredLeft);
    }
}

void PedalEditor::paintCables(Graphics& g)
{
    // patch cables in signal order between the loaded pedals: guitar -> ... -> output
    const auto o = proc.order();
    std::vector<int> chain;
    for (int pos = 0; pos < PedalProcessor::kSlots; ++pos) if (proc.slotPedal(o[(size_t) pos]) >= 0) chain.push_back(pos);
    auto jackIn = [this](int pos) { auto r = slotBounds(pos).toFloat(); return Point<float>(r.getX() + 1.0f, r.getY() + 47.0f); };
    auto jackOut = [this](int pos) { auto r = slotBounds(pos).toFloat(); return Point<float>(r.getRight() - 1.0f, r.getY() + 47.0f); };
    auto laneOf = [this, &o](int pos) { auto* p = proc.slotLane(o[(size_t) pos]); return roundToInt(p->convertFrom0to1(p->getValue())); };
    const float left = (float) boardArea.getX() - 26.0f, right = (float) boardArea.getRight() + 26.0f;
    g.setFont(theme::font(10.0f, theme::Weight::Black));
    if (chain.empty())
    {
        const float y = (float) boardArea.getY() + 47.0f;
        art::cable(g, { left, y }, { right, y + kPedalH + kRowGap }, { left + 300.0f, y + 40.0f }, { right - 300.0f, y + kPedalH }, kCableMain);
        return;
    }
    const auto in = jackIn(chain.front());
    art::cable(g, { left, in.y + 30.0f }, in, { left + 10.0f, in.y + 30.0f }, { in.x - 30.0f, in.y }, laneColour(laneOf(chain.front())));
    g.setColour(theme::silkDim);
    g.drawText("IN", Rectangle<float>(left - 14.0f, in.y + 38.0f, 40.0f, 12.0f), Justification::centred);
    for (size_t i = 0; i + 1 < chain.size(); ++i)
    {
        const int a = chain[i], b = chain[i + 1];
        const auto pa = jackOut(a), pb = jackIn(b);
        const auto col = laneColour(laneOf(b) != 0 ? laneOf(b) : laneOf(a));
        if (a / 6 == b / 6)
        {
            const float lift = b - a == 1 ? 72.0f : 90.0f;
            art::cable(g, pa, pb, pa.translated(28.0f, -lift), pb.translated(-28.0f, -lift), col);
        }
        else
            art::cable(g, pa, pb, pa.translated(70.0f, 150.0f), pb.translated(-70.0f, -150.0f), col);
    }
    const auto out = jackOut(chain.back());
    art::cable(g, out, { right, out.y + 30.0f }, { out.x + 30.0f, out.y }, { right - 10.0f, out.y + 30.0f }, kCableMain);
    g.setColour(theme::silkDim);
    g.drawText("OUT", Rectangle<float>(right - 26.0f, out.y + 38.0f, 40.0f, 12.0f), Justification::centred);
}

void PedalEditor::applyAccent()
{
    theme::applySkin(theme::skinFor("Pedalboard"));
    lnf.refreshColours();
}

void PedalEditor::selectSlot(int s)
{
    s = jlimit(0, PedalProcessor::kSlots - 1, s);
    if (s == selected && builtFor == s) return;
    selected = s;
    refreshBoard();
}

void PedalEditor::loadIntoSlot(int s, int type)
{
    proc.setSlotPedal(s, type);
    selected = s;
    refreshBoard();
}

void PedalEditor::loadIntoSelected(int type)
{
    int s = selected;
    if (proc.slotPedal(s) >= 0)                    // selected slot busy: use the first empty one, if any
    {
        const auto o = proc.order();
        for (int i = 0; i < PedalProcessor::kSlots; ++i) if (proc.slotPedal(o[(size_t) i]) < 0) { s = o[(size_t) i]; break; }
    }
    loadIntoSlot(s, type);
}

void PedalEditor::movePedal(int fromPos, int toPos) { proc.moveSlot(fromPos, toPos); refreshBoard(); }

void PedalEditor::showPedalMenu(int s, Component* target)
{
    const int t = proc.slotPedal(s);
    if (t < 0) return;
    auto* lane = proc.slotLane(s);
    const int cur = roundToInt(lane->convertFrom0to1(lane->getValue()));
    PopupMenu m;
    m.addSectionHeader(String(catalogue()[(size_t) t].name) + (fx::pedal::isReal(catalogue()[(size_t) t]) ? String("  -  after ") + catalogue()[(size_t) t].basedOn : String()));
    m.addItem(1, "Main chain", true, cur == 0);
    m.addItem(2, "Parallel PATH A", true, cur == 1);
    m.addItem(3, "Parallel PATH B", true, cur == 2);
    m.addSeparator();
    m.addItem(4, proc.slotOn(s)->getValue() >= 0.5f ? "Bypass" : "Switch on");
    m.addItem(5, "Reset knobs");
    m.addItem(6, "Remove from board");
    Component::SafePointer<PedalEditor> safe(this);
    m.showMenuAsync(PopupMenu::Options().withTargetComponent(target), [safe, s](int r) {
        if (safe == nullptr || r == 0) return;
        auto& pr = safe->proc;
        if (r >= 1 && r <= 3)
        {
            auto* ln = pr.slotLane(s);
            ln->beginChangeGesture();
            ln->setValueNotifyingHost(ln->convertTo0to1((float) (r - 1)));
            ln->endChangeGesture();
        }
        else if (r == 4)
        {
            auto* on = pr.slotOn(s);
            on->beginChangeGesture();
            on->setValueNotifyingHost(on->getValue() >= 0.5f ? 0.0f : 1.0f);
            on->endChangeGesture();
        }
        else if (r == 5)
            for (int k = 0; k < PedalProcessor::kSlotParams; ++k)
                if (auto* p = pr.slotParam(s, k); p->isUsed()) p->setValueNotifyingHost(p->getDefaultValue());
        if (r == 6) safe->loadIntoSlot(s, -1);
        else safe->refreshBoard();
    });
}

void PedalEditor::touched(int s, int idx)
{
    const int t = proc.slotPedal(s);
    if (t < 0) return;
    const auto specs = proc.slotSpecs(s);
    if (idx < 0 || idx >= (int) specs.size()) return;
    hint = String(catalogue()[(size_t) t].name) + "   " + String(specs[(size_t) idx].name).toUpperCase() + "   " + proc.slotParam(s, idx)->getCurrentValueAsText();
    content.repaint(detailPanel);
}

void PedalEditor::refreshBoard()
{
    const int t = proc.slotPedal(selected);
    const auto o = proc.order();
    int pos = 0;
    for (int i = 0; i < PedalProcessor::kSlots; ++i) if (o[(size_t) i] == selected) pos = i;
    if (t >= 0)
    {
        const auto& info = catalogue()[(size_t) t];
        detailTitle = "PEDAL " + String(pos + 1) + "  -  " + String(info.name)
                    + (fx::pedal::isReal(info) ? String("  -  BASED ON ") + String(info.basedOn).toUpperCase() : String("  -  OCR ORIGINAL"));
    }
    else detailTitle = "PEDAL " + String(pos + 1) + "  -  EMPTY";
    boardName.setButtonText(proc.boardName());
    if (builtFor != selected || builtType != t) buildDetailPanel();
    for (auto* p : pedals) { auto* sb = static_cast<StompBox*>(p); sb->rebuild(); sb->repaint(); }
    content.repaint();
}

void PedalEditor::buildDetailPanel()
{
    builtFor = selected;
    builtType = proc.slotPedal(selected);
    hint.clear();
    detail.set.clear(detail);
    detail.setVisible(false);
    if (builtType < 0) return;

    auto specs = proc.slotSpecs(selected);
    auto layout = proc.slotLayout(selected);
    layout.displays.clear();                    // the pedal itself is the display here
    const int nFx = (int) specs.size();
    specs.push_back(fx::T("slot_on", "Pedal On", true));
    specs.push_back(fx::C("slot_lane", "Lane", { "Main", "Path A", "Path B" }, 0));
    if (layout.rows.empty()) layout.rows.push_back({});
    layout.rows.back().panels.push_back({ "ROUTING", { "slot_on", "slot_lane" }, false });
    const int s = selected;
    detail.set.build(detail, layout, specs,
                     [this, s, nFx](int i) -> RangedAudioParameter* {
                         if (i < nFx) return proc.slotParam(s, i);
                         return i == nFx ? proc.slotOn(s) : proc.slotLane(s);
                     },
                     [this, nFx, s](int idx) { if (idx >= 0 && idx < nFx) touched(s, idx); });
    const int w0 = jmax(400, detail.set.naturalWidth());
    const int h0 = detail.set.layout(0, 0, w0);
    detail.setSize(w0, h0);
    const float scale = jmin(1.0f, (float) detailArea.getWidth() / (float) w0, (float) detailArea.getHeight() / (float) h0);
    const int sw = roundToInt(w0 * scale), sh = roundToInt(h0 * scale);
    detail.setTopLeftPosition(0, 0);
    detail.setTransform(AffineTransform::scale(scale).translated((float) (detailArea.getX() + (detailArea.getWidth() - sw) / 2),
                                                                 (float) (detailArea.getY() + (detailArea.getHeight() - sh) / 2)));
    detail.setVisible(true);
    hint = String(catalogue()[(size_t) builtType].blurb) + "   -   double-click a knob to reset, shift-drag for fine";
}

void PedalEditor::showBoardMenu()
{
    PopupMenu m;
    m.addSectionHeader("FACTORY BOARDS");
    const auto& boards = fx::pedal::factoryBoards();
    for (int i = 0; i < (int) boards.size(); ++i) m.addItem(1 + i, boards[(size_t) i].name, true, proc.getCurrentProgram() == i && proc.boardName() == boards[(size_t) i].name);
    const auto files = PedalProcessor::userBoardFolder().findChildFiles(File::findFiles, false, "*.ocrboard");
    Array<File> sorted(files);
    sorted.sort();
    if (! sorted.isEmpty())
    {
        m.addSectionHeader("MY BOARDS");
        for (int i = 0; i < sorted.size(); ++i) m.addItem(1000 + i, sorted[i].getFileNameWithoutExtension(), true, proc.boardName() == sorted[i].getFileNameWithoutExtension());
    }
    m.addSeparator();
    m.addItem(500, "Save Board As...");
    m.addItem(501, "Open Boards Folder");
    Component::SafePointer<PedalEditor> safe(this);
    m.showMenuAsync(PopupMenu::Options().withTargetComponent(&boardName), [safe, sorted](int r) {
        if (safe == nullptr || r == 0) return;
        if (r == 500) { safe->saveBoardAs(); return; }
        if (r == 501) { auto d = PedalProcessor::userBoardFolder(); d.createDirectory(); d.startAsProcess(); return; }
        if (r >= 1000) safe->proc.loadUserBoard(sorted[r - 1000]);
        else safe->proc.loadFactoryBoard(r - 1);
        safe->selected = 0;
        safe->builtFor = -2;
        safe->refreshBoard();
    });
}

void PedalEditor::stepBoard(int delta)
{
    const int n = (int) fx::pedal::factoryBoards().size();
    proc.loadFactoryBoard(((proc.getCurrentProgram() + delta) % n + n) % n);
    selected = 0;
    builtFor = -2;
    refreshBoard();
}

void PedalEditor::saveBoardAs()
{
    auto* w = new AlertWindow("Save board", "Name for this board:", MessageBoxIconType::NoIcon);
    w->addTextEditor("name", proc.boardName());
    w->addButton("Save", 1, KeyPress(KeyPress::returnKey));
    w->addButton("Cancel", 0, KeyPress(KeyPress::escapeKey));
    Component::SafePointer<PedalEditor> safe(this);
    w->enterModalState(true, ModalCallbackFunction::create([safe, w](int r) {
        if (safe == nullptr || r != 1) return;
        const auto nm = File::createLegalFileName(w->getTextEditorContents("name").trim());
        if (nm.isEmpty()) return;
        safe->proc.saveUserBoard(PedalProcessor::userBoardFolder().getChildFile(nm + ".ocrboard"));
        safe->refreshBoard();
    }), true);
}

void PedalEditor::setTuner(bool on)
{
    proc.setTuner(on);
    tunerButton.setToggleState(on, dontSendNotification);
    if (on && tuner == nullptr)
    {
        auto t = std::make_unique<Tuner>(proc);
        t->onClose = [this] { MessageManager::callAsync([sp = Component::SafePointer<PedalEditor>(this)] { if (sp != nullptr) sp->setTuner(false); }); };
        t->setBounds(boardPanel.reduced(6));
        content.addAndMakeVisible(*t);
        tuner = std::move(t);
    }
    else if (! on && tuner != nullptr)
    {
        content.removeChildComponent(tuner.get());
        tuner.reset();
    }
}

void PedalEditor::updateBadge()
{
    const String t = proc.license().describe();
    if (t != lastBadge)
    {
        lastBadge = t;
        badge.setButtonText(t);
        badge.repaint();
    }
    if (proc.license().getState() == ocr::LicenseClient::State::TrialExpired && ! autoShownActivation)
    {
        autoShownActivation = true;
        showActivation(true);
    }
}

void PedalEditor::showActivation(bool show)
{
    if (show && activation == nullptr)
    {
        Component::SafePointer<PedalEditor> safe(this);
        activation = std::make_unique<ocrui::ActivationPanel>(proc.license(), "Pedalboard", [safe] {
            MessageManager::callAsync([safe] { if (safe != nullptr) safe->showActivation(false); });
        });
        addAndMakeVisible(*activation);
        activation->setBounds(getLocalBounds());
    }
    else if (! show && activation != nullptr)
    {
        removeChildComponent(activation.get());
        activation.reset();
        lastBadge.clear();
        updateBadge();
    }
}

void PedalEditor::timerCallback()
{
    inMeter->tick();
    outMeter->tick();
    if (slowTick % 2 == 0) for (auto* p : pedals) static_cast<StompBox*>(p)->poll();      // host automation moves the knobs
    if (++slowTick % 15 == 0)
    {
        updateBadge();
        for (auto* p : pedals) p->repaint();                 // LEDs / lanes changed by host automation
        content.repaint(boardPanel);
        content.repaint(ioPanel);
        if (boardName.getButtonText() != proc.boardName()) boardName.setButtonText(proc.boardName());
    }
}

void PedalEditor::resized()
{
    content.setTransform(AffineTransform::scale((float) getWidth() / (float) kBaseW));
    if (activation) activation->setBounds(getLocalBounds());
}

void PedalEditor::paint(Graphics& g) { g.fillAll(theme::bg); }
