# Lalapi — Mintleaf Audio instruments

[![Windows build](https://github.com/bluu704/Lalapi/actions/workflows/windows-build.yml/badge.svg)](https://github.com/bluu704/Lalapi/actions/workflows/windows-build.yml)

Four Windows (64-bit) instruments, each as a **VST3 plug-in** and a **Standalone app**:

| Instrument | What it is |
|---|---|
| **LALAPI Voice** | MIDI-played singing / talking voice (Japanese, Korean, English). Talk / Pad / Lyrics modes, keyswitches |
| **LALAPI Guitar** | The same voice driven by an electric guitar (pitch tracking) |
| **UTA Stomp** | Vocal pedal that sings through your own UTAU voicebank (or a built-in voice), guitar or MIDI |
| **Nocturne Piano** | 18 modelled and sampled pianos / keys with an 8-module effects rack |

User guide (Korean): [`packaging/README_KO.txt`](packaging/README_KO.txt)

## Download

Every push to `main` builds the plug-ins on GitHub Actions:
**Actions → Windows build → latest run → Artifacts → `Mintleaf_Audio_Win64`**.
Pushing a tag such as `v1.0.0` also attaches `Mintleaf_Audio_Win64.zip` to a GitHub Release.

Unzip, run `install.bat` (copies the VST3s to `C:\Program Files\Common Files\VST3\Mintleaf Audio` and the
apps to `C:\Program Files\Mintleaf Audio`), then rescan plug-ins in your DAW.

## Building

The CI cross-compiles with MinGW-w64 on Ubuntu, so the binaries are fully static (no runtime DLLs to install).
To build the same way locally (Linux / WSL):

```bash
sudo apt-get install cmake ninja-build mingw-w64 g++-mingw-w64-x86-64-posix
git clone --depth 1 --branch 7.0.12 https://github.com/juce-framework/JUCE.git deps/JUCE
# optional, for ASIO in the standalone apps: unzip https://www.steinberg.net/asiosdk to deps/asiosdk
cmake -S . -B build-win -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-mingw.cmake
cmake --build build-win --target LalapiVoice_All LalapiGuitar_All UtaStomp_All NocturnePiano_All
```

Results: `build-win/<Target>_artefacts/Release/VST3/*.vst3` and `.../Standalone/*.exe`.

If `deps/JUCE` is missing, CMake downloads JUCE 7.0.12 itself. Without `deps/asiosdk` the standalone apps still
work with Windows Audio (WASAPI) and DirectSound, just without the ASIO driver option.

## Layout

```
common/     shared DSP, effects rack, presets, UI widgets, phrase / keyswitch control
voice/      singing engine, lyrics parser (JA / KO / EN), phrase bank, LALAPI Voice & Guitar
utau/       UTAU voicebank loader + PSOLA engine, UTA Stomp
piano/      modal + sampled piano engine, Nocturne Piano
assets/     fonts, CMU pronouncing dictionary, piano samples (from FluidR3 GM)
packaging/  install / uninstall scripts, Korean user guide, third-party licences
tests/      offline render / screenshot / stress harness (Linux, -DMINT_BUILD_TESTS=ON)
```

## License

Copyright (C) 2026 bluu704. This project is free software: you can redistribute it and/or modify it under the
terms of the **GNU General Public License version 3** (see [`LICENSE`](LICENSE)). It comes with no warranty.

## Third-party components

JUCE 7.0.12, Steinberg VST3 SDK, Steinberg ASIO SDK (GPLv3 option, downloaded at build time), CMU Pronouncing
Dictionary (BSD), FluidR3 GM SoundFont (MIT), Carlito font (SIL OFL 1.1). See [`packaging/LICENSES`](packaging/LICENSES).
JUCE, the VST3 SDK and the ASIO SDK are used under their GPLv3 terms, which is why this project is GPLv3 as well.
