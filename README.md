# Winamp Classic Equalizer

Ten-band graphic equalizer modeled on Winamp's classic Equalizer window as a VST3 plugin, reproducing the 275 x 116 interface, spline response graph, Windowshade mode, skin loading, `.eqf` presets, and both Winamp EQ DSP engines.

[Download latest release](https://github.com/alanmarcero/winamp-classic-equalizer-vst/releases/latest) | [Install with OpenVST Manager](https://github.com/alanmarcero/alan-m-OpenVSTManager-releases/releases/latest) | [All plugins](https://alanmarcero.com/plugins)

![Winamp Classic Equalizer VST3 editor](docs/screenshots/preview.png)

## Features

- Two selectable Winamp EQ DSP engines:
  - 4Front EQ10 (default): 10 cascaded resonator bands (`Q = 1.41`, asymmetric `Q * 2.0` boost and `Q * 0.5` cut) with Winamp's per-channel dynamic peak limiter (`0.930` threshold, `700 ms` release).
  - Constant-Q EQ (`benskiQ`): 10 cascaded peaking biquads (`Q = 1.41`) using a bilinear transform with frequency pre-warping and optional peak limiter protection.
- Two selectable 10-band frequency tables:
  - Winamp bands: `70, 180, 320, 600, 1000, 3000, 6000, 12000, 14000, 16000 Hz`.
  - ISO standard bands: `31, 62, 125, 250, 500, 1000, 2000, 4000, 8000, 16000 Hz`.
- Preamp and 10 band sliders following Winamp's 64-step asymmetric -12 to +12 dB curve (`0..63`, centered at `31 = 0 dB`) with center-snap detent, cross-band drag sweep, and `+12 dB` / `0 dB` / `-12 dB` quick set targets.
- 18 built-in classic Winamp presets (Classical, Club, Dance, Flat, Full Bass, Full Bass & Treble, Full Treble, Laptop speakers/headphones, Large hall, Live, Party, Pop, Reggae, Rock, Ska, Soft, Soft Rock, Techno), user presets, binary `.eqf` / `Winamp.q1` import, and single-preset `.eqf` export.
- Classic 275 x 116 UI with 113 x 19 Kochanek-Bartels spline graph, ON and AUTO toggles, Windowshade mode (275 x 14), custom `eqmain.bmp` Winamp skin loading, integer zoom from 1x to 5x (default 2x), and Right/Alt-click parameter locking.
- Host automation and full DAW session state recall for EQ type, frequency layout, limiter toggle, ON/AUTO switches, preamp, and all 10 bands.

## Installation

Recommended: install and keep the plugin updated with [OpenVST Manager](https://github.com/alanmarcero/alan-m-OpenVSTManager-releases/releases/latest).

Manual install on Windows x64:

1. Download `WinampClassicEqualizer-VST3-Windows.zip` from the [latest release](https://github.com/alanmarcero/winamp-classic-equalizer-vst/releases/latest).
2. Extract `Winamp Classic Equalizer.vst3` into `C:\Program Files\Common Files\VST3\`.
3. Rescan VST3 plugins in your DAW.

Standard VST3 folders if installing on other platforms:

| Platform | Format | Default folder |
| --- | --- | --- |
| Windows | VST3 | `C:\Program Files\Common Files\VST3\` |
| macOS | VST3 | `~/Library/Audio/Plug-Ins/VST3/` |
| Linux | VST3 | `~/.vst3/` |

## Formats and platforms

| Platform | CMake target | Prebuilt GitHub release |
| --- | --- | --- |
| Windows x64 | VST3, Standalone | `WinampClassicEqualizer-VST3-Windows.zip` |
| macOS | VST3, Standalone | Build from source |
| Linux | VST3, Standalone | Build from source |

All plugins in this suite are in beta. macOS and Linux release builds are not kept up to date yet, so the Windows x64 build is the current prebuilt download. Features and UI layouts can change between releases.

## Build from source

Requires CMake 3.22 or newer and a C++20 compiler. CMake fetches JUCE 8.0.9 and Catch2 v3.9.1 automatically via `FetchContent`.

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

To build and test only the `classic_eq_core` library without JUCE:

```sh
cmake -B build-core -DCMAKE_BUILD_TYPE=Release -DWCE_BUILD_PLUGIN=OFF
cmake --build build-core --parallel
ctest --test-dir build-core --output-on-failure
```

## Provenance and private use notice

This plugin is an independent C++20 redevelopment of Winamp's classic equalizer that does not redistribute Winamp source code. The Winamp source release (mirrored at [alexfreud/winamp](https://github.com/alexfreud/winamp), branch `community`, commit `0954e03`) was used strictly as a behavioral reference for `eq10dsp`, `benskiQ`, `In.cpp`, `Eq.cpp`, `Equi.cpp`, `draw_eq.cpp`, `plush/SPLINE.C`, and `WinampAttributes.cpp`.

Intended for private use only. JUCE and Catch2 remain under their respective licenses.
