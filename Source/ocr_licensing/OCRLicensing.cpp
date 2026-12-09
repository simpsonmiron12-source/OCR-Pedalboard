#include "OCRLicensing.h"
#include "LicenseServerConfig.h"
#include <juce_cryptography/juce_cryptography.h>

namespace ocr
{
namespace
{
    constexpr juce::int64 dayMs = 86400000LL;

    juce::MemoryBlock b64urlDecode (juce::String s)
    {
        s = s.trim().replace ("-", "+").replace ("_", "/");
        while (s.length() % 4 != 0) s << "=";
        juce::MemoryOutputStream out;
        if (! juce::Base64::convertFromBase64 (out, s)) return {};
        return out.getMemoryBlock();
    }

    juce::BigInteger fromBigEndian (const juce::MemoryBlock& be)
    {
        juce::MemoryBlock le (be.getSize());
        for (size_t i = 0; i < be.getSize(); ++i) le[i] = be[be.getSize() - 1 - i];
        juce::BigInteger b; b.loadFromMemoryBlock (le);
        return b;
    }

    juce::MemoryBlock toBigEndian (const juce::BigInteger& b, size_t k)
    {
        const auto le = b.toMemoryBlock();
        juce::MemoryBlock be (k, true);
        for (size_t i = 0; i < k && i < le.getSize(); ++i) be[k - 1 - i] = le[i];
        return be;
    }

    // Trial clock value with a checksum, so hand edits are detected (and treated as "trial over")
    juce::String encodeTime (juce::int64 t, const juce::String& product)
    {
        const auto salt = (juce::uint64) product.hashCode64();
        const auto mixed = (juce::uint64) t ^ 0x5C0FFEE0C0A0D10ull ^ salt;
        return juce::String::toHexString ((juce::int64) mixed) + ":" + juce::String::toHexString ((int) ((mixed ^ salt) % 9973));
    }

    juce::int64 decodeTime (const juce::String& s, const juce::String& product)
    {
        const auto salt = (juce::uint64) product.hashCode64();
        const auto mixed = (juce::uint64) s.upToFirstOccurrenceOf (":", false, false).getHexValue64();
        if (! s.containsChar (':') || s.fromFirstOccurrenceOf (":", false, false).getHexValue32() != (int) ((mixed ^ salt) % 9973))
            return -1;
        return (juce::int64) (mixed ^ 0x5C0FFEE0C0A0D10ull ^ salt);
    }

    juce::String friendlyMessage (const juce::String& code, int status)
    {
        if (code == "offline")      return "Couldn't reach the OCR Audio license server. Check your internet connection and try again.";
        if (code == "invalid_key")  return "That license key doesn't exist. Check it and try again.";
        if (code == "already_used") return "This license is already activated on another computer. Each license works on one computer only.";
        if (code == "not_configured") return "The OCR Audio license system isn't set up yet. Please contact OCR Audio support.";
        if (code == "revoked")      return "This license has been disabled. Contact OCR Audio support.";
        if (code == "rate_limited") return "Too many attempts - please wait an hour and try again.";
        if (code == "bad_key")      return "License keys look like OCRA-XXXX-XXXX-XXXX.";
        return "Activation failed (" + (code.isNotEmpty() ? code : juce::String (status)) + "). Please try again or contact OCR Audio support.";
    }
}

// ------------------------------------------------------------------------------------------------ setup

LicenseClient::LicenseClient (LicenseConfig c) : cfg (std::move (c))
{
    if (cfg.useBuiltInServerConfig)
    {
        if (cfg.activateUrl.isEmpty()) cfg.activateUrl = OCRLicenseServer::activateUrl;
        if (cfg.websiteUrl.isEmpty())  cfg.websiteUrl  = OCRLicenseServer::websiteUrl;
        if (cfg.modulusHex.isEmpty())  cfg.modulusHex  = OCRLicenseServer::publicKeyModulusHex;
        if (cfg.exponentHex.isEmpty()) cfg.exponentHex = OCRLicenseServer::publicKeyExponentHex;
    }
    if (cfg.folder == juce::File())
        cfg.folder = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                         .getChildFile ("OCR Audio").getChildFile (cfg.productName);
    if (cfg.websiteUrl.isEmpty() && cfg.activateUrl.contains ("/functions/"))      // default: the Base44 site itself
        cfg.websiteUrl = cfg.activateUrl.upToFirstOccurrenceOf ("/functions/", false, false);
    if (cfg.sharedFolder == juce::File())
        cfg.sharedFolder = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("OCR Audio");
    if (cfg.backupFolder == juce::File())
        cfg.backupFolder = juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile (".ocraudio");

    transport = defaultTransport;
    clock = [] { return juce::Time::currentTimeMillis(); };
    evaluate();

    // Re-check every 10 minutes so a session that crosses the trial end is caught
    if (juce::MessageManager::getInstanceWithoutCreating() != nullptr)
        startTimer (10 * 60 * 1000);
}

LicenseClient::~LicenseClient()
{
    alive->store (false);
    stopTimer();
    for (int i = 0; i < 1500 && activationsInFlight.load() > 0; ++i)   // an activation is talking to the server: let it finish
        juce::Thread::sleep (20);
}

// ------------------------------------------------------------------------------------------------ identity

juce::String LicenseClient::machineId()
{
    auto raw = juce::SystemStats::getUniqueDeviceID();
    if (raw.isEmpty())
        raw = juce::SystemStats::getMachineIdentifiers (juce::SystemStats::MachineIdFlags::uniqueId
                                                        | juce::SystemStats::MachineIdFlags::fileSystemId).joinIntoString ("|");
    if (raw.isEmpty())
        raw = juce::SystemStats::getComputerName() + "|" + juce::SystemStats::getLogonName();
    const auto salted = "OCRAudio|machine|" + raw;
    return juce::SHA256 (salted.toRawUTF8(), salted.getNumBytesAsUTF8()).toHexString();
}

juce::String LicenseClient::machineName()
{
    return juce::SystemStats::getComputerName().substring (0, 60);
}

juce::String LicenseClient::normaliseKey (const juce::String& k)
{
    return k.trim().toUpperCase().removeCharacters (" \t\r\n");
}

bool LicenseClient::looksLikeKey (const juce::String& k)
{
    const auto key = normaliseKey (k);
    if (key.length() != 19 || ! key.startsWith ("OCRA-")) return false;     // OCRA-XXXX-XXXX-XXXX
    for (int i = 5; i < 19; ++i)
    {
        const auto ch = key[i];
        if ((i - 5) % 5 == 4) { if (ch != '-') return false; }
        else if (! juce::CharacterFunctions::isLetterOrDigit (ch)) return false;
    }
    return true;
}

// ------------------------------------------------------------------------------------------------ token

juce::var LicenseClient::verifyToken (const juce::String& token, const juce::String& modulusHex, const juce::String& exponentHex)
{
    if (modulusHex.isEmpty() || ! token.containsChar ('.')) return {};
    const auto body = token.upToFirstOccurrenceOf (".", false, false);
    const auto sigBytes = b64urlDecode (token.fromFirstOccurrenceOf (".", false, false));

    juce::BigInteger n, e;
    n.parseString (modulusHex, 16);
    e.parseString (exponentHex, 16);
    const size_t k = (size_t) (n.getHighestBit() + 8) / 8;
    if (sigBytes.getSize() != k || k < 64) return {};

    auto s = fromBigEndian (sigBytes);
    if (s.compareAbsolute (n) >= 0) return {};
    s.exponentModulo (e, n);

    const auto hash = juce::SHA256 (body.toRawUTF8(), body.getNumBytesAsUTF8()).getRawData();
    static const juce::uint8 digestInfo[] = { 0x30, 0x31, 0x30, 0x0d, 0x06, 0x09, 0x60, 0x86, 0x48, 0x01, 0x65,
                                              0x03, 0x04, 0x02, 0x01, 0x05, 0x00, 0x04, 0x20 };
    const size_t tLen = sizeof (digestInfo) + hash.getSize();
    juce::MemoryBlock em (k, true);
    em[0] = 0x00; em[1] = 0x01;
    for (size_t i = 2; i < k - tLen - 1; ++i) em[i] = (char) 0xff;
    em[k - tLen - 1] = 0x00;
    em.copyFrom (digestInfo, (int) (k - tLen), sizeof (digestInfo));
    em.copyFrom (hash.getData(), (int) (k - hash.getSize()), hash.getSize());
    if (toBigEndian (s, k) != em) return {};

    const auto json = b64urlDecode (body);
    return juce::JSON::parse (juce::String::fromUTF8 ((const char*) json.getData(), (int) json.getSize()));
}

// ------------------------------------------------------------------------------------------------ state

juce::File LicenseClient::licenseFile() const
{
    return cfg.sharedFolder.getChildFile ("OCRAudio.license");
}

bool LicenseClient::tokenFitsThisComputer (const juce::var& payload) const
{
    if (! payload.isObject()) return false;
    const auto product = payload["product"].toString();
    if (product != "*" && product != cfg.productId) return false;          // "*" = every OCR Audio plugin
    return payload["machine"].toString() == machineId();                   // copied from another computer -> no
}

bool LicenseClient::loadSavedLicense()
{
    auto xml = juce::parseXML (licenseFile());
    if (xml == nullptr) return false;
    const auto payload = verifyToken (xml->getStringAttribute ("token"), cfg.modulusHex, cfg.exponentHex);
    if (! tokenFitsThisComputer (payload)) return false;

    const juce::ScopedLock sl (lock);
    licenseKey = payload["key"].toString();
    licensedTo = payload["name"].toString().isNotEmpty() ? payload["name"].toString() : payload["email"].toString();
    return true;
}

juce::int64 LicenseClient::trialStart (juce::int64 now)
{
    // The first-run time is kept in two places; the earliest valid one wins. A tampered value ends the trial.
    const juce::File files[] = { cfg.folder.getChildFile ("." + cfg.productId + "_trial"),
                                 cfg.backupFolder.getChildFile (cfg.productId + ".t") };
    juce::int64 start = now;
    bool tampered = false, anyFound = false;
    for (auto& f : files)
        if (f.existsAsFile())
        {
            anyFound = true;
            const auto t = decodeTime (f.loadFileAsString().trim(), cfg.productId);
            if (t < 0) tampered = true;
            else start = std::min (start, t);
        }
    for (auto& f : files)
        if (! f.existsAsFile())
        {
            f.getParentDirectory().createDirectory();
            f.replaceWithText (encodeTime (anyFound ? start : now, cfg.productId));
        }
    if (tampered || start > now + dayMs) return 0;       // edited, or the clock was set back: trial over
    return start;
}

void LicenseClient::evaluate()
{
   #if OCR_FORCE_DEVELOPER_BUILD
    // Developer build (OCR Pedalboard Builder > "Build DEV"): always unlocked, no trial, free forever.
    state.store (State::DeveloperBuild);
    return;
   #endif
    if (cfg.modulusHex.isEmpty()) { state.store (State::DeveloperBuild); return; }
    if (loadSavedLicense())       { state.store (State::Licensed); return; }
    {
        const juce::ScopedLock sl (lock);
        licensedTo.clear(); licenseKey.clear();
    }
    const auto now = clock();
    const auto used = (now - trialStart (now)) / dayMs;
    daysLeft.store ((int) std::max<juce::int64> (0, cfg.trialDays - used));
    state.store (used < cfg.trialDays ? State::Trial : State::TrialExpired);
}

void LicenseClient::refresh() { evaluate(); }

juce::String LicenseClient::getLicensedTo() const { const juce::ScopedLock sl (lock); return licensedTo; }
juce::String LicenseClient::getLicenseKey() const { const juce::ScopedLock sl (lock); return licenseKey; }

juce::String LicenseClient::describe() const
{
    switch (state.load())
    {
        case State::DeveloperBuild: return "DEVELOPER BUILD";
        case State::Trial:          { const int d = daysLeft.load(); return "TRIAL - " + juce::String (d) + (d == 1 ? " DAY LEFT" : " DAYS LEFT"); }
        case State::TrialExpired:   return "TRIAL ENDED - ACTIVATE";
        case State::Licensed:       { const auto n = getLicensedTo(); return "LICENSED" + (n.isNotEmpty() ? " - " + n.toUpperCase().substring (0, 18) : juce::String()); }
    }
    return {};
}

// ------------------------------------------------------------------------------------------------ activation

HttpResult LicenseClient::defaultTransport (const juce::String& url, const juce::String& json)
{
    juce::WebInputStream stream (juce::URL (url).withPOSTData (json), true);
    stream.withExtraHeaders ("Content-Type: application/json\r\nUser-Agent: OCRAudio-Plugin/1.0")
          .withConnectionTimeout (20000);
    stream.connect (nullptr);
    HttpResult r;
    r.status = stream.getStatusCode();
    if (r.status != 0) r.body = stream.readEntireStreamAsString();
    return r;
}

LicenseClient::ActivationResult LicenseClient::activate (const juce::String& rawKey)
{
    ActivationResult res;
    const auto key = normaliseKey (rawKey);
    if (! looksLikeKey (key)) { res.error = "bad_key"; res.message = friendlyMessage (res.error, 0); return res; }
    if (cfg.activateUrl.isEmpty()) { res.error = "no_server"; res.message = "This build has no license server configured."; return res; }

    juce::DynamicObject::Ptr req = new juce::DynamicObject();
    req->setProperty ("license_key", key);
    req->setProperty ("product", cfg.productId);
    req->setProperty ("machine_id", machineId());
    req->setProperty ("machine_name", machineName());
    const auto http = transport (cfg.activateUrl,
                                 juce::JSON::toString (juce::var (req.get()), true));

    if (http.status == 0) { res.error = "offline"; res.message = friendlyMessage (res.error, 0); return res; }
    const auto reply = juce::JSON::parse (http.body);
    if (http.status != 200 || ! (bool) reply["ok"])
    {
        res.error = reply["error"].toString();
        res.message = res.error.isNotEmpty() ? friendlyMessage (res.error, http.status) : friendlyMessage ({}, http.status);
        return res;
    }

    const auto token = reply["token"].toString();
    const auto payload = verifyToken (token, cfg.modulusHex, cfg.exponentHex);
    if (! tokenFitsThisComputer (payload))
    {
        res.error = "bad_token";
        res.message = "The license server's reply couldn't be verified. Make sure this plugin build matches your license server.";
        return res;
    }

    cfg.sharedFolder.createDirectory();
    juce::XmlElement xml ("OCRAudioLicense");
    xml.setAttribute ("key", key);
    xml.setAttribute ("activatedBy", cfg.productId);
    xml.setAttribute ("token", token);
    xml.writeTo (licenseFile());
    evaluate();
    res.ok = state.load() == State::Licensed;
    if (! res.ok) { res.error = "save_failed"; res.message = "Activated, but the license file couldn't be saved in " + cfg.sharedFolder.getFullPathName(); }
    return res;
}

void LicenseClient::activateAsync (const juce::String& key, std::function<void (ActivationResult)> onDone)
{
    auto flag = alive;
    ++activationsInFlight;
    juce::Thread::launch ([this, flag, key, onDone = std::move (onDone)]
    {
        auto r = activate (key);
        --activationsInFlight;
        juce::MessageManager::callAsync ([flag, r, onDone] { if (flag->load() && onDone) onDone (r); });
    });
}

void LicenseClient::removeFromThisComputer()
{
    licenseFile().deleteFile();
    evaluate();
}
} // namespace ocr
