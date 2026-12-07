# CORE//SYNTH

CORE//SYNTH is a JUCE-based, MIDI-playable VST3 instrument by Edgars Dzenis. The Sound page presents five adjacent oscillator modules—Wavetable, Sampler, Granular, Gravity, and Bass/Sub—alongside an independently routable multimode filter.

## Build

Requirements: CMake 3.22 or newer, Git, and a C++17 compiler (Visual Studio 2022 or newer on Windows; Xcode command-line tools on macOS). JUCE 8.0.4 is fetched by CMake.

```powershell
cmake -S . -B build
cmake --build build --config Release --target CoreSynth_VST3
```

The VST3 bundle is written under `build/CoreSynth_artefacts/`. The matching standalone target can be built with `--target CoreSynth_Standalone`.

## Sound modules

- Each oscillator slot has independent level, pitch, pan, phase, and filter-send controls. The five default modules are shown side by side; the strip scrolls when the rack is expanded.
- Wavetable provides wavetable position, warp, unison, detune, and stereo spread.
- Sampler loads audio files, offers start/end bounds and one-shot or loop playback, and follows MIDI pitch with C4 as its root.
- Granular uses the loaded sample with adjustable grain size, density, and playback position.
- Gravity retains the particle-based oscillator and exposes pull, chaos, brightness, and swirl controls.
- Bass/Sub provides sine, triangle, saw, and square waveforms.
- The filter supports low-pass, band-pass, high-pass, and notch modes, with cutoff, resonance, drive, key tracking, a live response graph, and a parallel dry/filter path. Each oscillator has its own filter-send switch.
- Decoded samples are immutable while audio is running. To keep pointer transfer real-time safe, replaced buffers are retained until the plugin instance closes; the total retained sample memory is capped at 128 MiB per instance and each loaded file is limited to 120 seconds.

## Other features

- MIDI note input, polyphonic audio output, and a master level.
- Master volume control and a basic factory-preset browser.
- Resizable interface with per-module waveform/sample previews, live gravity visualization, and parameter-driven amp/mod envelope displays.
- JUCE AudioProcessorValueTreeState serialization for saving and restoring plugin state with a host project.
- CORE//SYNTH identity and an About screen crediting Edgars Dzenis.

## Oscillator rack

The Rack screen manages up to 32 parallel slots. Slots can be added, removed, duplicated, reordered, enabled, and switched among the five source types. The 32-slot ceiling bounds work to at most 320 voice/slot checks per audio block at the engine's 10-voice polyphony limit, and the fixed snapshot queue is capped at 4 KiB. Rack changes are queued as fixed-size snapshots and applied by the audio thread without allocating or taking a lock; the screen distinguishes queued changes from the currently applied audio state and scrolls through the rack. Legacy host projects retain their original Wavetable/Gravity slot mapping.

The GitHub Actions workflow builds Windows and universal macOS VST3 artifacts. Load verification in a DAW requires a compatible VST3 host; no DAW is bundled with this project.
