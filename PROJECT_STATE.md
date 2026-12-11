# PROJECT_STATE.md — OceanVoice VST (MOOER Ocean Machine 1 Vocal Re-Engineering)

## 1. Project Identity & Core Goal
* **Target:** Cross-platform VST3 / AU / Standalone stereo vocal ambient workstation (`JUCE 7/8`, `C++17/20`).
* **Hardware Reference:** MOOER Ocean Machine (TDL3) — ADSP-21489 SHARC DSP + CS4272 24-bit codec (`±9V` op-amp stage, 32MB SDRAM).
* **Confirmed + Deduced DSP Rules (Integrated):**
  1. **True Discrete Stereo:** Bypass hardware mono-summing; keep stereo imaging intact + Ping-Pong cross-feedback.
  2. **Equal-Power Mix Law:** `cos(mix * pi/2)` / `sin(mix * pi/2)` so 50% mix never drops perceived vocal loudness.
  3. **Logarithmic Time & Non-Linear Feedback:** `t = t_min * (t_max/t_min)^knob` (20 ms–2000 ms); feedback curves smoothly into soft-clipped self-oscillation (`~0.98`).
  4. **Anti-Metallic FDN Tank:** 6-tap stereo Early Reflections (`5–45 ms`) -> 8-channel Hadamard FDN with `±5 sample` slow LFO line modulation (replicates `FW 1.1.1` metallic-ringing fix).
  5. **Devin Shimmer Voicing:** `65% +12st (Octave)` + `25% +7st (Fifth)` + `10% micro-detune` inside the feedback loop.
  6. **Vocal-Specific Additions:** Pre-FX `VocalPreProcessor` (HPF, Optical Comp, 6.8kHz De-Esser), Reverb `Pre-Delay (0–250 ms)`, Post-FX `Dry-Keyed Sidechain Wet Ducker`, and `15 Hz` AC-coupling + cubic op-amp warmth (`y = x - 0.04*x^3`).

## 2. Architecture & File Status Ledger

| File / Module | Status | Notes & Memos |
| :--- | :--- | :--- |
| `PROJECT_STATE.md` | **DONE** | Updated with DeepSeek Part 1 & 2 DSP formulas and completed file map. |
| `Source/DSP/VocalPreProcessor.h` | **DONE** | 12dB/oct HPF, optical vocal compressor, 6.8kHz dynamic de-esser. |
| `Source/DSP/RoutingMatrix.h` | **DONE** | 24 series permutations (`Delay A`, `Delay B`, `Reverb`, `Looper`) + Parallel A/B toggle + Dry-keyed Wet Ducker. |
| `Source/DSP/DelayEngine.h` | **DONE** | All 9 Delay A + 9 Delay B modes (`Crystal`, `Rainbow`, `Galaxy`, `Tri-Mod`, `Mod-Inv`, `Liquid`, `Dyna`, `Low-Bit`, `Fuzzy`, etc.), equal-power mix, Ping-Pong, Freeze. |
| `Source/DSP/ShimmerReverb.h` | **DONE** | Added 6-tap stereo ER, LFO-modulated Hadamard FDN-8, `+12st/+7st` Devin Shimmer, `Dist-Verb`/`FL-Verb`/`Filter`/`Spring` modes, cubic op-amp warmth. |
| `Source/DSP/StereoLooper.h` | **DONE** | Lock-free stereo circular buffer (`44s @ 44.1kHz`, scaled to host SR) + `0.5x` half-speed + reverse playback. |
| `CMakeLists.txt` | **DONE** | JUCE 7/8 CMake config (`VST3`, `AU`, `Standalone`) linking `juce::juce_dsp` and `juce::juce_audio_utils`. |
| `Source/PluginProcessor.h/.cpp` | **DONE** | Wire `APVTS` parameters, MIDI CC (`CC 3–70`), preset crossfade (`Merge`), 3 signature vocal presets, Ableton bus layouts, kill-dry, zero-latency. |
| `Source/PluginEditor.h/.cpp` | **DONE** | Dark-teal UI, 3 knob rows, interactive LCD routing visualizer, ducker GR meter, 3 footswitches. |
| `Build artifacts` | **DONE** | `build/OceanVoice_artefacts/Release/` — `OceanVoice.vst3`, `OceanVoice.component`, `OceanVoice.app` |

---

## Build Instructions
```bash
cd /Users/shind/Documents/GitHub/Composer
cmake -B build -S . -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(sysctl -n hw.ncpu)
```

Plugin outputs:
- `build/OceanVoice_artefacts/Release/VST3/OceanVoice.vst3`
- `build/OceanVoice_artefacts/Release/AU/OceanVoice.component`
- `build/OceanVoice_artefacts/Release/Standalone/OceanVoice.app`


## 3. Signature Vocal Presets (Hardcode into `PluginProcessor.cpp`)
1. **"Devin Wall of Voice":** `VocalPre` (HPF 95Hz, Comp 40%, De-Ess 55%) -> `Delay A` (Tape, 180ms, Feedback 42%, LPF 4.5kHz, Mix 28%) -> `Delay B` (Galaxy/Tri-Mod, 520ms Ping-Pong, Feedback 48%, LPF 5.5kHz, Mix 35%) -> `Reverb` (Hall, Pre-Delay 65ms, Decay 6.5s, Shimmer 32%, LPF 7.5kHz, Mix 45%) -> `Ducker` (35%, 220ms).
2. **"Lush Pop Lead & Doubler":** `VocalPre` (HPF 100Hz, Comp 50%, De-Ess 60%) -> `Delay A` (Tri-Mod, 32ms Ping-Pong, Feedback 15%, Mix 25%) -> `Delay B` (Digital, 1/4 note, Feedback 28%, LPF 4.2kHz, Mix 22%) -> `Reverb` (Plate, Pre-Delay 45ms, Decay 2.4s, Shimmer 0%, Mix 30%) -> `Ducker` (45%, 160ms).
3. **"Ethereal Choir Pad":** `VocalPre` (HPF 110Hz, Comp 45%, De-Ess 65%) -> `Delay A` (Crystal, 340ms, Feedback 55%, Mix 40%) -> `Delay B` (Liquid, 680ms Ping-Pong, Feedback 50%, Mix 40%) -> `Reverb` (Mod, Pre-Delay 80ms, Decay 12.0s, Shimmer 55%, Mix 60%) -> `Ducker` (50%, 300ms).

## 4. Critical DSP Memos for Next AI
* Real-Time Safety: Zero heap allocations inside `processBlock()`. Pre-allocate all delay lines in `prepareToPlay()`.
* Tone Knob Behavior: Hardware `Tone` knobs on Delay A, Delay B, and Reverb are switchable between 1-pole **LPF** and **HPF** per block.
* Spillover & Freeze: `Trail` mutes block input while letting tails ring out; `Freeze` sets internal feedback to `1.0f` and cuts new dry input into the loop; `Merge` crossfades buffers (`~75ms`) on preset change.
* Non-linear Feedback: `pow(knob, 1.35f) * 0.96f` creates smooth approach to self-oscillation without runaway.

## 5. Complete MIDI CC Map (Channel 1)
| Function | CC | Range |
|---|---|---|
| Reverb On/Off | 23 | 0–127 (≥64 On) |
| Reverb Type | 3 | 0–8 |
| Shimmer | 46 | 0–127 |
| Decay | 47 | 0–127 |
| Tone (Reverb) | 48 | 0–127 |
| R.Mix | 49 | 0–127 |
| R.P1 | 50 | 0–127 |
| R.P2 | 51 | 0–127 |
| Delay B On/Off | 25 | 0–127 |
| Delay B Type | 9 | 0–8 |
| Feedback B | 59 | 0–127 |
| Time B | 60 | 0–127 |
| Tone B | 61 | 0–127 |
| D.Mix B | 62 | 0–127 |
| B.P1 | 63 | 0–127 |
| B.P2 | 64 | 0–127 |
| Pingpong B | 65 | 0–127 |
| B.Tone Mode | 67 | 0–1 |
| Tempo B | 20 | 0–14 |
| Delay A On/Off | 24 | 0–127 |
| Delay A Type | 12 | 0–8 |
| Feedback A | 52 | 0–127 |
| Time A | 53 | 0–127 |
| Tone A | 54 | 0–127 |
| D.Mix A | 55 | 0–127 |
| A.P1 | 56 | 0–127 |
| A.P2 | 57 | 0–127 |
| Pingpong A | 58 | 0–127 |
| A.Tone Mode | 68 | 0–1 |
| Tempo A | 21 | 0–14 |
| Looper In/Out | 26 | 0–127 |
| Rec/Dub | 27 | 0–127 |
| Play | 28 | 0–127 |
| Stop | 29 | 0–127 |
| Clear All | 30 | 0–127 |
| HalfSpeed | 31 | 0–127 |
| Reverse | 32 | 0–127 |
| Loop-Level | 45 | 0–60 |
| EQ On/Off | 36 | 0–127 |
| L.FREQ | 37 | 0–5 |
| BASS | 38 | 0–24 |
| MID | 39 | 0–24 |
| TREBLE | 40 | 0–24 |
| H.FREQ | 41 | 0–5 |
| Input Level | 42 | 0–100 |
| Output Level | 43 | 0–100 |
| Master Mix | 44 | 0–100 |
| Trail On/Off | 70 | 0–127 |
| Merge | 69 | 0–127 |
| Presets 1A–8C | PC 1–24 | — |

---

## 6. Visual UI Blueprint & Signal Topology (For `PluginEditor.cpp` & DSP Calibration)

### 6.1 VST Interface Layout (`1060 x 620 px`, Dark-Teal Metallic Theme `#0E2A33`)
```text
┌────────────────────────────────────────────────────────────────────────────────────┐
│  OCEAN MACHINE — VOCAL EDITION   [ 1A: DEVIN WALL OF VOICE ▾ ]  [ TRAIL ] [ MERGE ] │
├──────────────────────────────────────┬─────────────────────────────────────────────┤
│  VOCAL PRE-FX (Input Conditioning)   │  4-BLOCK ROUTING MATRIX (Drag / Click Swap) │
│   (HPF)     (COMP)     (DE-ESS)      │  [ 1: DELAY A ] -> [ 2: DELAY B ] ->        │
│   95 Hz      40%        55%          │  [ 3: REVERB  ] -> [ 4: LOOPER  ] [A||B:OFF]│
├──────────────────────────────────────┴─────────────────────────────────────────────┤
│  DELAY A (Experimental & Pitch)         │  DELAY B (Traditional & Modulated)       │
│  [Mode: Crystal ▾] [Subdiv: 1/4 ▾]      │  [Mode: Tri-Mod ▾] [Subdiv: 1/8d ▾]      │
│  (TIME)  (F.BACK)  (TONE)  (D.MIX)      │  (TIME)  (F.BACK)  (TONE)  (D.MIX)       │
│   380ms    42%     LP 4.5k   28%        │   520ms    48%     LP 5.5k   35%         │
│  [LP/HP] [PING-PONG]  (A.P1) (A.P2)     │  [LP/HP] [PING-PONG]  (B.P1) (B.P2)      │
├─────────────────────────────────────────┴──────────────────────────────────────────┤
│  REVERB ENGINE (FDN-8 + Devin Shimmer)  │  WET DUCKER & GLOBAL OUTPUT              │
│  [Mode: Hall ▾]                         │  (DUCK AMT)  (RELEASE)   GR: [|||||    ] │
│  (PRE-DLY) (SHIMMER) (DECAY) (TONE) (MIX)│     35%        220ms         -5.2 dB    │
│    65ms       32%     6.5s   LP 7.5k 45%│  (BASS) (MID) (TREBLE) (MASTER MIX)      │
│  [LP/HP]              (R.P1) (R.P2)     │   -1dB  +1.5dB  0dB        100%          │
├─────────────────────────────────────────┴──────────────────────────────────────────┤
│   [ FS1: DELAY A / FREEZE ]     [ FS2: DELAY B / TAP ]     [ FS3: REVERB / LOOP ]  │
└────────────────────────────────────────────────────────────────────────────────────┘
```

### 6.2 Complete Stereo Vocal Signal Flow
```text
Stereo Mic In (L/R)
  │
  ├─► [VocalPreProcessor] 12dB HPF (20-250Hz) ─► Optical Comp (3:1) ─► 6.8kHz De-Esser
  │         │
  │         ├──────────────────────────────────────────────────────────┐ (Clean Dry Key)
  │         ▼                                                          ▼
  └─► [RoutingMatrix: Re-orderable 4-Block Chain]               [Sidechain Envelope]
        │  Slot 1 ─► Slot 2 ─► Slot 3 ─► Slot 4                        │
        │  (Delay A / Delay B / Reverb / Looper)                       │
        │  * Optional Parallel Delay A || Delay B                      │
        ▼                                                              ▼
      Wet FX Bus ───────────────────────────────────────────────► [Wet Ducker Gain]
        │                                                       (Ducks wet while singing,
        ▼                                                        blooms in vocal pauses)
      [Dry + Ducked Wet Sum] ─► [3-Band Global EQ] ─► [15Hz AC HPF + Cubic OpAmp Warmth] ─► Out
```

---

## 7. Exact DSP Lookup Tables & Envelopes

### 7.1 Logarithmic `Time` Knob Curve (`t = 20 * 100^knob`) & 15 Tempo Subdivisions (`CC 20 / CC 21`)

| Knob Position | Delay Time (ms) | Subdivision Index (`0–14`) | Musical Value | Beat Multiplier |
| :--- | :--- | :--- | :--- | :--- |
| `0.00` | `20.0 ms` *(Doubler)* | `0` / `1` / `2` | Whole / Half / Dotted Half | `4.0` / `2.0` / `3.0` |
| `0.25` | `63.2 ms` *(Slapback)* | `3` / `4` / `5` | Quarter / Dotted Quarter / Half Triplet | `1.0` / `1.5` / `1.333` |
| `0.50` | `200.0 ms` *(Tight)* | `6` / `7` / `8` | Eighth / Dotted Eighth / Quarter Triplet | `0.5` / `0.75` / `0.667` |
| `0.75` | `632.5 ms` *(Ambient)* | `9` / `10` / `11` | 16th / Dotted 16th / Eighth Triplet | `0.25` / `0.375` / `0.333` |
| `1.00` | `2000.0 ms` *(Wash)* | `12` / `13` / `14` | 32nd / 16th Triplet / Free-Sync | `0.125` / `0.167` / `Manual` |

### 7.2 Vocal Sidechain Ducker + Pre-Delay Timeline (Intelligibility Envelope)
```text
Lead Vocal (Dry):   /‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾\_______________________/‾‾‾‾‾‾‾‾‾\___

                    |<-- Singing -->|<---- Breath/Pause --->|

Reverb Pre-Delay:   |<-65ms->/‾‾‾‾‾‾\_______________________|<-65ms->/‾‾‾\
                    (Consonants stay crisp before wash starts)

Ducked Wet Tail:    \_______/        /‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾\________/
                    (-6 dB tuck)     (Shimmer + Delay B bloom into empty space)
```

### 7.3 "Devin Wall of Voice" Frequency Masking Allocation
```text
20Hz       95Hz         350Hz          3.5kHz      6.8kHz       16kHz
 │──────────┼─────────────┼──────────────┼───────────┼────────────┤
 │ Rumble   │ Vocal Body  │ Presence &   │ Sibilance │ Air &      │
 │ Cut      │ Fundamental │ Lyric Clarity│ (De-Ess)  │ Shimmer    │
 │          │             │              │           │            │
 │          │  [Delay A: Tape] 150Hz ──────► 4.5kHz (LPF)         │
 │          │  [Delay B: Tri-Mod] 200Hz ───────► 5.5kHz (LPF)     │
 │          │  [Reverb + Shimmer] 180Hz ───────────► 7.5kHz (LPF) │
```

### 7.4 Array Subscript & JUCE 8 Compliance Checklist
Before compiling, ensure:
1. `preDelayBuf[0]` / `preDelayBuf[1]` in ShimmerReverb.h — stereo channel indices intact
2. `delayBuf[ch]` / `pitchBuf[ch]` in DelayEngine.h — channel loop indices intact
3. `toneFilter[ch]` / `fxFilter[ch]` / `acCoupleHpf[ch]` — all subscripted
4. `taps[0]` … `taps[7]` — FDN line accesses intact
5. `juce::ScopedNoDenormals noDenormals;` at top of `PluginProcessor::processBlock()`
6. `juce::Font(juce::FontOptions(height))` — no deprecated `juce::Font(float)` constructors
7. `StereoLooper` buffer sized with `44.0 * sampleRate` — no hardcoded `44 * 44100`
8. `RoutingMatrix` applies 15–20 ms crossfade on chain-order / algorithm change

---

## 8. Ableton Live Vocal Track Integration (`PluginProcessor.cpp`)

### 8.1 Bus Layouts
- `isBusesLayoutSupported()` must accept **Mono-In → Stereo-Out** and **Stereo-In → Stereo-Out**.
- When `totalNumInputChannels == 1`, copy channel 0 into channel 1 at the top of `processBlock()` before `VocalPreProcessor` so Ping-Pong and stereo reverb expand mono vocals.

### 8.2 Kill Dry Switch
- Add `killDry` boolean parameter in APVTS. When `true`, dry pass-through is muted at the final output sum (`0.0f`) for Ableton Return/Send tracks. `VocalPreProcessor` still conditions input; `Wet Ducker` still keys off dry vocal.

### 8.3 Host Tempo & Transport Sync
- Query `getPlayHead()->getPosition()` for `getBpm()` → drives the 15 tempo subdivisions in `DelayEngine.h`.
- Query `getIsPlaying()` → optional transport-synced Looper trigger.

### 8.4 Zero Latency
- Call `setLatencySamples(0)` in `prepareToPlay()` so Ableton PDC keeps live vocal monitoring at zero latency.

### 8.5 Plugin Formats
- Build **VST3** and **AU** + Standalone (`FORMATS VST3 AU Standalone` in `CMakeLists.txt`).

---

## 9. MOOER Ocean Machine Hardware Color Palette (`PluginEditor.cpp`)

- **Chassis Background:** Deep Metallic Ocean Teal `#0B3B46` with vertical brushed gradient to `#07262E`.
- **Module Panel Cards:** Recessed dark slate `#092229` with `1px` `#1C5D6B` border.
- **Central LCD Screen:** Bezel `#121619`, screen glow `#0D2B36`, dot-matrix text `#4CE8FF` (cyan) and `#E8F7FA` (ice white).
- **Rotary Knobs:** Brushed gunmetal cap `#B8C4C8`, skirt `#2B3338`, indicator line `#4CE8FF`.
- **Footswitches:** Chrome `#D0D7DA` with bi-color LEDs — active `#00FF88`, freeze/record `#FF3B5C`.
- **Reference:** Official faceplate & manual at `https://mooeraudio.com`.
