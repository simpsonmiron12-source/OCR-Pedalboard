// OCR Pedalboard - processor. Hosts fx::PedalEngine (12 pedal slots, parallel A/B paths) and exposes it
// to the DAW: input / output / A-B blend, per-slot ON and LANE, and 12 automatable parameters per slot whose
// name, range and value text follow whichever pedal is in that slot (so a wah PEDAL can be automated or
// MIDI-learned in the host). Board presets: factory boards + the customer's own (.ocrboard files).
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Effect.h"
#include "ocr_licensing/OCRLicensing.h"

// A pedal parameter: always normalised 0..1 for the host; the range / text come from the loaded pedal.
class PedalParam : public juce::RangedAudioParameter
{
public:
    PedalParam(int slot, int index);
    void configure(const fx::ParamSpec* spec, const juce::String& pedalName);   // nullptr = slot empty / unused
    bool isUsed() const { return used; }

    float getValue() const override { return value.load(std::memory_order_relaxed); }
    void setValue(float v) override { value.store(juce::jlimit(0.0f, 1.0f, v), std::memory_order_relaxed); }
    float getDefaultValue() const override { return defNorm; }
    juce::String getName(int maxLen) const override;
    juce::String getLabel() const override;
    int getNumSteps() const override;
    bool isDiscrete() const override { return discrete; }
    bool isBoolean() const override { return boolean; }
    juce::String getText(float normalised, int maxLen) const override;
    float getValueForText(const juce::String&) const override;
    const juce::NormalisableRange<float>& getNormalisableRange() const override { return range; }

    std::atomic<float> value { 0.0f };

private:
    const int slot, index;
    mutable juce::SpinLock lock;
    juce::NormalisableRange<float> range { 0.0f, 1.0f };
    juce::String name, unit;
    juce::StringArray choices;
    float defNorm = 0.0f;
    bool used = false, discrete = false, boolean = false;
};

class PedalProcessor : public juce::AudioProcessor, public juce::ChangeBroadcaster, private juce::Timer
{
public:
    static constexpr int kSlots = fx::PedalEngine::kSlots;
    static constexpr int kSlotParams = fx::PedalEngine::kSlotParams;

    PedalProcessor();
    ~PedalProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return FX_PRODUCT_NAME; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return engine.tailSeconds(); }
    int getNumPrograms() override { return (int) fx::pedal::factoryBoards().size(); }
    int getCurrentProgram() override { return juce::jmax(0, currentFactory); }
    void setCurrentProgram(int i) override { loadFactoryBoard(i); }
    const juce::String getProgramName(int i) override;
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    // ---- board editing (message thread) -------------------------------------------------------------
    void setSlotPedal(int slot, int catalogueIndex);    // -1 = clear
    int slotPedal(int slot) const { return engine.slotType(slot); }
    std::vector<fx::ParamSpec> slotSpecs(int slot) const { return engine.slotSpecs(slot); }
    fx::UILayout slotLayout(int slot) const { return engine.slotLayout(slot); }
    float slotMeter(int slot) const { return engine.slotMeter(slot); }
    void moveSlot(int fromPos, int toPos);              // positions on the board, 0..11
    std::array<int, kSlots> order() const;
    int paramIndexFor(int slot, const juce::String& id) const;   // -1 if the pedal has no such parameter

    PedalParam* slotParam(int slot, int k) const { return slotParams[(size_t) (slot * kSlotParams + k)]; }
    juce::RangedAudioParameter* slotOn(int s) const { return onParams[(size_t) s]; }
    juce::RangedAudioParameter* slotLane(int s) const { return laneParams[(size_t) s]; }
    juce::RangedAudioParameter* global(int i) const { return globals[(size_t) i]; }

    // ---- boards ----------------------------------------------------------------------------------------
    void loadFactoryBoard(int index);
    void clearBoard();
    bool saveUserBoard(const juce::File&);
    bool loadUserBoard(const juce::File&);
    static juce::File userBoardFolder();
    juce::String boardName() const { return currentBoard; }

    // ---- tuner -----------------------------------------------------------------------------------------
    void setTuner(bool on) { engine.setTunerMute(on); }
    bool tunerOn() const { return engine.tunerMuted(); }
    double readTuner(float* dst, int n) const { return engine.readTuner(dst, n); }

    ocr::LicenseClient& license() { return licenseClient; }
    float takeInputPeak(int ch)  { return inPeak[juce::jlimit(0, 1, ch)].exchange(0.0f); }
    float takeOutputPeak(int ch) { return outPeak[juce::jlimit(0, 1, ch)].exchange(0.0f); }
    int latency() const { return getLatencySamples(); }
    double sampleRate() const { return getSampleRate() > 0 ? getSampleRate() : 48000.0; }

private:
    void timerCallback() override { engine.collectGarbage(); updateLatency(); }
    void syncParams();
    void updateLatency();
    std::unique_ptr<juce::XmlElement> boardXml() const;
    void restoreBoard(const juce::XmlElement&);

    fx::PedalEngine engine;
    ocr::LicenseClient licenseClient;
    std::vector<PedalParam*> slotParams;
    std::vector<juce::RangedAudioParameter*> onParams, laneParams, globals;
    int preparedBlock = 512, currentFactory = -1;
    juce::String currentBoard { "Init - Empty Board" };
    std::atomic<float> inPeak[2] {}, outPeak[2] {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PedalProcessor)
};
