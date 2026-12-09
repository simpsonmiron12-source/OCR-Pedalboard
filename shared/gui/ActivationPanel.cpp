#include "ActivationPanel.h"
#include "HardwareLookAndFeel.h"
#include "Neon.h"
#include "Theme.h"

namespace ocrui
{
using namespace juce;

ActivationPanel::ActivationPanel(ocr::LicenseClient& c, String name, std::function<void()> onClose)
    : lic(c), product(std::move(name)), close(std::move(onClose))
{
    keyBox.setFont(theme::font(20.0f, theme::Weight::Bold));
    keyBox.setJustification(Justification::centred);
    keyBox.setTextToShowWhenEmpty("OCRA-XXXX-XXXX-XXXX", theme::silkDim.withAlpha(0.5f));
    keyBox.setInputRestrictions(24, "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz-");
    keyBox.onReturnKey = [this] { activate.triggerClick(); };
    addAndMakeVisible(keyBox);

    for (auto* b : { &activate, &getKey, &later, &remove }) addAndMakeVisible(b);
    activate.setClickingTogglesState(false);
    activate.setToggleState(true, dontSendNotification);   // lit keycap

    activate.onClick = [this] {
        if (busy) return;
        const auto key = ocr::LicenseClient::normaliseKey(keyBox.getText());
        if (! ocr::LicenseClient::looksLikeKey(key))
        {
            message = "License keys look like OCRA-XXXX-XXXX-XXXX.";
            messageIsError = true;
            repaint();
            return;
        }
        busy = true;
        message = "Activating...";
        messageIsError = false;
        repaint();
        SafePointer<ActivationPanel> safe(this);
        lic.activateAsync(key, [safe](ocr::LicenseClient::ActivationResult r) {
            if (safe == nullptr) return;
            safe->busy = false;
            safe->message = r.ok ? "Activated. Every OCR Audio plug-in on this computer is now unlocked." : r.message;
            safe->messageIsError = ! r.ok;
            safe->refresh();
        });
    };
    getKey.onClick = [this] {
        const auto url = lic.getConfig().websiteUrl;
        if (url.isNotEmpty()) URL(url).launchInDefaultBrowser();
        else { message = "Visit the OCR Audio website to get your free key."; messageIsError = false; repaint(); }
    };
    later.onClick = [this] { if (close) close(); };
    remove.onClick = [this] {
        lic.removeFromThisComputer();
        message = "License removed from this computer.";
        messageIsError = false;
        refresh();
    };
    refresh();
}

void ActivationPanel::refresh()
{
    const auto st = lic.getState();
    const bool licensed = st == ocr::LicenseClient::State::Licensed;
    const bool needsKey = st == ocr::LicenseClient::State::Trial || st == ocr::LicenseClient::State::TrialExpired;
    keyBox.setVisible(needsKey);
    activate.setVisible(needsKey);
    getKey.setVisible(needsKey);
    remove.setVisible(licensed);
    later.setButtonText(st == ocr::LicenseClient::State::TrialExpired ? "CLOSE" : (needsKey ? "LATER" : "DONE"));
    resized();
    repaint();
}

Rectangle<float> ActivationPanel::card() const
{
    return Rectangle<float>(jmin(560.0f, (float) getWidth() - 40.0f), 300.0f).withCentre(getLocalBounds().toFloat().getCentre());
}

void ActivationPanel::resized()
{
    const auto c = card().toNearestInt();
    keyBox.setBounds(c.getX() + 40, c.getY() + 132, c.getWidth() - 80, 40);
    const int bw = (c.getWidth() - 100) / 3;
    activate.setBounds(c.getX() + 40, c.getBottom() - 64, bw, 34);
    getKey.setBounds(activate.getRight() + 10, c.getBottom() - 64, bw, 34);
    later.setBounds(getKey.getRight() + 10, c.getBottom() - 64, bw, 34);
    remove.setBounds(c.getX() + 40, c.getBottom() - 64, bw * 2 + 10, 34);
}

void ActivationPanel::mouseUp(const MouseEvent& e)
{
    if (! card().contains(e.position) && lic.getState() != ocr::LicenseClient::State::TrialExpired && close)
        close();
}

void ActivationPanel::paint(Graphics& g)
{
    g.fillAll(Colours::black.withAlpha(0.72f));
    const auto c = card();
    HardwareLookAndFeel::drawPanel(g, c, "OCR AUDIO LICENSE");
    auto r = c.reduced(40.0f, 0.0f).withTrimmedTop(42.0f);

    const auto st = lic.getState();
    String head, body;
    switch (st)
    {
        case ocr::LicenseClient::State::Licensed:
            head = "LICENSED";
            body = "Licensed to " + lic.getLicensedTo() + "\nKey " + lic.getLicenseKey() + "\nEvery OCR Audio plug-in on this computer is unlocked.";
            break;
        case ocr::LicenseClient::State::Trial:
            head = "FREE TRIAL - " + String(lic.trialDaysLeft()) + " DAYS LEFT";
            body = "Enter your OCR Audio license key to unlock " + product + " for good.\nOne key unlocks every OCR Audio plug-in on this computer.";
            break;
        case ocr::LicenseClient::State::TrialExpired:
            head = "TRIAL ENDED - ACTIVATE TO CONTINUE";
            body = product + " is silent until it's activated.\nEnter your OCR Audio license key (free from the OCR Audio website).";
            break;
        case ocr::LicenseClient::State::DeveloperBuild:
            head = "DEVELOPER BUILD";
            body = "This build is unlocked - licensing is off (Build DEV, or LICENSE SETUP not applied yet).";
            break;
    }
    neon::glowText(g, head, r.removeFromTop(30.0f), theme::font(22.0f, theme::Weight::Black), theme::accent, Justification::centredLeft, 6.0f, 0.9f);
    g.setColour(theme::silk);
    g.setFont(theme::font(14.0f, theme::Weight::Medium));
    g.drawFittedText(body, r.removeFromTop(56.0f).toNearestInt(), Justification::topLeft, 3);

    if (message.isNotEmpty())
    {
        g.setColour(messageIsError ? Colour(0xffff7a7a) : theme::green);
        g.setFont(theme::font(13.0f, theme::Weight::SemiBold));
        g.drawFittedText(message, Rectangle<float>(c.getX() + 40.0f, c.getBottom() - 112.0f, c.getWidth() - 80.0f, 36.0f).toNearestInt(),
                         Justification::centred, 2);
    }
}
}
