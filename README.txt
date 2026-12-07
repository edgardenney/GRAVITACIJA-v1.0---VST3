CORE//SYNTH - VST3
==================

CORE//SYNTH is a MIDI-playable JUCE instrument by Edgars Dzenis.
Build requirements and commands are documented in README.md.

The VST3 instrument includes the existing wavetable and gravity oscillators,
stereo audio output, master volume, factory presets, and host project state
save/restore. CMake fetches JUCE 8.0.4 and the GitHub Actions workflow builds
Windows and universal macOS VST3 artifacts.
The resizable interface includes live gravity and wavetable displays plus
envelope previews that follow the amp and modulation controls.

The oscillator rack manages up to 32 parallel wavetable or gravity slots.
Slots can be added, removed, duplicated, reordered, enabled, and restored with
the host project. The cap bounds work to 320 voice/slot checks per audio block
at 10-voice polyphony; the fixed snapshot queue is capped at 4 KiB. Audio changes
use a bounded queue and are applied without allocating or locking in the audio
callback. The rack UI scrolls through all slots.
