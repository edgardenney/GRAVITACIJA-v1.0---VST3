# CORE//SYNTH

CORE//SYNTH is a JUCE-based, MIDI-playable VST3 instrument by Edgars Dzenis. This first build keeps the existing wavetable/gravity oscillator engine, stereo audio path, master level, factory-preset browser, and host state serialization while making the project buildable from its current root-level source files.

## Build

Requirements: CMake 3.22 or newer, Git, and a C++17 compiler (Visual Studio 2022 or newer on Windows; Xcode command-line tools on macOS). JUCE 8.0.4 is fetched by CMake.

```powershell
cmake -S . -B build
cmake --build build --config Release --target CoreSynth_VST3
```

The VST3 bundle is written under `build/CoreSynth_artefacts/`. The matching standalone target can be built with `--target CoreSynth_Standalone`.

## First-build features

- MIDI note input, polyphonic wavetable synthesis, and stereo audio output.
- Master volume control and a basic factory-preset browser.
- Resizable, adaptive interface with live gravity visualization, wavetable preview, and parameter-driven amp/mod envelope displays.
- JUCE AudioProcessorValueTreeState serialization for saving and restoring plugin state with a host project.
- CORE//SYNTH identity and an About screen crediting Edgars Dzenis.

## Oscillator rack

The Rack screen manages up to 32 parallel slots using the existing wavetable and gravity sources. Slots can be added, removed, duplicated, reordered, enabled, and switched between source types. Duplicate slots share their source's existing sound controls; enabled copies sum into the mix. Reordering changes slot layout, not serial signal processing. The 32-slot ceiling bounds work to at most 320 voice/slot checks per audio block at the engine's 10-voice polyphony limit, and the fixed snapshot queue is capped at 4 KiB. Rack changes are queued as fixed-size snapshots and applied by the audio thread without allocating or taking a lock; the screen distinguishes queued changes from the currently applied audio state and scrolls through the rack.

The GitHub Actions workflow builds Windows and universal macOS VST3 artifacts. Load verification in a DAW requires a compatible VST3 host; no DAW is bundled with this project.
