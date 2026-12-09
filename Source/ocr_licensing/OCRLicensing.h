#pragma once

// =====================================================================================
//  OCR Audio licensing - drop-in module shared by every OCR Audio plugin.
//
//    * 30-day full trial from first launch. After that the plugin outputs silence.
//    * Customer gets ONE lifetime key (OCRA-XXXX-XXXX-XXXX) from the website's free download.
//      One online activation (your Base44 "activateLicense" function) locks it to this computer.
//    * The signed token unlocks EVERY OCR Audio plugin on this computer: it is saved in a shared
//      folder, so activating once in any plugin unlocks all of them.
//    * The token is checked offline (RSA-2048, PKCS#1 v1.5, SHA-256) every launch: it must be
//      signed by your key and name this computer. Copying it to another computer does nothing.
//
//  Use in a new plugin:
//      ocr::LicenseConfig cfg;  cfg.productId = "reverbman";  cfg.productName = "ReverbMan";
//      ocr::LicenseClient license { cfg };                      // server URL + key come from LicenseServerConfig.h
//      ...processBlock: if (license.shouldSilence()) buffer.clear();
//  Nothing to set up on the website for a new plugin - the same license works.
// =====================================================================================

#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <atomic>
#include <functional>
#include <memory>

namespace ocr
{
struct LicenseConfig
{
    juce::String productId   = "compman";        // must match the product id on the license server
    juce::String productName = "CompMan";
    juce::String activateUrl;                    // empty -> LicenseServerConfig.h (https://YOUR-APP.base44.app/functions/activateLicense)
    juce::String modulusHex, exponentHex;        // empty -> LicenseServerConfig.h
    juce::String websiteUrl;                     // "Get a free key" button; empty -> LicenseServerConfig.h -> your Base44 site
    int trialDays = 30;
    juce::File folder;                           // empty -> <AppData>/OCR Audio/<productName>   (trial clock)
    juce::File sharedFolder;                     // empty -> <AppData>/OCR Audio              (license shared by all plugins)
    juce::File backupFolder;                     // second copy of the trial clock; empty -> ~/.ocraudio
    bool useBuiltInServerConfig = true;          // tests set false and fill everything in
};

struct HttpResult
{
    int status = 0;            // 0 = couldn't connect
    juce::String body;
};

class LicenseClient : private juce::Timer
{
public:
    enum class State { DeveloperBuild, Trial, TrialExpired, Licensed };
    using Transport = std::function<HttpResult (const juce::String& url, const juce::String& jsonBody)>;

    struct ActivationResult
    {
        bool ok = false;
        juce::String error;      // server error code ("already_used", "invalid_key", "offline", ...)
        juce::String message;    // human-readable
    };

    explicit LicenseClient (LicenseConfig config);
    ~LicenseClient() override;

    State getState() const                { return state.load(); }
    bool shouldSilence() const            { return state.load() == State::TrialExpired; }   // audio thread safe
    int trialDaysLeft() const             { return daysLeft.load(); }
    juce::String getLicensedTo() const;
    juce::String getLicenseKey() const;
    juce::String describe() const;        // header badge text
    const LicenseConfig& getConfig() const { return cfg; }

    // Blocking activation (call off the message thread) / async version that calls back on the message thread.
    ActivationResult activate (const juce::String& licenseKey);
    void activateAsync (const juce::String& licenseKey, std::function<void (ActivationResult)> onDone);
    void removeFromThisComputer();        // forgets the local token (server binding stays - free it from the admin page)
    void refresh();

    void setTransport (Transport t)       { transport = std::move (t); }
    static juce::String machineId();      // 64 hex chars, stable per computer, same for all OCR plugins
    static juce::String machineName();
    static juce::String normaliseKey (const juce::String&);
    static bool looksLikeKey (const juce::String&);

    // Token check: returns the payload if the signature is valid, else an empty var.
    static juce::var verifyToken (const juce::String& token, const juce::String& modulusHex, const juce::String& exponentHex);

    void setStateForTesting (State s)     { state.store (s); }
    void setClockForTesting (std::function<juce::int64()> nowMs) { clock = std::move (nowMs); evaluate(); }

private:
    void timerCallback() override         { evaluate(); }
    void evaluate();
    bool loadSavedLicense();
    juce::File licenseFile() const;
    bool tokenFitsThisComputer (const juce::var& payload) const;
    juce::int64 trialStart (juce::int64 now);
    static HttpResult defaultTransport (const juce::String& url, const juce::String& json);

    LicenseConfig cfg;
    Transport transport;
    std::function<juce::int64()> clock;
    std::atomic<State> state { State::DeveloperBuild };
    std::atomic<int> daysLeft { 0 };
    mutable juce::CriticalSection lock;
    juce::String licensedTo, licenseKey;
    std::atomic<int> activationsInFlight { 0 };
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>> (true);
};
} // namespace ocr
