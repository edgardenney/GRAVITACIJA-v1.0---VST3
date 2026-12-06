GRAVITACIJA v1.0 - VST3 sintezators
====================================

KAA DABUUT GATAVO SPRAUDNI (bez C++ instalesanas)
1. GitHub repozitorija DZES VECOS failus (CMakeLists.txt, Source, .github).
2. Augsupielade sis mapes saturu: Add file -> Upload files -> ievelc
   CMakeLists.txt, README.txt un mapes Source un .github.
   (Ja .github neaug: Add file -> Create new file -> nosaukums
    .github/workflows/build.yml un ieliimee faila saturu.)
3. Commit changes -> cilne Actions -> gaidi ~10-15 min (zals aplis).
4. Atver pedejo run -> Artifacts -> lejupielade Windows vai macOS versiju.
5. Windows: Gravitacija.vst3 uz C:\Program Files\Common Files\VST3
   Mac:     Gravitacija.vst3 uz /Library/Audio/Plug-Ins/VST3
            (ja bloke: Terminal -> xattr -cr Gravitacija.vst3)
6. DAW -> Rescan plugins. Instruments -> Gravitacija.

KAS IR IEKSAA
- Osc A: wavetable (8 kadri, morfs + warp), unisons lidz 7 balsiem
- Osc B: GRAVITY ENGINE - 16 dalinas = 16 harmonikas ar fiziku (pull, chaos, swirl)
- Sub + trokshnis, filtrs (LP/BP/HP/Notch) ar drive un key tracking
- 2 aploksnes (Amp + Mod), 2 LFO (5 formas)
- MODULACIJAS MATRICA: 8 sloti, 13 avoti (t.sk. "Gravity" - dalinu energija),
  13 merki
- 4 makro, mod wheel, pitch bend, polifonija 10 balsis
- Chorus, ping-pong delay, reverb
- 21 fabrikas presets (kategorijas: Pads, Leads, Bass, Plucks, Keys, Bells, FX)
