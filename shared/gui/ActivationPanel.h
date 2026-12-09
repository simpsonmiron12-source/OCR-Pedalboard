#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "ocr_licensing/OCRLicensing.h"

namespace ocrui
{
// Overlay for the OCR Audio license: enter OCRA-XXXX-XXXX-XXXX, activate online once (unlocks every OCR plug-in
// on this computer), get a free key, or close and keep using the trial.
class ActivationPanel : public juce::Component
{
public:
    ActivationPanel(ocr::LicenseClient& client, juce::String productName, std::function<void()> onClose);
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseUp(const juce::MouseEvent&) override;
    void refresh();

private:
    juce::Rectangle<float> card() const;
    ocr::LicenseClient& lic;
    juce::String product;
    std::function<void()> close;
    juce::TextEditor keyBox;
    juce::TextButton activate { "ACTIVATE" }, getKey { "GET A FREE KEY" }, later { "CLOSE" }, remove { "REMOVE FROM THIS COMPUTER" };
    juce::String message;
    bool messageIsError = false, busy = false;
};
}
