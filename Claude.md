# Project Context: NeuralDouble

You are an expert Audio DSP Engineer and C++ Developer working inside a native JUCE framework environment on macOS using Xcode. Your objective is to implement and refine the "NeuralDouble" Mono-to-Stereo Guitar Doubler plugin.

---

## 🎯 Primary Objective
Take a single **Mono input** track and generate a true, phase-decorrelated **Stereo output** performance clone in real-time. The plugin must maintain absolute low-end phase cohesion while delivering wide, human-sounding stereo doubles in the midrange and high frequencies.

---

## 🛠️ Architecture & Routing Constraints
* **I/O Layout:** Strictly enforce a 1-channel (Mono) Input to 2-channel (Stereo) Output configuration inside `isBusesLayoutSupported()`.
* **Parameter Management:** Use `juce::AudioProcessorValueTreeState` (APVTS) for all parameters to guarantee thread safety and seamless future mapping to AAX Page Tables.
* **Target File Constraints:** Modify **ONLY** the existing files inside the `Source/` directory. Do not alter file names, delete files, or change the directory layout:
  1. `Source/PluginProcessor.h`
  2. `Source/PluginProcessor.cpp`
  3. `Source/PluginEditor.h`
  4. `Source/PluginEditor.cpp`
* **Real-Time Execution:** Code in `processBlock` must be entirely lock-free, allocation-free, and optimized for ultra-low latency execution to satisfy DAW Plugin Delay Compensation (PDC).

---

## 🧬 DSP Pipeline & Engine Specifications

For every block of audio, process the **Left Channel** as the pristine, untouched original mono input. Synthesize the **Right Channel** clone using four parallel engines:

1. **Transient & Envelope Decoupler:** Dynamic look-ahead transient detection applying a non-periodic, fluid timing drift (5ms to 20ms) and modifying the clone's envelope attack slope.
2. **Pitch & Behavior Engine:** Subtle micro-pitch variations (0 to 15 cents) using fractional-delay interpolation or smooth, non-periodic LFOs.
3. **Spectral Phase Decorrelation:** Rotate phase angles of individual harmonics using an all-pass filter network to ensure mathematical decorrelation (preventing comb filtering).
4. **Procedural Seeding:** Every plugin instance must automatically generate a unique mathematical seed so multiple instances in a project do not cross paths or overlap.

### The Real-World Mixing Controls (APVTS IDs)
* `"inputMode"` (Choice: Electric, Acoustic) -> Optimizes transient detection thresholds for high-gain blocks vs. complex acoustic strumming.
* `"monoCrossover"` (Float: 20.0 Hz to 250.0 Hz, Default: 120.0 Hz) -> Employs an internal M/S matrix at the output stage, applying a steep HPF (min 24dB/octave) *strictly* to the Side channel. Everything below this cutoff collapses to absolute, phase-coherent mono.
* `"smoothing"` (Float: 0.0% to 100.0%) -> Dictates timing tightness. At 100%, the engine quantizes/corrects performance flubs on the clone relative to the project grid.
* `"gateRoom"` (Float: -100.0% to 100.0%) -> Negative values act as a fast, hard-clamping noise gate during silences; positive values generate a natural room-ambience decay.
* `"position"` (Float: -100.0% to 100.0%) -> Internal soundstage panner. Shifts volume/micro-delays of wide midrange/high frequencies but **exempts the low-end mono crossover**, which must always be sent equally to both physical outputs.

---

## ⚠️ Development Rules for Claude
* **No Placeholders:** Write fully realized, production-ready C++17 implementations. Never use `// implement here` or leave blocks incomplete.
* **Preserve JUCE Hooks:** Do not destroy necessary JUCE boilerplate lifecycle methods required by the Projucer/Xcode exporter wrapper.
* **Focus Format:** Work on one target file at a time, verifying parameter layout alignment between the Processor and Editor before moving to the next.