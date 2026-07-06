# NeuralDouble

**Mono-to-Stereo Guitar Doubler — VST3 Audio Plugin**

NeuralDouble takes a single mono guitar track and synthesizes a true stereo double take in real time. Unlike chorus or haas-effect plugins, the clone channel is engineered to behave like a second human performance: non-periodic timing drift, organic micro-pitch variance, spectral phase decorrelation, and per-instance procedural seeding so every plugin instance in a session sounds distinct.

---

## Features

- **Brownian Random-Walk Modulation** — Timing drift and micro-pitch variance are driven by two independent velocity-based random walks that fire at seed-unique random intervals. No cyclical LFO artifacts. No chorus. No predictable pattern.
- **Spectral Phase Decorrelation** — Six cascaded first-order all-pass filters rotate individual harmonic phases, ensuring the L+R sum collapses to clean mono without comb filtering.
- **Mono Low-End Crossover** — An internal M/S matrix applies a steep 24 dB/oct HPF to the Side channel. Everything below the crossover frequency is locked to absolute phase-coherent mono — your bass never gets smeared.
- **Transient Decoupler** — A look-ahead envelope follower dips the clone's attack on detected transients, replicating how a second guitarist's pick timing naturally lags the leader.
- **Gate / Room Engine** — Negative values gate the clone to silence during quiet passages; positive values synthesize a natural room-ambience tail.
- **Stereo Position Control** — Shifts the clone's mid/high content and micro-delays across the soundstage while leaving the mono low-end crossover unaffected.
- **Per-Instance Seeding** — Every plugin instance auto-generates a unique mathematical seed. Stack two instances and they drift on entirely separate trajectories.

---

## Controls

| Parameter | Range | Default | Description |
|---|---|---|---|
| **Input Mode** | Electric / Acoustic | Electric | Optimizes transient detection thresholds for high-gain electric vs. complex acoustic strumming |
| **Mono Xover** | 20 – 250 Hz | 120 Hz | Crossover frequency below which the side channel collapses to mono |
| **Smoothing** | 0 – 100 % | 50 % | Timing tightness. 0 % = loose human feel (up to 20 ms drift). 100 % = nearly locked (≤ 1 ms) |
| **Gate / Room** | −100 – +100 % | 0 % | Negative: noise gate on clone during silences. Positive: room ambience decay tail |
| **Position** | −100 – +100 % | 0 % | Soundstage placement of the clone (mid/high content only; low-end mono crossover is exempt) |

---

## Requirements

- **macOS** (tested on macOS 12+)
- **JUCE** 7 or later — expected at `../JUCE` relative to this project directory
- **CMake** 3.22+
- **Clang** (ships with Xcode Command Line Tools) or any C++17-capable compiler
- A VST3-compatible DAW (REAPER, Logic Pro, Studio One, Ableton Live, etc.)

> The build does **not** require Xcode.app — Command Line Tools alone are sufficient.

---

## Building

```bash
# 1. Clone the repository
git clone git@github.com:ggibson1988-cyber/NeuralDouble.git
cd NeuralDouble

# 2. Ensure JUCE is at the sibling path the CMakeLists expects
#    If JUCE is elsewhere, edit the add_subdirectory() line in CMakeLists.txt
ls ../JUCE   # should exist

# 3. Configure (first run compiles juceaide — takes ~2 min)
cmake -B build -DCMAKE_BUILD_TYPE=Release

# 4. Build and auto-install to ~/Library/Audio/Plug-Ins/VST3/
cmake --build build -j$(sysctl -n hw.logicalcpu)
```

After a successful build the plugin is automatically copied to:

```
~/Library/Audio/Plug-Ins/VST3/NeuralDouble.vst3
```

Rescan plugins in your DAW and **NeuralDouble** will appear under vendor **NeuralDouble**.

---

## Project Structure

```
NeuralDouble/
├── Source/
│   ├── PluginProcessor.h       # DSP state, BrownianWalk structs, biquad/all-pass helpers
│   ├── PluginProcessor.cpp     # Full DSP pipeline + APVTS parameter layout
│   ├── PluginEditor.h          # Custom LookAndFeel (dark theme, amber/cyan accents)
│   └── PluginEditor.cpp        # UI layout, rotary knobs, combo box
├── CMakeLists.txt              # CMake build system (JUCE native API)
├── NeuralDouble.jucer          # Projucer project file (alternative entry point)
└── Claude.md                   # Architecture spec and development rules
```

---

## DSP Architecture

```
Mono Input
    │
    ├──────────────────────────────────────────────────► Left Output (dry, untouched)
    │
    ▼
Fractional Delay Line  ◄── Brownian Walk (timing drift 0–20 ms)
    │                  ◄── Brownian Walk (pitch variance 0–12 cents)
    ▼
Transient Gain Shaper  ◄── Envelope follower delta
    │
    ▼
6-Stage All-Pass Network  (phase decorrelation, seed-unique coefficients)
    │
    ▼
Gate / Room Engine
    │
    ▼
M/S Encode ──► Side HPF (24 dB/oct @ monoCrossover) ──► Position Pan ──► M/S Decode
    │
    ▼
Right Output (clone)
```

The left channel is always the pristine mono input. The right channel is the fully processed clone. The M/S matrix at the output stage ensures low frequencies below the Mono Xover frequency are always summed to mono in both channels simultaneously.

---

## License

MIT License — see [LICENSE](LICENSE) for details.
