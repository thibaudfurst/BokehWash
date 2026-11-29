# BokehWash

An open-source VST3 / AU / LV2 effect for guitars, synths and more!
It attempts to recreate the lush, blurred wash of PROGRAM No.40 of a classic Japanese multi-effects unit released in 1989.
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

**Platforms and formats:**

| Platform | Formats |
|---|---|
| Windows (x64) | VST3, Standalone |
| macOS 11+ (universal: Apple Silicon and Intel) | VST3, AU, Standalone |
| Linux (x64) | VST3, LV2, Standalone |

Windows is the platform tested in a DAW so far. The macOS and Linux builds are built and
unit-tested on CI (macOS on the latest GitHub runner, Linux on Ubuntu 24.04). A plug-in
built on one OS only runs on that OS. The Linux package is built against Ubuntu 24.04's
glibc, so on an older distribution build it from source.

## Downloads

Ready-built packages for the three platforms are attached to each
[GitHub Release](https://github.com/thibaudfurst/BokehWash/releases). Each package has an
`INSTALL.txt`. Builds of every commit are also available as artifacts on the
[Actions](https://github.com/thibaudfurst/BokehWash/actions) page.

| Package | Contents |
|---|---|
| `BokehWash-<version>-windows-x64.zip` | `BokehWash.vst3`, `BokehWash.exe` |
| `BokehWash-<version>-macos-universal.zip` | `BokehWash.vst3`, `BokehWash.component` (AU), `BokehWash.app` |
| `BokehWash-<version>-linux-x64.tar.gz` | `BokehWash.vst3`, `BokehWash.lv2`, `BokehWash` (Standalone) |

The macOS build is not signed or notarized yet, so Gatekeeper blocks it at first. After
copying, clear the quarantine flag once for each bundle you installed:

```sh
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/BokehWash.vst3
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/BokehWash.component
xattr -dr com.apple.quarantine /Applications/BokehWash.app
```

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
```

Outputs, under `build/ninja-release/BokehWash_artefacts/Release/`:

- `VST3/BokehWash.vst3`
- `Standalone/BokehWash.exe`

Use the `ninja-debug` preset for a debug build.

## Building (macOS)

Requirements: Xcode or its Command Line Tools (`xcode-select --install`), CMake ≥ 3.25,
Ninja (`brew install cmake ninja`), Git.

```sh
git submodule update --init --recursive
cmake --preset ninja-release -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0
cmake --build --preset ninja-release
```

This is what CI runs: a universal binary (Apple Silicon and Intel) for macOS 11 and later.
Drop the two `-D` options for a faster build for your Mac's own architecture only.

Outputs, under `build/ninja-release/BokehWash_artefacts/Release/`:

- `VST3/BokehWash.vst3`
- `AU/BokehWash.component`
- `Standalone/BokehWash.app`

A local build is ad-hoc signed by the linker and isn't quarantined, so it runs without the
`xattr` step. To check the AU, copy it to `~/Library/Audio/Plug-Ins/Components` and run
`auval -a | grep -i bokeh`, then `auval -v` with the type, subtype and manufacturer codes
it prints.

## Building (Linux)

Requirements: GCC or Clang with C++20, CMake ≥ 3.25, Ninja, Git, and JUCE's
dependencies. On Debian / Ubuntu:

```sh
sudo apt install build-essential cmake ninja-build pkg-config libasound2-dev \
  libjack-jackd2-dev libfreetype-dev libfontconfig1-dev libx11-dev libxcomposite-dev \
  libxcursor-dev libxext-dev libxinerama-dev libxrandr-dev libxrender-dev libgl1-mesa-dev
```

(The `libjack-jackd2-dev` package conflicts with PipeWire's JACK on some distributions;
`libjack-dev` works too.) Then build in a normal shell:

```sh
git submodule update --init --recursive
cmake --preset ninja-release
cmake --build --preset ninja-release
```

Outputs, under `build/ninja-release/BokehWash_artefacts/Release/`:

- `VST3/BokehWash.vst3`
- `LV2/BokehWash.lv2`
- `Standalone/BokehWash`

The Standalone app plays through ALSA or JACK (including PipeWire's JACK); pick the
device in its audio settings.

## Continuous integration

`.github/workflows/build.yml` builds, tests and packages all three platforms on every push
and pull request: Windows x64 (MSVC), macOS universal (arm64 + x86_64, deployment target
11.0, with a `lipo` check that every binary holds both architectures) and Linux x64
(Ubuntu 24.04, GCC). Each run uploads one package per platform as an artifact. Pushing a
tag `vX.Y.Z` that matches `project(... VERSION X.Y.Z)` in `CMakeLists.txt` also publishes
the packages as a GitHub Release.

## Using it in a DAW

BokehWash works in any host that loads VST3 plug-ins (or AU on macOS, LV2 on Linux).

1. **Install the plug-in.** Copy the whole bundle (it is a folder, not a single file)
   to the standard folder for its format:

   | | Folder |
   |---|---|
   | Windows VST3 | `C:\Program Files\Common Files\VST3` |
   | macOS VST3 | `~/Library/Audio/Plug-Ins/VST3` |
   | macOS AU | `~/Library/Audio/Plug-Ins/Components` |
   | Linux VST3 | `~/.vst3` |
   | Linux LV2 | `~/.lv2` |

   On macOS you can use `/Library/Audio/Plug-Ins/...` instead to install for all users,
   and on Linux `/usr/lib/vst3` and `/usr/lib/lv2`. The Standalone app needs no install:
   run it from anywhere (on macOS, usually from `/Applications`).

   - **Logic Pro and GarageBand** only load AU: use `BokehWash.component`. If it doesn't
     appear after copying, log out and back in, or run `killall -9 AudioComponentRegistrar`,
     then reopen the host.
   - **Ableton Live on macOS**: also turn on *Use VST3 Plug-in System Folders* in the
     Plug-Ins settings.
   - **Linux hosts** (Reaper, Bitwig, Ardour, Carla): VST3 works in all of them; Ardour
     and Carla also load the LV2.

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
