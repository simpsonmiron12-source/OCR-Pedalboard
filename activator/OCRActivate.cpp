// OCR Audio activator - used by the installers so the customer can type their license key during setup.
// It runs the exact same licensing code as the plug-ins (Source/ocr_licensing), so the activation it saves
// (<AppData>/OCR Audio/OCRAudio.license) is the one every OCR Audio plug-in checks.
//
//   OCRActivate --check                 exit 0 = this computer is already activated
//                                       exit 2 = licensing is off in this build (DEV / no key) -> skip the key page
//                                       exit 1 = not activated yet
//   OCRActivate --key OCRA-XXXX-XXXX-XXXX [--out result.txt]
//                                       exit 0 = activated, 1 = failed. A one-line message goes to stdout and --out.
//   OCRActivate                         (double-clicked, no arguments) interactive: asks for the key in the window
//                                       and waits for Enter before closing.
#include <iostream>
#include <string>
#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include "ocr_licensing/OCRLicensing.h"

static ocr::LicenseConfig config()
{
    ocr::LicenseConfig cfg;
    cfg.productId = "ocrfx-installer";
    cfg.productName = "OCR Pedalboard Installer";
    // keep the installer's own trial clock out of the customer's folders
    cfg.folder = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("ocrfx-installer");
    cfg.backupFolder = cfg.folder;
    return cfg;
}

static int finish(const juce::String& message, int code, const juce::File& out)
{
    std::printf("%s\n", message.toRawUTF8());
    if (out != juce::File()) out.replaceWithText(message);
    return code;
}

static void waitForEnter()
{
    std::printf("\nPress Enter to close this window...");
    std::fflush(stdout);
    std::string dummy;
    std::getline(std::cin, dummy);
}

static int interactive(ocr::LicenseClient& lic, ocr::LicenseClient::State state)
{
    std::printf("==============================================\n");
    std::printf("   OCR AUDIO  -  OCR Pedalboard license activation\n");
    std::printf("==============================================\n\n");

    if (state == ocr::LicenseClient::State::DeveloperBuild)
    {
        std::printf("This is a DEV build: licensing is switched off, so every plug-in\n"
                    "already runs unlocked. There is nothing to activate.\n");
        waitForEnter();
        return 0;
    }
    if (state == ocr::LicenseClient::State::Licensed)
        std::printf("This computer is already activated (licensed to %s).\n"
                    "You can enter a different key below, or just press Enter to close.\n\n",
                    lic.getLicensedTo().toRawUTF8());

    for (int attempt = 0; attempt < 3; ++attempt)
    {
        std::printf("Enter your license key (OCRA-XXXX-XXXX-XXXX), or press Enter to quit:\n> ");
        std::fflush(stdout);
        std::string line;
        if (! std::getline(std::cin, line)) return 1;
        const auto key = juce::String::fromUTF8(line.c_str()).trim();
        if (key.isEmpty()) return state == ocr::LicenseClient::State::Licensed ? 0 : 1;

        std::printf("\nActivating...\n");
        std::fflush(stdout);
        const auto r = lic.activate(key);
        if (r.ok)
        {
            std::printf("\nActivated - every OCR Audio plug-in on this computer is unlocked.\n"
                        "Restart your DAW (or re-open the plug-ins) to pick it up.\n");
            waitForEnter();
            return 0;
        }
        std::printf("\n%s\n\n", (r.message.isNotEmpty() ? r.message : juce::String("Activation failed.")).toRawUTF8());
    }
    waitForEnter();
    return 1;
}

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;   // network + message manager for the HTTP request
    juce::StringArray args;
    for (int i = 1; i < argc; ++i) args.add(juce::String::fromUTF8(argv[i]));

    juce::File out;
    if (const int i = args.indexOf("--out"); i >= 0 && i + 1 < args.size()) out = juce::File(args[i + 1]);

    ocr::LicenseClient lic(config());
    const auto state = lic.getState();

    if (args.contains("--check"))
    {
        if (state == ocr::LicenseClient::State::DeveloperBuild) return finish("developer build - licensing off", 2, out);
        if (state == ocr::LicenseClient::State::Licensed) return finish("activated - licensed to " + lic.getLicensedTo(), 0, out);
        return finish("not activated", 1, out);
    }

    if (args.isEmpty()) return interactive(lic, state);

    const int k = args.indexOf("--key");
    if (k < 0 || k + 1 >= args.size())
        return finish("usage: OCRActivate --check | --key OCRA-XXXX-XXXX-XXXX [--out file]", 1, out);
    if (state == ocr::LicenseClient::State::DeveloperBuild)
        return finish("This build has licensing switched off - nothing to activate.", 0, out);

    const auto r = lic.activate(args[k + 1]);
    if (r.ok) return finish("Activated - every OCR Audio plug-in on this computer is unlocked.", 0, out);
    return finish(r.message.isNotEmpty() ? r.message : "Activation failed.", 1, out);
}
