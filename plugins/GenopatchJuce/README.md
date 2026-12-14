# Genopatch — Genetic Synth Patch Matcher

Genopatch is a **VST3 / AU instrument plugin** that analyses a reference audio sample (up to 2 seconds) and uses a **genetic algorithm** to evolve synth parameters ("genes") that recreate that sound. It runs entirely offline inside the plugin — no API key, no cloud, no external ML service.

## Deliverables

```
plugins/GenopatchJuce/
├── CMakeLists.txt                 # JUCE CMake build (VST3 + AU + Standalone)
└── Source/
    ├── GenopatchPluginProcessor.h # DSP + GA + processor logic
    ├── GenopatchPluginProcessor.cpp
    ├── GenopatchPluginEditor.h    # Plugin GUI
    └── GenopatchPluginEditor.cpp
```

## Why VST3 / AU instead of Max for Live?

I evaluated both approaches before implementing.

| Criterion | **JUCE VST3 / AU** (this build) | **Max for Live (M4L)** |
|---|---|---|
| Host compatibility | Any DAW (Ableton Live, Logic, Bitwig, Reaper, etc.) | Ableton Live only |
| License required | None (JUCE is GPL/proprietary-dual; plugin is yours to distribute) | Max + Max for Live (~$199) |
| Parameter access | Unlimited — full control over internal synth engine | Capped at ~127 automatable/exposed parameters |
| Internal synth engine | Full ownership — we render the synth ourselves | Possible via gen~/MSP but more verbose |
| Offline audio analysis | Straightforward — render to buffer on background thread | Awkward — MSP is real-time-oriented |
| Distribution | Standalone .vst3 / .component files | .amxd device (Max-dependent) |
| Best for | Reusable plugin across DAWs | Rapid prototyping inside Ableton only |

**Verdict:** JUCE VST3/AU is the better fit for Genopatch. The core idea — *analyse audio → run a genetic search over a synth we control → output matching parameters* — requires unrestricted access to an internal synthesiser and offline rendering. M4L's parameter ceiling (127 automatable params) and real-time DSP model make it a poor fit, and it locks the device to Ableton. Prior art (e.g. "Natural Selection" M4L devices) only mutates exposed parameters of existing devices; it does not match an internal synth to a reference sample.

## How it works

1. **Load a reference** — Drop a WAV/AIFF/FLAC file (up to 2 s) into the plugin. The plugin decodes it and computes a spectral fingerprint: centroid, rolloff, peak frequency, RMS, zero-crossing rate, and spectral flux (FFT-based, windowed).
2. **Evolve** — Click **Learn / Evolve**. A genetic algorithm (population, generations, mutation rate, elitism, tournament selection, crossover) renders candidate synths offline and scores each by spectral distance to the reference. The best individual survives each generation.
3. **Apply** — Click **Apply Best → Synth** to load the winning genes into the real-time synth. You can then play MIDI notes and hear the recreated sound.
4. **Tweak** — The gene sliders (freq, cutoff, ADSR, etc.) are automatable parameters, so you can refine the result or automate it in your DAW.

### The synth ("gene" genome)

Each individual is a `SynthParams` struct:

| Gene | Range | Meaning |
|---|---|---|
| oscType | sine/square/saw/triangle/noise | Oscillator waveform |
| freq | 55–1200 Hz | Base frequency |
| detune | −50–50 cents | Fine detune |
| attack | 0.001–1 s | Envelope attack |
| decay | 0.001–2 s | Envelope decay |
| sustain | 0–1 | Envelope sustain level |
| release | 0.001–2 s | Envelope release |
| filterCutoff | 100–8000 Hz | Low-pass filter cutoff |
| filterResonance | 0.1–10 | Filter Q/resonance |
| amplitude | 0.1–0.9 | Output gain |

The synth is a single-voice subtractive voice: oscillator → SVF low-pass filter → ADSR envelope → soft clip. The GA renders candidates offline (sample-by-sample into a buffer, not on the audio thread) and compares their FFT features to the reference.

### Genetic algorithm

- Tournament selection (k=3)
- Single-point crossover per gene
- Gaussian/multiplicative mutation
- Elitism (top N individuals carry over unchanged)
- Fitness = weighted spectral distance (lower is better)

The GA runs on a `std::thread` so it never blocks the DAW's audio thread. Progress (generation, best fitness) is posted back to the message thread and shown in the UI.

## Building

### Prerequisites
- **JUCE** installed at `/Users/shind/JUCE` (already present on this machine)
- **CMake** 3.16+
- **macOS** with Xcode command-line tools (for AU + VST3)

### Build commands

```bash
cd /Users/shind/Documents/GitHub/Composer/plugins/GenopatchJuce
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release -j$(sysctl -n hw.ncpu)
```

### Build outputs

| Format | Path | Install location |
|---|---|---|
| VST3 | `build/Genopatch_artefacts/Release/VST3/Genopatch.vst3` | `~/Library/Audio/Plug-Ins/VST3/` |
| AU | `build/Genopatch_artefacts/Release/AU/Genopatch.component` | `~/Library/Audio/Plug-Ins/Components/` |
| Standalone | `build/Genopatch_artefacts/Release/Standalone/Genopatch.app` | `~/Applications/` |

Copy the `.vst3` and `.component` to the above folders, then rescan plugins in Ableton Live.

## Using in Ableton Live

1. Install the VST3 (or AU) as above.
2. In Ableton Live, open the Plug-in Devices browser and find **Genopatch**.
3. Drag Genopatch onto a MIDI track.
4. Click **Load Reference…** and choose a short audio sample (drum hit, bass pluck, synth stab, vocal slice — anything ≤ 2 s).
5. Click **Learn / Evolve** and wait for the GA to run (a few seconds to a minute depending on generations/population).
6. Click **Apply Best → Synth** to load the matching parameters.
7. Play MIDI notes to hear the recreated sound. Adjust the gene sliders to refine.

### Tips
- Short, sustained sounds (bass, pad, pluck) work best. Noisy/percussive transients are harder to match with a single-voice subtractive synth.
- Increase **Generations** and **Population** for better matches at the cost of longer evolution time.
- A lower **Mutation Rate** refines; a higher one explores more broadly.
- Use **Test Note** to hear the current gene settings without evolution.

## File format & state

Plugin state (parameters, last reference path is *not* stored for privacy) is saved via the host's standard preset mechanism (VST3 state / AU `getStateInformation`). The reference audio is held in memory only for the session.

## Limitations

- Single-voice subtractive synth — cannot reproduce FM, wavetable, multi-oscillator, or heavily modulated sounds exactly.
- Reference limited to 2 seconds (first 2 s of any longer file is used).
- GA is a stochastic search; results vary between runs and may not converge to a perfect match.
- macOS-only build configuration in this repo (JUCE_ROOT hardcoded to `/Users/shind/JUCE`). For Windows/Linux, point `JUCE_ROOT` at a local JUCE checkout.

## Relationship to the web version

A browser-based prototype lives in this same repo at:
- `pages/genopatch.tsx` + `components/genopatch/Genopatch.tsx` (+ `lib/genopatch/*`)

It implements the same algorithm in TypeScript/Web Audio. The JUCE plugin is the production, DAW-native counterpart (VST3/AU) that works inside Ableton Live without an API key.
