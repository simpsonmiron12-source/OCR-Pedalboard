# OCR Audio licensing

**One free lifetime license per person, for every OCR Audio plugin, on one computer. It's all run by your Base44 site.**

```
 Your Base44 site                                   Any OCR Audio plugin
 ────────────────                                   ────────────────────
 FREE DOWNLOAD ─► getFreeLicense                    30-day full trial, then SILENT
                  makes OCRA-XXXX-XXXX-XXXX
                  (one per email) + emails it
                                                    customer pastes key ─► Activate
                  activateLicense ◄──────────────── key + this computer's ID
                  1st computer: locks it, returns
                  a token signed with YOUR key ───► saved for ALL OCR plugins on this computer,
                  any other computer: refused        checked offline from then on
```

| Situation | What happens |
|---|---|
| Fresh install | 30 days, everything unlocked |
| Day 31, no license | Output fades to silence; a panel asks for the license |
| License entered | One online check, then unlocked forever, offline |
| Another OCR Audio plugin on the same computer | Already unlocked, no second activation |
| Same license on another computer | Refused: "already activated on another computer" |
| License file copied to another computer | Ignored, because the token names the computer it was made for |
| Someone makes their own keys | Useless: plugins accept only tokens signed by your private key |
| Customer gets a new computer | You clear `machine_id` in Base44 → Data → OcrLicense |

**Setup:** `OCR-Pedalboard-Builder.bat` → **LICENSE SETUP** does everything: key, Base44 kit and prompt, the plugin config file, and live tests. Step by step: [website/README-BASE44.md](website/README-BASE44.md).

**A new plugin:** copy `Source/ocr_licensing/` (with your header), then:
```cpp
ocr::LicenseConfig cfg;  cfg.productId = "reverbman";  cfg.productName = "ReverbMan";
ocr::LicenseClient license { cfg };
// processBlock:  if (license.shouldSilence()) buffer.clear();
```
Nothing changes on the website.

**Technical:**
- Token = `base64url(payload) . base64url(RSA-2048 PKCS#1 v1.5 SHA-256 signature)`.
- Payload = `{v:2, product:"*", key, machine, email, name, issued}`.
- Machine ID = salted SHA-256 of JUCE's `getUniqueDeviceID()`, the same for every OCR plugin on that computer.
- The license is stored at `<AppData>/OCR Audio/OCRAudio.license`.
- The trial clock is kept in two places per plugin.

**Limits:** no copy protection survives someone patching the plugin binary. This stops shared keys, copied license files and use past the trial without a license.

## One key for CompMan, OCR Pedalboard and every OCR Audio plugin

There are two different "keys". People mix them up, so here they are side by side:

| | **Customer key** `OCRA-XXXX-XXXX-XXXX` | **Signing key** (RSA-2048, yours only) |
|---|---|---|
| Who has it | Your customer, from the free-download email | You: private half in Base44 (`OCRA_PRIVATE_KEY`) + `%APPDATA%\OCR Audio\license-keys\OCR-Audio-license-keys-BACKUP.json` |
| What it does | Typed into a plugin once to activate | Signs activations (private half). Checks them inside every plugin (public half, in `Source/ocr_licensing/LicenseServerConfig.h`) |
| Same for every plugin? | Yes: one per person, `product:"*"` | **Must be.** A plugin only accepts activations signed by the key it was built with |

**So a CompMan customer key unlocks OCR Pedalboard if OCR Pedalboard is built with CompMan's signing key.** In the builder:

1. `OCR-Pedalboard-Builder.bat` → **LICENSE SETUP** → **USE MY COMPMAN KEY...**
2. Pick **CompMan's** `Source\ocr_licensing\LicenseServerConfig.h`, or your key backup `.json`. You can also copy either one's text and press the button, then cancel the file picker.
3. OCR Pedalboard's config file is rewritten with the same public key and activate URL. The status line shows the fingerprint, and it must match CompMan's.
4. **CHECK MY ACTIVATION** reads `%APPDATA%\OCR Audio\OCRAudio.license`, the activation CompMan saved, and tells you whether OCR Pedalboard will accept it (signature checked against OCR Pedalboard's key).
5. Build **RELEASE**. On a computer that already activated CompMan, OCR Pedalboard opens unlocked: no trial, no second activation.

What happens inside, in order:
- The customer types `OCRA-...` into any OCR plugin. The plugin sends the key plus the machine ID (`SHA256("OCRAudio|machine|" + device ID)`, the same in every OCR plugin) to `activateLicense`.
- Base44 locks the key to that machine and returns a token: `{v:2, product:"*", key, machine, email, name, issued}` signed with `OCRA_PRIVATE_KEY`.
- The plugin saves it to `%APPDATA%\OCR Audio\OCRAudio.license` (Mac: `~/Library/OCR Audio/OCRAudio.license`). The file is shared, not per-plugin.
- Every OCR plugin then checks the same file offline when it opens. It must be signed by the plugin's built-in public key, have product `*` or the plugin's own ID, and carry this computer's machine ID. If all three pass, the plugin is unlocked.
- Trials are per plugin (`fetcomp`, `parametriceq`, `compman` ... each get 30 days). An activation skips them all.

**Notes:**
- The CompMan zip you sent still has the empty placeholder config, so it is a developer build. Build CompMan once with the real key (its own LICENSE SETUP → APPLY) and OCR Pedalboard with the same key.
- **Never make a new key** once customers have keys. Every activation already issued would stop working in plugins built with the new key.
- DEV builds (`FX_DEVELOPER_BUILD=ON`, **Build DEV**) skip all of this and are free forever, whatever key is in the file.

## License key in the installers (OCR Pedalboard)

Every OCR Pedalboard installer (the master bundle and each single plug-in) has a license step:

- **Windows:** a page after the component list asks for the key. Leave it empty and click **Next** to skip. The key is checked
  online right away; if it fails you can fix it or clear it and skip. Silent installs: `Setup.exe /VERYSILENT /KEY=OCRA-XXXX-XXXX-XXXX`.
- **macOS:** at the end of the install a dialog asks for the key, with **Skip**. Command-line installs (`installer -pkg`) never prompt.
- The page/dialog doesn't appear if the computer is already activated (e.g. by CompMan) or if the build is a DEV build.

Both run **OCRActivate**, a small tool built from the same `Source/ocr_licensing` code as the plug-ins. It runs as the
logged-in user, so the activation lands in that user's `OCR Audio/OCRAudio.license`, exactly where every OCR plug-in looks.
