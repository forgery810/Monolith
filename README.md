# MONOLITH // LAB-09

**Monolith** (`MONOLITH // LAB-09`) is an original, software-native JUCE C++ VST3 & Standalone dark ambient, industrial soundscape, and spectral drone workstation inspired by Cold War acoustic laboratories, Soviet hydrophone stations, and brutalist instrumentation.

- **Vendor / Manufacturer**: Forgery (`Frgy`)
- **Plugin Code**: `Mnl9`
- **Formats**: VST3 (`Instrument | Synth | Fx`), AU (macOS), CLAP (`com.forgery.monolith`), & Standalone

![Monolith UI](docs/monolith-ui.png)

---

## Download & Install (Prebuilt Releases)

Download the latest release archive for your OS from the [**GitHub Releases**](https://github.com/forgery810/Monolith/releases/latest) page and unzip it:

- **Windows (x64)** — `Monolith-*-Windows-x64.zip`
  - **VST3**: Copy `VST3\Monolith.vst3` and `VST3\Monolith FX.vst3` to `C:\Program Files\Common Files\VST3\`
  - **CLAP**: Copy `CLAP\Monolith.clap` and `CLAP\Monolith FX.clap` to `C:\Program Files\Common Files\CLAP\`
  - **Standalone**: Run `Standalone\Monolith.exe`
- **macOS (Universal: Apple Silicon & Intel)** — `Monolith-*-macOS-Universal.zip`
  - **AU**: Copy `AU/*.component` to `/Library/Audio/Plug-Ins/Components/`
  - **VST3**: Copy `VST3/*.vst3` to `/Library/Audio/Plug-Ins/VST3/`
  - **CLAP**: Copy `CLAP/*.clap` to `/Library/Audio/Plug-Ins/CLAP/`
  - **Standalone**: Copy `Standalone/Monolith.app` to `/Applications/`
  - **Gatekeeper Note**: Prebuilt macOS releases are ad-hoc signed. Before scanning in your DAW, clear the quarantine attribute on the unzipped folder (or installed bundles):
    ```bash
    xattr -cr /path/to/Monolith-*-macOS-Universal
    ```
- **Linux (x64)** — `Monolith-*-Linux-x64.zip`
  - **VST3**: Copy `VST3/*.vst3` to `~/.vst3/`
  - **CLAP**: Copy `CLAP/*.clap` to `~/.clap/`
  - **Standalone**: Run `Standalone/Monolith` (run `chmod +x Standalone/Monolith` if needed)

> **Note**: Both **Monolith** (Instrument) and **Monolith FX** (Audio Effect) are included so you can route live audio through Monolith in any DAW. Rescan plugins in your DAW after copying.

---

## Architecture & Signal Flow

```
External Stereo In (+24dB Input Gain)
        │
        ▼
[ Dual-Engine Cross-Morphing Core ] (6 Voices: Poly 6V or Monolith Drone Unison)
   ├─ Layer A (18 Sound Algorithms) ──┐
   ├─ Layer B (18 Sound Algorithms) ──┼──► Morph X/Y Core (Blend / Ring Mod / 4-Band Spectral X-Conv)
   └─ Microtonal Tuning (.scl/.kbm) ──┘
        │
        ▼
[ Spectral Blur & Freeze Stage ] (2048-pt FFT OLA: Freeze, Smear, ±12st Formant Shift, Tilt, Waterfall FIFO)
        │
        ▼
[ Tape & Mechanical Wear ] (Wow/Flutter, Stochastic Oxide Dropouts, Asymmetric Bias Sat, SR Decimation)
        │
        ▼
[ Dual Filter Matrix ] (2x ZDF Cytomic SVF / Resonant Comb in Series, Parallel, or Stereo Split + Drive)
        │
        ▼
[ Abyssal FDN Reverb & Micro-Looper ] (8-ch Orthogonal Hadamard FDN + Dual-Head Granular Pitch Looper)
        │
        ▼
Master Output + Lookahead Brickwall Safety Limiter (-1 dBFS, DC Block, RMS Guard) ──► Lissajous Phase Scope & Peak Telemetry
```

---

## Key Features

### 1. 18 Original Stereo Sound Algorithms (Layer A & Layer B)
- **Harmonic / Tonal**:
  1. `01 Bowed Waveguide` — Nonlinear rosin-friction stereo waveguide with metallic cross-coupling
  2. `02 Saw/Pulse Swarm` — 8-voice detuned PolyBLEP saw/pulse swarm with stereo panning
  3. `03 Sub-Harm Organ` — Sub-octave & fifth harmonic cluster with slow beating and diode warmth
  4. `04 Phase-Mod Bells` — Inharmonic dual-operator stereo FM/PM metallic bell bank
  5. `05 Formant Choir` — Vowel-morphing 3-band parallel formant resonator + breath noise
  6. `06 Harmonic Chord` — Folded harmonic interval stack (`1:1`, `m3/M2`, `3:2`, `2:1`)
- **Noise / Industrial**:
  7. `07 Geiger Cloud` — Poisson-distributed radiation impulse clicks & decaying metallic pings
  8. `08 Tape Hiss Band` — Pink noise + oxide crackle driving staggered resonant bandpass banks
  9. `09 Bit-Crush Hum` — 50/60 Hz mains transformer hum through variable bit-crush & sample hold
  10. `10 Resonant Tube` — 6-mode stiff cylindrical modal bank excited by continuous friction/grains
  11. `11 Hydro Cavitation` — Deep sub-pressure bed + stochastic rising bubble cavitation chirps
  12. `12 Scrape FM Metal` — Chaotic noise-modulated metallic FM & asymmetrical wavefolding
- **Smooth / Calibration Sine**:
  13. `13 Lab Sine Osc` — Cold War acoustic-lab calibration sine oscillator with warm vacuum-tube harmonic bloom & binaural Lissajous quadrature drift
  14. `14 Heterodyne Drift` — Soviet theremin & beat-frequency analog sine voice with hollow vocal harmonics, organic breathing vibrato & stereo heterodyne shimmer
- **External Stereo Input Processors**:
  15. `15 In: +36dB Tube` — 2x oversampled asymmetric triode + germanium diode overdrive
  16. `16 In: Pitch Reson` — Real-time zero-crossing pitch tracker driving a stereo waveguide resonator
  17. `17 In: 8B Vocoder` — 8-band stereo analysis/synthesis spectral vocoder
  18. `18 In: Tape Tank` — Cross-coupled stereo delay tank with magnetic feedback saturation

### 2. Polyphonic & Microtonal Tuning Engine
- **Poly 6V** with oldest-voice stealing, sustain pedal (`CC64`), and MPE (`Pitch Bend`, `Channel/Poly Pressure`, `CC74 Slide`).
- **Monolith Drone** unison mode stacking all 6 voices with symmetric detune and stereo spread; supports continuous **Drone Latch** without MIDI input.
- **Built-in Tunings**: `12-TET Equal`, `Just Intonation`, `Slendro 5-Tone`, `Dark Phrygian`, `Bohlen-Pierce`, `Hydrophone Harmonic`, plus `.scl` & `.kbm` Scala file loaders.

### 3. Modulation System, Per-Section Bypass & Dynamic FX Ordering
- **Per-Section ON/OFF Toggles**: Every major DSP bay (`Engine A`, `Engine B`, `Spectral Freeze & Smear`, `Tape & Mechanical Wear`, `Dual Filter Matrix`, `Abyssal FDN & Looper`, and `Modulation`) has an independent **ON / OFF** bypass pill directly in its title bar so you can audition and isolate each stage's sonic contribution (excluded from Scene Morph overwrites) and save CPU when bypassed.
- **Drag-to-Reorder FX Chain**: Drag any lower-deck FX panel title bar (or right-click it) to reorder `Spectral`, `Tape`, `Filter`, and `Reverb` in real time with click-free crossfading.
- **6 Software-Native Modulators**: 2 ultra-slow LFOs (cycles up to 10 minutes / `0.00167 Hz`), Lorenz/Rössler RK4 Chaos Attractor (`CX`, `CY`, `CZ`), 16-bit Turing Shift Register (`TR`), Stereo Envelope Follower (`EV`), and MIDI MPE/Aftertouch (`MP`).
- **Drag & Right-Click Assignment**: Drag any modulator badge (`L1`, `L2`, `CX`, `CY`, `CZ`, `TR`, `EV`, `MP`) onto any knob or the X/Y pad, right-click any knob to assign/adjust/clear routes, or open the **MATRIX** overlay drawer. Every modulated knob displays animated bipolar range rings (`-100%` dashed grey to `+100%` solid white).

### 4. Preset Browser, Morphable Scenes I–IV, Undo/Redo & Panic
- **Compact Preset Browser**: Step through 7 built-in factory patches (`Lab-09 Default`, `Init Clean`, `Submerged Hydrophone`, `Geiger Fallout`, `Glass Cathedral`, `Iron Foundry`, `Anechoic Sine Lab`) and user `.monolith` presets (`%APPDATA%\Forgery\Monolith\Presets` on Windows, `~/Library/Application Support/Forgery/Monolith/Presets` on macOS) with `<` / `>`, `SAVE`, and `INIT`. Presets store all parameters, all 4 scenes, modulation routes, FX chain order, theme, and loaded `.scl`/`.kbm` tuning.
- **4 Morphable Performance Scenes (`I–IV`)**: Pre-loaded with `HYDROPHONE`, `RADIATION`, `GLASS MONOLITH`, and `IRON CATHEDRAL`. Arm **CAPTURE** (or right-click any scene button) to store your current state into a slot, right-click a scene button to **Rename** it inline, and sweep smoothly across all 4 states using the **Scene Morph** slider (with click-free generator, morph-mode, and filter transitions).
- **Undo / Redo & Panic**: Header `UNDO` / `REDO` buttons (`Ctrl+Z` / `Ctrl+Y`) track parameter edits, scene recalls, and preset loads; **PANIC** immediately kills all active voices, clears reverb/spectral/delay tails, and disarms `DRONE LATCH` and `SPECTRAL FREEZE`.

### 5. Hearing & Speaker Safety
Monolith is designed for extreme sound design (self-oscillating filters, infinite reverb/spectral freeze, and `+36 dB` tube overdrive). To protect your ears and monitors, the output stage includes an always-on, stereo-linked lookahead brickwall limiter (`-1.0 dBFS` ceiling), DC blocker, NaN/Inf sanitization, and a sustained-RMS guard—verified across `44.1`–`192 kHz` by the `Monolith_DspSafetyTest` suite.

Even with built-in peak limiting, sustained high-density drones can still be perceptually loud—start at a moderate monitoring volume, use a master-bus limiter when chaining downstream effects, and click **PANIC** anytime to immediately silence latched drones, frozen spectral buffers, and reverb tails.

---

## Building & Installation (Windows x64)

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release --parallel
```

### Installing the Plugins (VST3 & CLAP)
- **VST3** — Copy both `build\Monolith_artefacts\Release\VST3\Monolith.vst3` and `build\MonolithFX_artefacts\Release\VST3\Monolith FX.vst3` (for Effect-classified audio-in routing in hosts like FL Studio) into:
  ```
  C:\Program Files\Common Files\VST3\
  ```
- **CLAP** — Copy `build\Monolith_artefacts\Release\CLAP\Monolith.clap` and `build\MonolithFX_artefacts\Release\CLAP\Monolith FX.clap` into:
  ```
  C:\Program Files\Common Files\CLAP\
  ```
- **Standalone** — Run `build\Monolith_artefacts\Release\Standalone\Monolith.exe`.

Then rescan plugins in your DAW.

---

## Building & Installation (macOS Universal — Apple Silicon & Intel)

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel $(sysctl -n hw.ncpu)
```

> By default, CMake builds a Universal Binary (`arm64;x86_64`) targeting macOS 11.0+. For a faster single-architecture local build, pass `-DCMAKE_OSX_ARCHITECTURES=arm64` (or `x86_64`).

### Installing the Plugins (AU, VST3, CLAP & Standalone)
- **AU (Logic Pro / GarageBand)** — Copy `Monolith.component` and `Monolith FX.component` into:
  ```
  /Library/Audio/Plug-Ins/Components/
  ```
- **VST3** — Copy `Monolith.vst3` and `Monolith FX.vst3` into:
  ```
  /Library/Audio/Plug-Ins/VST3/
  ```
- **CLAP** — Copy `Monolith.clap` and `Monolith FX.clap` into:
  ```
  /Library/Audio/Plug-Ins/CLAP/
  ```
- **Standalone** — Copy `Monolith.app` into `/Applications/`.

### Gatekeeper Note (Ad-Hoc Signed Releases)
Prebuilt macOS releases are ad-hoc signed rather than Apple-notarized. Before scanning in your DAW, clear the quarantine attribute on the unzipped release folder (or on the installed bundles):

```bash
xattr -cr /path/to/Monolith-*-macOS-Universal
```

Then rescan plugins in your DAW.
