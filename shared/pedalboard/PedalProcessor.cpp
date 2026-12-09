#include "PedalProcessor.h"
#include "PedalEditor.h"

using fx::PedalEngine;
namespace cat = fx::pedal;

namespace
{
juce::String formatValue(float v, const juce::String& unit)
{
    const float a = std::abs(v);
    if (unit == "Hz" && a >= 1000.0f) return juce::String(v / 1000.0f, a >= 10000.0f ? 1 : 2) + " kHz";
    if (unit == "ms" && a >= 1000.0f) return juce::String(v / 1000.0f, 2) + " s";
    if (unit.isEmpty()) return juce::String(v, 1);           // real-pedal knobs read 0.0 .. 10.0 like the hardware
    const int dec = a >= 100.0f ? 0 : (a >= 10.0f ? 1 : 2);
    return juce::String(v, dec) + " " + unit;
}
}

// ================================================================================================ PedalParam
PedalParam::PedalParam(int s, int k)
    : RangedAudioParameter(juce::ParameterID { "s" + juce::String(s + 1) + "p" + juce::String(k + 1), 1 },
                           "Pedal " + juce::String(s + 1) + " P" + juce::String(k + 1)),
      slot(s), index(k)
{
    configure(nullptr, {});
}

void PedalParam::configure(const fx::ParamSpec* spec, const juce::String& pedalName)
{
    const juce::SpinLock::ScopedLockType sl(lock);
    choices.clear();
    used = spec != nullptr;
    discrete = boolean = false;
    if (spec == nullptr)
    {
        name = "Pedal " + juce::String(slot + 1) + " -";
        unit = {};
        range = juce::NormalisableRange<float>(0.0f, 1.0f);
        defNorm = 0.0f;
        return;
    }
    name = juce::String(slot + 1) + " " + pedalName + " " + juce::String(spec->name);
    unit = juce::String(spec->unit);
    const auto r = PedalEngine::Range::from(*spec);
    if (spec->kind == fx::ParamKind::Float)
    {
        range = juce::NormalisableRange<float>(spec->min, spec->max, spec->step);
        if (std::isfinite(spec->centre) && spec->centre > spec->min && spec->centre < spec->max) range.setSkewForCentre(spec->centre);
    }
    else
    {
        range = juce::NormalisableRange<float>(spec->min, spec->max, 1.0f);
        discrete = true;
        boolean = spec->kind == fx::ParamKind::Toggle;
        for (auto& c : spec->choices) choices.add(juce::String(c));
    }
    defNorm = r.norm(spec->def);
}

juce::String PedalParam::getName(int maxLen) const { const juce::SpinLock::ScopedLockType sl(lock); return name.substring(0, maxLen); }
juce::String PedalParam::getLabel() const { const juce::SpinLock::ScopedLockType sl(lock); return unit; }
int PedalParam::getNumSteps() const
{
    const juce::SpinLock::ScopedLockType sl(lock);
    if (boolean) return 2;
    if (discrete) return juce::jmax(2, choices.size());
    return juce::AudioProcessor::getDefaultNumParameterSteps();
}
juce::String PedalParam::getText(float n, int maxLen) const
{
    const juce::SpinLock::ScopedLockType sl(lock);
    if (! used) return "-";
    const float v = range.convertFrom0to1(juce::jlimit(0.0f, 1.0f, n));
    if (boolean) return v >= 0.5f ? "On" : "Off";
    if (choices.size() > 0) return choices[juce::jlimit(0, choices.size() - 1, juce::roundToInt(v))].substring(0, maxLen);
    return formatValue(v, unit).substring(0, maxLen);
}
float PedalParam::getValueForText(const juce::String& t) const
{
    const juce::SpinLock::ScopedLockType sl(lock);
    if (choices.size() > 0)
    {
        const int i = choices.indexOf(t, true);
        return range.convertTo0to1((float) juce::jmax(0, i));
    }
    if (boolean) return t.equalsIgnoreCase("on") || t.getFloatValue() >= 0.5f ? 1.0f : 0.0f;
    float v = t.getFloatValue();
    if (unit == "Hz" && t.containsIgnoreCase("k")) v *= 1000.0f;
    return range.convertTo0to1(juce::jlimit(range.start, range.end, v));
}

// ================================================================================================ processor
PedalProcessor::PedalProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      licenseClient([] {
          ocr::LicenseConfig cfg;
          cfg.productId = juce::String(FX_PRODUCT_ID).toLowerCase();
          cfg.productName = FX_PRODUCT_NAME;
          return cfg;
      }())
{
    engine.initDefaults();
    auto addFloat = [this](const juce::String& id, const juce::String& nm, float a, float b, float d, const juce::String& unit) {
        auto attrs = juce::AudioParameterFloatAttributes().withLabel(unit).withStringFromValueFunction([unit](float v, int) { return formatValue(v, unit); });
        auto* p = new juce::AudioParameterFloat(juce::ParameterID { id, 1 }, nm, juce::NormalisableRange<float>(a, b), d, attrs);
        addParameter(p);
        return p;
    };
    globals.push_back(addFloat("input", "Input", -24.0f, 24.0f, 0.0f, "dB"));
    globals.push_back(addFloat("output", "Output", -24.0f, 24.0f, 0.0f, "dB"));
    globals.push_back(addFloat("blend", "A/B Blend", 0.0f, 100.0f, 50.0f, "%"));
    for (int s = 0; s < kSlots; ++s)
    {
        auto* on = new juce::AudioParameterBool(juce::ParameterID { "s" + juce::String(s + 1) + "on", 1 }, "Pedal " + juce::String(s + 1) + " On", true);
        addParameter(on);
        onParams.push_back(on);
        auto* lane = new juce::AudioParameterChoice(juce::ParameterID { "s" + juce::String(s + 1) + "lane", 1 }, "Pedal " + juce::String(s + 1) + " Lane",
                                                    juce::StringArray { "Main", "Path A", "Path B" }, 0);
        addParameter(lane);
        laneParams.push_back(lane);
    }
    for (int s = 0; s < kSlots; ++s)
        for (int k = 0; k < kSlotParams; ++k)
        {
            auto* p = new PedalParam(s, k);
            addParameter(p);
            slotParams.push_back(p);
        }
    startTimerHz(4);
}

PedalProcessor::~PedalProcessor() { stopTimer(); }

bool PedalProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    if (in != out) return false;
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void PedalProcessor::syncParams()
{
    for (int i = 0; i < PedalEngine::kGlobalCount; ++i) engine.setParam(i, globals[(size_t) i]->convertFrom0to1(globals[(size_t) i]->getValue()));
    for (int s = 0; s < kSlots; ++s)
    {
        engine.setParam(PedalEngine::onIndex(s), onParams[(size_t) s]->getValue() >= 0.5f ? 1.0f : 0.0f);
        engine.setParam(PedalEngine::laneIndex(s), laneParams[(size_t) s]->convertFrom0to1(laneParams[(size_t) s]->getValue()));
        for (int k = 0; k < kSlotParams; ++k) engine.setParam(PedalEngine::slotParamIndex(s, k), slotParam(s, k)->value.load(std::memory_order_relaxed));
    }
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            engine.setTransport(pos->getBpm().orFallback(120.0), pos->getPpqPosition().orFallback(0.0), pos->getIsPlaying());
}

void PedalProcessor::updateLatency()
{
    const int l = engine.latencySamples();
    if (l != getLatencySamples()) setLatencySamples(l);
}

void PedalProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    preparedBlock = juce::jmax(16, samplesPerBlock);
    syncParams();
    engine.prepare(sampleRate, preparedBlock);
    updateLatency();
}

void PedalProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int nch = juce::jmin(2, getTotalNumInputChannels());
    const int n = buffer.getNumSamples();
    for (int c = nch; c < getTotalNumOutputChannels(); ++c) buffer.clear(c, 0, n);
    syncParams();
    for (int c = 0; c < nch; ++c)
    {
        const float pk = buffer.getMagnitude(c, 0, n);
        if (pk > inPeak[c].load()) inPeak[c].store(pk);
    }
    if (licenseClient.shouldSilence()) { buffer.clear(); return; }

    float* ptrs[2] {};
    for (int start = 0; start < n; start += preparedBlock)
    {
        const int len = juce::jmin(preparedBlock, n - start);
        for (int c = 0; c < nch; ++c) ptrs[c] = buffer.getWritePointer(c, start);
        engine.process(ptrs, nch, len);
    }
    bool bad = false;
    for (int c = 0; c < nch && ! bad; ++c)
    {
        const float* d = buffer.getReadPointer(c);
        for (int i = 0; i < n; ++i) if (! std::isfinite(d[i]) || std::abs(d[i]) > 1000.0f) { bad = true; break; }
    }
    if (bad) { engine.reset(); buffer.clear(); }
    for (int c = 0; c < 2; ++c)
    {
        const float pk = buffer.getMagnitude(juce::jmin(c, nch - 1), 0, n);
        if (pk > outPeak[c].load()) outPeak[c].store(pk);
    }
}

void PedalProcessor::setSlotPedal(int slot, int type)
{
    auto specs = engine.setSlotType(slot, type);
    const juce::String nm = type >= 0 ? juce::String(cat::catalogue()[(size_t) type].name) : juce::String();
    for (int k = 0; k < kSlotParams; ++k)
    {
        auto* p = slotParam(slot, k);
        p->configure(k < (int) specs.size() ? &specs[(size_t) k] : nullptr, nm);
        p->setValueNotifyingHost(p->getDefaultValue());
    }
    onParams[(size_t) slot]->setValueNotifyingHost(1.0f);
    updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withParameterInfoChanged(true));
    updateLatency();
    sendChangeMessage();
}

int PedalProcessor::paramIndexFor(int slot, const juce::String& id) const
{
    const auto specs = engine.slotSpecs(slot);
    for (int k = 0; k < (int) specs.size(); ++k) if (id == juce::String(specs[(size_t) k].id)) return k;
    return -1;
}

std::array<int, PedalProcessor::kSlots> PedalProcessor::order() const
{
    std::array<int, kSlots> o {};
    const int* src = engine.getOrder();
    for (int i = 0; i < kSlots; ++i) o[(size_t) i] = src[i];
    return o;
}

void PedalProcessor::moveSlot(int fromPos, int toPos)
{
    auto o = order();
    fromPos = juce::jlimit(0, kSlots - 1, fromPos);
    toPos = juce::jlimit(0, kSlots - 1, toPos);
    if (fromPos == toPos) return;
    const int moving = o[(size_t) fromPos];
    std::vector<int> v(o.begin(), o.end());
    v.erase(v.begin() + fromPos);
    v.insert(v.begin() + toPos, moving);
    engine.setOrder(v.data());
    sendChangeMessage();
}

const juce::String PedalProcessor::getProgramName(int i)
{
    const auto& b = cat::factoryBoards();
    return i >= 0 && i < (int) b.size() ? juce::String(b[(size_t) i].name) : juce::String();
}

void PedalProcessor::clearBoard()
{
    for (int s = 0; s < kSlots; ++s)
    {
        setSlotPedal(s, -1);
        laneParams[(size_t) s]->setValueNotifyingHost(0.0f);
    }
    int o[kSlots];
    for (int i = 0; i < kSlots; ++i) o[i] = i;
    engine.setOrder(o);
}

void PedalProcessor::loadFactoryBoard(int index)
{
    const auto& boards = cat::factoryBoards();
    if (index < 0 || index >= (int) boards.size()) return;
    const auto& b = boards[(size_t) index];
    clearBoard();
    int s = 0;
    for (auto& bs : b.slots)
    {
        const int t = cat::findPedal(bs.pedal);
        if (t < 0 || s >= kSlots) continue;
        setSlotPedal(s, t);
        laneParams[(size_t) s]->setValueNotifyingHost(laneParams[(size_t) s]->convertTo0to1((float) bs.lane));
        onParams[(size_t) s]->setValueNotifyingHost(bs.on ? 1.0f : 0.0f);
        const auto specs = engine.slotSpecs(s);
        for (auto& kv : bs.values)
            for (int k = 0; k < (int) specs.size(); ++k)
                if (kv.first == specs[(size_t) k].id)
                    slotParam(s, k)->setValueNotifyingHost(PedalEngine::Range::from(specs[(size_t) k]).norm(kv.second));
        ++s;
    }
    globals[2]->setValueNotifyingHost(globals[2]->convertTo0to1(b.blend));
    globals[1]->setValueNotifyingHost(globals[1]->convertTo0to1(b.output));
    currentFactory = index;
    currentBoard = b.name;
    sendChangeMessage();
}

juce::File PedalProcessor::userBoardFolder()
{
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("OCR Audio").getChildFile("Presets").getChildFile("Pedalboard");
}

bool PedalProcessor::saveUserBoard(const juce::File& f)
{
    auto xml = boardXml();
    xml->setAttribute("boardName", f.getFileNameWithoutExtension());
    f.getParentDirectory().createDirectory();
    if (! xml->writeTo(f)) return false;
    currentBoard = f.getFileNameWithoutExtension();
    currentFactory = -1;
    sendChangeMessage();
    return true;
}

bool PedalProcessor::loadUserBoard(const juce::File& f)
{
    auto xml = juce::XmlDocument::parse(f);
    if (xml == nullptr || ! xml->hasTagName("OCRPEDALBOARD")) return false;
    restoreBoard(*xml);
    currentBoard = f.getFileNameWithoutExtension();
    currentFactory = -1;
    sendChangeMessage();
    return true;
}

juce::AudioProcessorEditor* PedalProcessor::createEditor() { return new PedalEditor(*this); }

std::unique_ptr<juce::XmlElement> PedalProcessor::boardXml() const
{
    auto root = std::make_unique<juce::XmlElement>("OCRPEDALBOARD");
    root->setAttribute("pluginVersion", FX_VERSION);
    root->setAttribute("boardName", currentBoard);
    for (int i = 0; i < (int) globals.size(); ++i) root->setAttribute("g" + juce::String(i), globals[(size_t) i]->getValue());
    const auto o = order();
    juce::String ord;
    for (int i = 0; i < kSlots; ++i) ord << o[(size_t) i] << (i < kSlots - 1 ? "," : "");
    root->setAttribute("order", ord);
    const auto& c = cat::catalogue();
    for (int s = 0; s < kSlots; ++s)
    {
        auto* e = root->createNewChildElement("PEDAL");
        e->setAttribute("slot", s);
        const int t = engine.slotType(s);
        e->setAttribute("pedal", t >= 0 ? juce::String(c[(size_t) t].id) : juce::String());
        e->setAttribute("on", onParams[(size_t) s]->getValue());
        e->setAttribute("lane", laneParams[(size_t) s]->getValue());
        if (t >= 0)
        {
            const auto specs = engine.slotSpecs(s);
            for (int k = 0; k < (int) specs.size() && k < kSlotParams; ++k)
                e->setAttribute("p_" + juce::String(specs[(size_t) k].id), slotParam(s, k)->getValue());   // by id: survives pedal updates
        }
    }
    return root;
}

void PedalProcessor::restoreBoard(const juce::XmlElement& xml)
{
    for (int i = 0; i < (int) globals.size(); ++i)
        if (xml.hasAttribute("g" + juce::String(i))) globals[(size_t) i]->setValueNotifyingHost((float) xml.getDoubleAttribute("g" + juce::String(i)));
    for (auto* e : xml.getChildWithTagNameIterator("PEDAL"))
    {
        const int s = e->getIntAttribute("slot", -1);
        if (s < 0 || s >= kSlots) continue;
        const int t = cat::findPedal(e->getStringAttribute("pedal").toStdString());
        setSlotPedal(s, t);
        onParams[(size_t) s]->setValueNotifyingHost((float) e->getDoubleAttribute("on", 1.0));
        laneParams[(size_t) s]->setValueNotifyingHost((float) e->getDoubleAttribute("lane", 0.0));
        const auto specs = engine.slotSpecs(s);
        for (int k = 0; k < (int) specs.size() && k < kSlotParams; ++k)
            if (e->hasAttribute("p_" + juce::String(specs[(size_t) k].id)))
                slotParam(s, k)->setValueNotifyingHost((float) e->getDoubleAttribute("p_" + juce::String(specs[(size_t) k].id)));
    }
    juce::StringArray parts = juce::StringArray::fromTokens(xml.getStringAttribute("order"), ",", "");
    if (parts.size() == kSlots)
    {
        int o[kSlots];
        bool seen[kSlots] {};
        bool valid = true;
        for (int i = 0; i < kSlots; ++i)
        {
            o[i] = parts[i].getIntValue();
            valid = valid && o[i] >= 0 && o[i] < kSlots && ! seen[o[i]];
            if (valid) seen[o[i]] = true;
        }
        if (valid) engine.setOrder(o);
    }
    if (xml.hasAttribute("boardName")) currentBoard = xml.getStringAttribute("boardName");
}

void PedalProcessor::getStateInformation(juce::MemoryBlock& dest)
{
    auto xml = boardXml();
    xml->setAttribute("factory", currentFactory);
    copyXmlToBinary(*xml, dest);
}

void PedalProcessor::setStateInformation(const void* data, int size)
{
    auto xml = getXmlFromBinary(data, size);
    if (xml == nullptr || ! xml->hasTagName("OCRPEDALBOARD")) return;
    restoreBoard(*xml);
    currentFactory = xml->getIntAttribute("factory", -1);
    sendChangeMessage();
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PedalProcessor(); }
