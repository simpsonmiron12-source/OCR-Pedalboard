# OCR Audio licenses on Base44 — set up once, works for every plugin

Your Base44 site **is** the license system. No other server, no Kali, nothing to keep running.

- FREE DOWNLOAD on your site → the visitor gets **one lifetime license**: `OCRA-XXXX-XXXX-XXXX` (shown on screen and emailed).
- Same email again → the same license (one per person).
- The **first computer** that activates it owns it forever. On any other computer it's refused.
- That one license unlocks **every OCR Audio plugin** — CompMan, OCR Pedalboard and anything you make later. Activate once, and every OCR plugin on that computer is unlocked.
- Plugins only accept licenses signed with **your** private key, which never leaves your Base44 secrets. Nobody else can make keys your plugins accept.

## Setup: everything is in the Builder (about 10 minutes)

Double-click **`OCR-Pedalboard-Builder.bat`** → **LICENSE SETUP** (bottom left). Work from top to bottom:

| # | In LICENSE SETUP | What it does |
|---|---|---|
| 1 | Fill in your **Base44 app address** (`https://your-app.base44.app`), plugin name, download links | Saved for next time |
| 2 | **MAKE MY KEY**, then **SAVE A BACKUP COPY** | Your private signing key (kept in `%APPDATA%\OCR Audio\license-keys`) |
| 3 | **MAKE BASE44 KIT (.zip)** or **COPY BASE44 AI PROMPT** | Everything for Base44, already filled in with your links |
| 4 | In Base44's AI chat, paste the prompt (`1 - PASTE INTO BASE44 AI CHAT.txt`) | Creates the license table, both functions and the FREE DOWNLOAD section |
| 5 | **COPY SECRET FOR BASE44**, then in Base44 → Secrets add **`OCRA_PRIVATE_KEY`** and paste | Lets Base44 sign licenses |
| 6 | **APPLY TO COMPMAN** | Writes the plugin's `LicenseServerConfig.h` (Base44 address + public key) |
| 7 | **TEST BASE44**, then **FULL TEST** | Checks the functions are live, the secret is set, and Base44 signs with *your* key |
| 8 | Close the window → **BUILD EVERYTHING** | The badge now shows *TRIAL - 30 DAYS LEFT* |

The kit zip (in `dist\`) contains:
- `1 - PASTE INTO BASE44 AI CHAT.txt`: the complete prompt, with both functions' code and your links.
- `2 - ADD THE SECRET.txt`
- `3 - free-download-widget.html`: a drag-and-drop **Embed / HTML** block, already pointed at your site.
- `base44/`: the table and the functions, for the Base44 CLI.
- `OCR-License-Keys.html`: the browser version of the key maker.
- `README.txt`

The secret is never put in the kit, so the kit is safe to upload.

**No Builder (e.g. on a Mac)?** Use `OCR-License-Keys.html` for the key and `BASE44-PROMPT.txt` for the prompt, and fill the links in by hand.

## Managing licenses (Base44 → Data → OcrLicense)
| To do this | Do this |
|---|---|
| Customer got a new computer | Clear their `machine_id` → they activate on the new one |
| Disable a leaked or abused key | Set `revoked` = true |
| See who has a license | It's all in the table: email, name, computer, last plugin |
| Give someone a key by hand | Use your own download form with their email |

## Your next plugin
Copy `Source/ocr_licensing/` (with **your** `LicenseServerConfig.h`) into it and set `productId`/`productName`. Nothing changes on the website: existing customers' licenses already work.

New computer or lost files? Builder → LICENSE SETUP → **LOAD BACKUP...** → **APPLY TO COMPMAN**. **Don't** press MAKE MY KEY again after you've released a plugin: plugins built with the old key won't accept licenses signed with a new one.

## Troubleshooting
| Message | Fix |
|---|---|
| "The OCR Audio license system isn't set up yet" | Secret `OCRA_PRIVATE_KEY` missing or misnamed |
| "That license key doesn't exist" | Typo, or the key was made on a different Base44 app |
| "The license server's reply couldn't be verified" | The plugin was built with a different `LicenseServerConfig.h` than the key in Base44. Rebuild with the header made from the same backup. |
| Widget: "Couldn't reach the license system" | Wrong `endpoint` in the widget, or the function isn't published |
| No email | The key still shows on screen. Check spam. Base44 email limits depend on your plan. |
