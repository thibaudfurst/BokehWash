# BokehWash

An open-source VST3 / AU / LV2 effect for guitars, synths and more!
It attemps recreates the lush, blurred wash of PROGRAM No.40 of a classic Japanese multi-effects unit released in 1989.
The name is a nod to that patch. The chain follows the same block layout as that unit:

```
COMP -> EQ -> [ SYMPHONIC <-> DELAY -> REVERB ]
```

- **Compressor**: threshold, ratio (2:1 / 4:1 / 8:1 / INF:1), attack, output level.
- **EQ**: low shelf, sweepable mid bell (400 Hz to 6.3 kHz), high shelf, each ±15 dB. Uses TPT state-variable filters, so it stays stable under automation.
- **Symphonic**: three-voice modulated-delay chorus that turns a mono input into stereo.
- **Reverb → Delay**: 8-line FDN reverb (0.3–40 s, HF damping, pre-delay) feeding a stereo delay (L/R up to 740 ms).
- **Block order**: MOD > REV or REV > MOD. Each block (COMP, EQ, SYM, REVERB → DELAY) has its own on/off switch.
- **Input / output level**: input gain before COMP (−24 to +12 dB) to drive the chain, and output gain after the last block (−24 to +6 dB).

Zero latency. Supports a mono input (1-in/2-out) or a stereo input (2-in/2-out).

**Platforms:** Windows (x64) is the only platform built and tested so far. The code and
build setup are meant to be cross-platform, but macOS and Linux builds have not been
tried yet. A `.vst3` built on one OS only runs on that OS.

> The default settings come from the original preset's factory table in the unit's manual.
> Reverb HF and pre-delay are the exceptions: the table doesn't list them, so they are our
> own choices. See `Source/BokehWashDefaults.h` for the sources.
>
> As on the hardware, the reverb and delay mixes are dry/wet crossfades. At the default
> 100% reverb mix the Reverb → Delay block outputs only wet signal.

## Building (Windows)

Requirements: Visual Studio 2022+ with the *Desktop development with C++* workload,
CMake ≥ 3.25, Ninja, Git.

Run these from a **Developer PowerShell for VS**, so `cl.exe` is on `PATH`:

```powershell
git submodule update --init --recursive
cmake --preset ninja-release
cmake --build --preset ninja-release
ctest --preset ninja-release
```

Outputs, under `build/ninja-release/BokehWash_artefacts/Release/`:

- `VST3/BokehWash.vst3`
- `Standalone/BokehWash.exe`

Use the `ninja-debug` preset for a debug build.

### Using it in a DAW

BokehWash works in any host that loads VST3 plug-ins.

1. **Install the plug-in.** Copy the whole `BokehWash.vst3` bundle (it is a folder,
   not a single file) to `C:\Program Files\Common Files\VST3`, the standard VST3
   folder on Windows.

   Or skip the copy and add
   `build/ninja-release/BokehWash_artefacts/Release/VST3` to your DAW's list of
   VST3 search folders, which is useful while developing.
2. **Rescan.** Restart the DAW, or run its plug-in scan from the plug-in settings or
   plug-in manager. Some hosts scan the standard VST3 folder automatically at startup.
3. **Insert it.** Add **BokehWash** as an insert effect on a track (mono or stereo).
   With a mono track BokehWash still outputs stereo.

If BokehWash doesn't show up, check that the DAW has VST3 support turned on and isn't
hiding plug-ins that failed an earlier scan. Also check that the DAW and the plug-in
are both 64-bit.

## Licence

BokehWash is licensed under the **GNU AGPLv3** (see `LICENSE`), because it is built
on JUCE 8, whose open-source licence is the AGPLv3. Third-party code:

- [JUCE](https://juce.com) 8: AGPLv3 (git submodule, `external/JUCE`)
- [Catch2](https://github.com/catchorg/Catch2) v3: BSL-1.0, used by the tests only (`external/Catch2`)

"VST" is a trademark of Steinberg Media Technologies GmbH.
