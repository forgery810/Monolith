# MONOLITH // LAB-09

**Monolith** (`MONOLITH // LAB-09`) is an original, software-native JUCE C++ VST3 & Standalone dark ambient, industrial soundscape, and spectral drone workstation inspired by Cold War acoustic laboratories, Soviet hydrophone stations, and brutalist instrumentation.

- **Vendor / Manufacturer**: Forgery (`Frgy`)
- **Plugin Code**: `Mnl9`
- **Formats**: VST3 (`Instrument | Synth | Fx`), CLAP (`com.forgery.monolith`), & Standalone

![Monolith UI](docs/monolith-ui.png)

---

## Architecture & Signal Flow

```
External Stereo In (+24dB Input Gain)
        │
        ▼
[ Dual-Engine Cross-Morphing Core ] (6 Voices: Poly 6V or Monolith Drone Unison)
   ├─ Layer A (16 Sound Algorithms) ──┐
   ├─ Layer B (16 Sound Algorithms) ──┼──► Morph X/Y Core (Blend / Ring Mod / 4-Band Spectral X-Conv)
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
Master Output + Soft Safety Limiter ──► Lissajous Phase Scope & Peak Telemetry
```

---

## Key Features

### 1. 16 Original Stereo Sound Algorithms (Layer A & Layer B)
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
- **External Stereo Input Processors**:
  13. `13 In: +36dB Tube` — 2x oversampled asymmetric triode + germanium diode overdrive
  14. `14 In: Pitch Reson` — Real-time zero-crossing pitch tracker driving a stereo waveguide resonator
  15. `15 In: 8B Vocoder` — 8-band stereo analysis/synthesis spectral vocoder
  16. `16 In: Tape Tank` — Cross-coupled stereo delay tank with magnetic feedback saturation

### 2. Polyphonic & Microtonal Tuning Engine
- **Poly 6V** with oldest-voice stealing, sustain pedal (`CC64`), and MPE (`Pitch Bend`, `Channel/Poly Pressure`, `CC74 Slide`).
- **Monolith Drone** unison mode stacking all 6 voices with symmetric detune and stereo spread; supports continuous **Drone Latch** without MIDI input.
- **Built-in Tunings**: `12-TET Equal`, `Just Intonation`, `Slendro 5-Tone`, `Dark Phrygian`, `Bohlen-Pierce`, `Hydrophone Harmonic`, plus `.scl` & `.kbm` Scala file loaders.

### 3. Modulation System, Per-Section Bypass & Scenes I–IV
- **Per-Section ON/OFF Toggles**: Every major DSP bay (`Engine A`, `Engine B`, `Spectral Freeze & Smear`, `Tape & Mechanical Wear`, `Dual Filter Matrix`, `Abyssal FDN & Looper`, and `Modulation`) has an independent **ON / OFF** bypass pill directly in its title bar so you can audition and isolate each stage's sonic contribution (excluded from Scene Morph overwrites) and save CPU when bypassed.
- **6 Software-Native Modulators**: 2 ultra-slow LFOs (cycles up to 10 minutes / `0.00167 Hz`), Lorenz/Rössler RK4 Chaos Attractor (`CX`, `CY`, `CZ`), 16-bit Turing Shift Register (`TR`), Stereo Envelope Follower (`EV`), and MIDI MPE/Aftertouch (`MP`).
- **Drag & Right-Click Assignment**: Drag any modulator badge (`L1`, `L2`, `CX`, `CY`, `CZ`, `TR`, `EV`, `MP`) onto any knob or the X/Y pad, right-click any knob to assign/adjust/clear routes, or open the **MATRIX** overlay drawer. Every modulated knob displays animated bipolar range rings (`-100%` dashed grey to `+100%` solid white).
- **4 Morphable Performance Scenes (`I–IV`)**: Pre-loaded with `HYDROPHONE`, `RADIATION`, `GLASS MONOLITH`, and `IRON CATHEDRAL`. Arm **CAPTURE** to overwrite any slot, and sweep continuously across all 4 states using the **Scene Morph** slider (automatable in any DAW).

---

## Building & Installation (Windows x64)

```powershell
cmake -S "c:\Users\tyson\Work\MPC Plugins\Monolith" -B "c:\Users\tyson\Work\MPC Plugins\Monolith\build" -G "Visual Studio 16 2019" -A x64
cmake --build "c:\Users\tyson\Work\MPC Plugins\Monolith\build" --config Release --target Monolith_VST3 Monolith_Standalone Monolith_DspSmokeTest -j 8
```

### Installing the VST3
Copy `build\Monolith_artefacts\Release\VST3\Monolith.vst3` into:
```
C:\Program Files\Common Files\VST3\
```
Then rescan plugins in your DAW.
