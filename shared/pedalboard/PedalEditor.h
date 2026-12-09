// OCR Pedalboard - front panel.
//   header : OCR crown, board presets (factory + yours), TUNER, license badge.
//   left   : the PEDALS browser - 30 pedals by category; models of real pedals show what they're based on.
//            Drag a pedal onto the board (or double-click it).
//   centre : the BOARD - 12 slots in two rows, patch cables in signal order. Every pedal is a real stompbox:
//            turn its knobs, flip its switches, stomp the footswitch. Drag a pedal to move it, right-click for
//            lane (MAIN / PATH A / PATH B) and remove. Below: the selected pedal's full OCR control panel.
//   right  : board input / output / A-B blend and IN/OUT meters.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "PedalProcessor.h"
#include "HardwareLookAndFeel.h"
#include "Meters.h"
#include "ActivationPanel.h"
#include "PanelCells.h"

class PedalEditor : public juce::AudioProcessorEditor,
                    public juce::DragAndDropContainer,
                    private juce::ChangeListener,
                    private juce::Timer
{
public:
    explicit PedalEditor(PedalProcessor&);
    ~PedalEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;

    // called by the child components
    void selectSlot(int slot);
    void loadIntoSlot(int slot, int catalogueIndex);
    void loadIntoSelected(int catalogueIndex);
    void movePedal(int fromPos, int toPos);
    void showPedalMenu(int slot, juce::Component* target);
    void touched(int slot, int paramIndex);
    int selectedSlot() const { return selected; }
    PedalProcessor& processor() { return proc; }
    void showActivation(bool show);
    juce::Rectangle<int> slotBounds(int position) const;

    static constexpr int kBaseW = 1440, kBaseH = 900;

private:
    void changeListenerCallback(juce::ChangeBroadcaster*) override { refreshBoard(); }
    void timerCallback() override;
    void refreshBoard();
    void buildDetailPanel();
    void applyAccent();
    void updateBadge();
    void showBoardMenu();
    void stepBoard(int delta);
    void saveBoardAs();
    void setTuner(bool on);
    void paintBoard(juce::Graphics&);
    void paintCables(juce::Graphics&);

    struct Content : juce::Component
    {
        std::function<void(juce::Graphics&)> painter;
        void paint(juce::Graphics& g) override { if (painter) painter(g); }
    };
    struct DetailContent : juce::Component
    {
        ocrui::PanelSet set;
        void paint(juce::Graphics& g) override { set.paint(g); }
    };

    PedalProcessor& proc;
    ocrui::HardwareLookAndFeel lnf;
    Content content;
    std::unique_ptr<juce::Component> browser, tuner;
    juce::Viewport browserView;
    juce::OwnedArray<juce::Component> pedals;
    DetailContent detail;
    juce::OwnedArray<ocrui::Cell> ioCells;
    std::unique_ptr<ocrui::LedMeter> inMeter, outMeter;
    juce::TextButton badge, boardName, prevBoard { "<" }, nextBoard { ">" }, saveBoard { "SAVE" }, tunerButton { "TUNER" };
    std::unique_ptr<ocrui::ActivationPanel> activation;
    juce::Rectangle<int> headerArea, browserPanel, boardPanel, boardArea, detailPanel, ioPanel, detailArea;
    juce::String detailTitle, hint, lastBadge;
    int selected = 0, builtFor = -2, builtType = -2;
    bool autoShownActivation = false;
    int slowTick = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PedalEditor)
};
