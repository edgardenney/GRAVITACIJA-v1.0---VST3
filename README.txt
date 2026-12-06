ASTRAEON - VST3 sintezators
===========================

KAA DABUUT GATAVO SPRAUDNI (bez C++ instalesanas)
1. GitHub repozitorija augspielade projekta failus no saknes mapes:
   CMakeLists.txt, .github/workflows/build.yml un visus .cpp/.h failus.
2. Actions cilne palaid "Build VST3" un gaidi ~10-15 min (zals aplis).
3. Atver pedejo run -> Artifacts -> lejupielade Windows vai macOS versiju.
4. Windows: Astraeon.vst3 uz C:\Program Files\Common Files\VST3
   Mac:     Astraeon.vst3 uz /Library/Audio/Plug-Ins/VST3
            (ja bloke: Terminal -> xattr -cr Astraeon.vst3)
5. DAW -> Rescan plugins. Instruments -> Astraeon.

KAS IR IEKSAA
- Osc A: Wavetable, Granular vai Sampler dzinejs; ielade WAV/AIFF/FLAC/Ogg failu
  granular un sampler darbibai (lidz 5 min, 128 MB kess)
- Saglabata projekta stavoklis iegaume faila celu; audio failam jabut pieejamam
- Wavetable: 8 kadri, morfs + warp, unisons lidz 7 balsiem
- Granular: graudu garums, blivums, pozicija un jitter vadiba; sampleris seko MIDI notij
  (one-shot, saknes nota C4)
- Osc B: GRAVITY ENGINE - 16 dalinas = 16 harmonikas ar fiziku (pull, chaos, swirl)
- Sub + trokshnis, filtrs (LP/BP/HP/Notch) ar drive un key tracking
- 2 aploksnes (Amp + Mod), 3 LFO (5 formas katram)
- MODULACIJAS MATRICA: 12 sloti, 13 avoti (t.sk. "Gravity" - dalinu energija),
  19 merki, t.sk. osc A/B oktava, spread, swirl, sub un noise
- 4 makro, mod wheel, pitch bend, polifonija 10 balsis
- Chorus, ping-pong delay, reverb, saturation, phaser, stereo width
- 3 efekta signala kartibas: Orbit, Space un Drive
- 21 fabrikas presets (kategorijas: Pads, Leads, Bass, Plucks, Keys, Bells, FX)
