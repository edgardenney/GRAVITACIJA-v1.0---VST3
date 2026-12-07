CORE//SYNTH - VST3
==================

CORE//SYNTH is a MIDI-playable JUCE instrument by Edgars Dzenis.
Build requirements and commands are documented in README.md.

The VST3 instrument includes five adjacent oscillator modules (Wavetable,
Sampler, Granular, Gravity, and Bass/Sub), MIDI-driven stereo audio, master
volume, factory presets, and host project state save/restore. Each module has
independent controls and a waveform/sample preview. The multimode filter has
per-oscillator sends, a response graph, and parallel dry/filter routing.
CMake fetches JUCE 8.0.4 and the GitHub Actions workflow builds Windows and
universal macOS VST3 artifacts.

The oscillator rack manages up to 32 parallel source slots.
Slots can be added, removed, duplicated, reordered, enabled, and restored with
the host project. The cap bounds work to 320 voice/slot checks per audio block
at 10-voice polyphony; the fixed snapshot queue is capped at 4 KiB. Audio changes
use a bounded queue and are applied without allocating or locking in the audio
callback. The rack UI scrolls through all slots.

Sampler and Granular load audio files off the audio thread. Decoded sample
buffers are immutable and retained until the plugin instance closes for
real-time-safe pointer lifetime. Each plugin instance has a 128 MiB retained
sample-memory cap and a 120-second per-file duration limit.
