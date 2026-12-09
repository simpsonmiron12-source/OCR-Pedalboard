# OCR Pedalboard

A guitar pedalboard plug-in by OCR Audio (JUCE 9, C++17): VST3 plus a standalone app, for Windows x64 and macOS
universal (Apple Silicon + Intel). OCR hardware look, OCR Audio license (30-day trial, the same OCRA key as CompMan
and every OCR plug-in), its own installers with the license-key page, and its own builder.


A guitar pedalboard: **30 pedals** on a 12-slot drag-and-drop board, drawn as real stompboxes (die-cast enclosures
with sparkle / hammertone / brushed finishes, knobs, toggle switches, LEDs, footswitches, a wah treadle and an amp
head), connected by patch cables in signal order. Turn the knobs and stomp the footswitches right on the pedals; the
selected pedal's full OCR control panel sits underneath.

* **15 models of real pedals**, each built from the original circuit (gain staging, clipping element, filter corners
  from the original part values, pot tapers): Ibanez TS808 Tube Screamer, Klon Centaur, ProCo RAT, Boss DS-1, Boss
  BD-2, Dallas Arbiter Fuzz Face, Electro-Harmonix Big Muff Pi (Ram's Head), MXR Dyna Comp, Boss CE-2, MXR Phase 90,
  Electro-Harmonix Electric Mistress, Shin-ei Uni-Vibe, Boss DM-2, Roland RE-201 Space Echo, Dunlop Cry Baby. Knobs
  read 0-10 like the hardware; a few carry a well-known mod (Fuzz Face guitar-volume cleanup and bias, Phase 90
  script/block, Dyna Comp blend, CE-2 stereo).
* **15 OCR originals** built to beat them: Royal Boost, Sovereign (4 drive voices + 3-band EQ + clean blend), Monarch
  (high gain + smart gate), Octave Crown, Crown Comp, Silencer, Prism (stereo tri-chorus), Velvet Trem (5 circuits,
  tempo sync), Nebula (stereo / ping-pong / dual delay, ducking), Halo (shimmer), Cathedral, Drip Spring, Quantum
  (envelope filter), Harmony (pitch), Precision EQ. Plus the OCR Amp Head (the Amp Sim) as a bonus for the end of the board.
* **Parallel paths:** right-click a pedal (or use ROUTING) to put it on PATH A or PATH B. Consecutive A/B pedals run
  side by side and are blended with **A/B BLEND**, latency-aligned. A split with only A pedals = a wet/dry rig.
* **Trails:** switch off a delay or reverb and its tail rings out.
* **Tuner** (mutes the output like a real tuner pedal), **12 factory boards**, your own boards (`.ocrboard` files in
  `OCR Audio/Presets/Pedalboard`), every pedal knob automatable / MIDI-learnable (automate the wah's PEDAL).
* Every factory board and pedal default is level-matched to within a few dB of bypass, so A/B comparisons are fair.
* Tests: `tests/test_pedals.cpp` (run by `scripts/test_all.sh`) checks every pedal at 44.1-96 kHz, odd blocks,
  mono/stereo, random automation, no audio-thread allocation, plus the board's routing, latency alignment, trails,
  thread-safe pedal swapping, the factory boards and the tuner's accuracy (within 1 cent).

The real-pedal names belong to their owners and are used only to say which circuit a model is based on - see
[plugins/Pedalboard/TRADEMARKS.md](plugins/Pedalboard/TRADEMARKS.md). The pedal artwork is OCR's own.

![OCR Pedalboard](docs/Pedalboard.png)

![OCR Pedalboard](docs/Pedalboard.png)

![Tuner](docs/PedalboardTuner.png)

## Quick start (Windows)

1. Unzip somewhere simple, e.g. `C:\Dev\OCR-Pedalboard`.
2. Double-click **`OCR-Pedalboard-Builder.bat`**. The OCR FX Builder opens.
3. **Check tools**: CMake, Git, Visual Studio Build Tools (C++), and Inno Setup 6.3+ for the installers.
4. Tick the plug-ins you want in the **PLUG-INS** list (all ticked = everything + the master bundle).
5. **Build DEV**, then **Install VST3s into Windows**, then open your DAW. They're under **OCR Audio**.

Plug-ins always compile **one at a time at low priority**, so the laptop stays usable. Under **CPU WHILE BUILDING**
pick Low (2 cores), Medium or High. Each finished plug-in goes straight into `dist`, and **STOP** keeps what's done.
At Low, a plug-in takes a few minutes; later builds only redo what changed. To use none of your laptop's CPU at all,
use the cloud buttons: GitHub builds the Mac installers (Universal, Apple Silicon and Intel). Windows is built on your PC.

**Mac:** right-click **`OCR-Pedalboard-Builder.command`** > Open: 1 Check tools, 2 Pick plug-ins, 3/4 Build, 5 Install,
6 Installers. Or build the Macs from Windows with the cloud buttons.

## The Builder

| Button | What it does |
|---|---|
| **PLUG-INS list** | What every button works on. Tick one to release it on its own, or tick all for the suite + master bundle. |
| **Set version of ticked plug-ins...** | Each plug-in has its own version in `plugins.json`, so you can ship an update of one plug-in without touching the others. |
| **Set suite / bundle version...** | Version of the master bundle installer. |
| **Build DEV** | Unlocked, no trial, never expires. For you while developing. |
| **Build RELEASE** | What customers get: 30-day trial, then the OCRA key. |
| **Install VST3s into Windows** | Copies the last build to `Common Files\VST3\OCR Audio`. |
| **Single installers** | `OCR-<Plug-in>-<v>-Windows-Setup.exe` for each ticked plug-in (no compiling, uses the last build). |
| **MASTER BUNDLE installer** | `OCR-FX-Bundle-<v>-Windows-Setup.exe` with every plug-in you've built, a "Choose plug-ins" page and the license-key page. |
| **Release TICKED plug-ins** | One click: build the ticked plug-ins (one at a time) and their installers. |
| **Release EVERYTHING** | One click: build the Pedalboard and all its installers. |
| **STOP** | Stops the current job. Plug-ins that already finished are kept. |
| **MAC (CLOUD) 1-4** | Same flow as your other OCR builders: connect GitHub, send and build, status, download. GitHub builds universal Mac plug-ins **and** the Windows set, with all installers. Results are published to the repo's `build-release` / `build-dev` release. |
| **LICENSE SETUP** | Your OCR Audio / Base44 license window: **IMPORT SETTINGS FROM COMPMAN** then **APPLY**, and every OCR FX plug-in accepts the same keys as CompMan. |
| **BUILD EVERYTHING** | RELEASE Windows build, every installer, and the Mac cloud build. Collected in `dist\Release\OCR-FX-<v>\`. |

## Installers

* **Master bundle**: Windows "Choose plug-ins" (grouped by category). macOS **Customize** button.
* **One installer per plug-in**, versioned per plug-in.
* Install location: `Common Files\VST3\OCR Audio\` (Windows), `/Library/Audio/Plug-Ins/VST3/OCR Audio/` (Mac).
* Every plug-in is also built as a **standalone app** (runs without a DAW: pick your audio interface under Options > Audio Settings). After a build they're in `dist\Windows\Standalone\`; the installers put them in `Program Files\OCR Audio\` with a Start-menu shortcut (Mac: `/Applications/OCR Audio/`). Turn off with `-DFX_BUILD_STANDALONE=OFF`.
* **License step in every installer**: type the OCRA key and it's activated online immediately, or skip it. Skipped means a
  30-day trial, and the customer can activate later from the badge in any plug-in. If the computer is already activated
  (CompMan, another OCR plug-in), the step is skipped automatically. See [LICENSING.md](LICENSING.md).
* Branded with the OCR crown (wizard images, icon, Mac background). Replace `installer/EULA.txt` with your license text.

## The front panel

Every plug-in is described by its `ui()` in `plugins/<Name>/Effect.h`: which **screens** go on top and which
**panels** hold which controls. The editor turns that into the hardware panel:

* Machined panels with screws and engraved nameplates; knurled aluminium knobs with neon value arcs (`L:` = large knob,
  `S:` = small); keycap buttons with LEDs; LCD menus; console faders.
* Screens: **EQ graph** (live spectrum analyser, response curve, draggable band nodes: drag = freq/gain, wheel = Q,
  double-click = reset), **analog VU meters** (gain reduction or level), **dot-matrix LCD** (shows the knob you touch),
  **vectorscope** with correlation.
* IN/OUT LED meters on every plug-in. License badge (trial days / licensed) top right; click it to activate.
* Neon colour by category: Dynamics amber, EQ ice blue, Distortion hot orange, Reverb OCR purple, Delay violet,
  Modulation pink, Spatial mint. Change it in `shared/gui/Theme.cpp`.
* Scalable: drag the corner.

The EQs: **Parametric**, **Linear Phase** and **Dynamic** each have the graph screen with bands **and** a knob panel for
every band. **Passive** shows its curve. **Graphic EQ** has 31 hardware faders and the curve.

## Cloud build secrets (optional)

Same names as your other OCR builds: `MACOS_CERT_P12`, `MACOS_CERT_PASSWORD`, `MACOS_DEV_ID_APP`,
`MACOS_DEV_ID_INSTALLER`, `APPLE_ID`, `APPLE_TEAM_ID`, `APPLE_APP_PASSWORD`, `WIN_CERT_PFX`, `WIN_CERT_PASSWORD`.
Without them the Mac plug-ins are ad-hoc signed and Gatekeeper / SmartScreen will warn. Fine for testing; sign anything you sell.

## Project layout

```
plugins.json                  name, plug-in code, version, category (the Builder and installers read this)
plugins/Pedalboard/Effect.h   the board engine: 12 slots, lanes / parallel paths, trails, tuner tap, factory boards
plugins/Pedalboard/pedals/    the 30 pedal models + the catalogue (names, finishes, knobs) in Pedals.h; AmpHead/
shared/pedalboard/            processor (host parameters, state, boards), front panel, stompbox artwork, tuner
shared/dsp/                   DSP library (filters, oversampling, delay lines, FDN reverb, pitch shifter...)
shared/gui/, shared/plugin/   OCR hardware look: knobs, panels, meters, activation panel
Source/ocr_licensing/         the shared OCR Audio license module (LicenseServerConfig.h written by LICENSE SETUP)
activator/                    OCRActivate: license key inside the installers
installer/                    Inno Setup template (Windows), pkg builder + license dialog (macOS), artwork
tools/                        OCR Pedalboard Builder, build / install / installer / cloud scripts, LICENSE SETUP
website/                      Base44 license kit (same as CompMan)
tests/                        headless tests for every pedal + the board; front-panel snapshot renderer
```

## Licensing

Same system as CompMan and the OCR FX suite - see [LICENSING.md](LICENSING.md). In the Builder: **LICENSE SETUP >
USE MY COMPMAN KEY... > APPLY**, then **Build RELEASE**. Customers who already activated any OCR plug-in open the
Pedalboard unlocked; new customers get the 30-day trial and the key page in the installer.

## Tests

`bash scripts/test_all.sh` (`SAN=1` adds sanitizers): every pedal at 44.1/48/96 kHz, block sizes 1-512, mono/stereo,
random automation, no audio-thread allocation, silence in = silence out, level at defaults; the board's parallel
routing and latency alignment, trails, swapping pedals from another thread, all factory boards, and the tuner.

Front-panel screenshots without a DAW: `cmake -B build -DFX_SNAPSHOTS=ON` then `Pedalboard_Snapshot out.png --board=6`.

## Adding a pedal

1. Write it in `plugins/Pedalboard/pedals/` (a class derived from `fx::EffectBase`: `params()`, `ui()`, DSP).
2. Add one line to the catalogue in `pedals/Pedals.h` (name, based-on, colour, finish, knobs, face controls).
3. Run `scripts/test_all.sh`.
