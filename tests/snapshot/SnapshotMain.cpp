// Renders the Pedalboard front panel to PNG without a host (UI review in CI / locally).
//   Pedalboard_Snapshot out.png [--board=N] [--select=SLOT] [--tuner]
#include "PedalProcessor.h"
#include "PedalEditor.h"

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    PedalProcessor proc;
    int board = 3;
    for (int a = 1; a < argc; ++a)
        if (juce::String(argv[a]).startsWith("--board=")) board = juce::String(argv[a]).fromFirstOccurrenceOf("=", false, false).getIntValue();
    proc.loadFactoryBoard(board);
    for (int a = 1; a < argc; ++a) if (juce::String(argv[a]) == "--tuner") proc.setTuner(true);
    proc.prepareToPlay(48000.0, 512);
    std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
    juce::AudioBuffer<float> buf(2, 512);
    juce::MidiBuffer midi;
    juce::Random rnd(7);
    double ph = 0.0;
    // a plucked A string so the meters and the tuner show life
    for (int b = 0; b < 240; ++b)
    {
        for (int i = 0; i < 512; ++i, ph += 1.0)
        {
            const double t = std::fmod(ph / 48000.0, 1.0);
            double v = 0.0;
            for (int h = 1; h <= 8; ++h) v += std::sin(ph / 48000.0 * 2.0 * juce::MathConstants<double>::pi * 110.0 * h) / (h * 1.3);
            const float x = (float) (0.4 * v * std::exp(-t * 2.5)) + 0.002f * (rnd.nextFloat() * 2.0f - 1.0f);
            buf.setSample(0, i, x);
            buf.setSample(1, i, x);
        }
        proc.processBlock(buf, midi);
        if (b % 4 == 0) juce::MessageManager::getInstance()->runDispatchLoopUntil(30);
    }
    ed->setSize(PedalEditor::kBaseW, PedalEditor::kBaseH);
    if (auto* pe = dynamic_cast<PedalEditor*>(ed.get()))
        for (int a = 1; a < argc; ++a)
            if (juce::String(argv[a]).startsWith("--select=")) pe->selectSlot(juce::String(argv[a]).fromFirstOccurrenceOf("=", false, false).getIntValue());
    juce::MessageManager::getInstance()->runDispatchLoopUntil(400);
    auto img = ed->createComponentSnapshot(ed->getLocalBounds(), true, 1.0f);
    juce::File out(juce::File::getCurrentWorkingDirectory().getChildFile(argc > 1 ? argv[1] : "snapshot.png"));
    out.deleteFile();
    juce::FileOutputStream os(out);
    juce::PNGImageFormat().writeImageToStream(img, os);
    std::printf("wrote %s (%dx%d)\n", out.getFullPathName().toRawUTF8(), ed->getWidth(), ed->getHeight());
    ed.reset();
    return 0;
}
