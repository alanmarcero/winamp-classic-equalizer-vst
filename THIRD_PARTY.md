# Third-Party Software and Attribution

This project is distributed under the **GNU Affero General Public License v3.0 (AGPL-3.0)** (see [LICENSE](LICENSE)).

## Runtime Dependencies

- **JUCE 8.0.9** (`https://github.com/juce-framework/JUCE/tree/8.0.9`) — Dual-licensed under AGPL-3.0 or a commercial JUCE license; used here under **AGPL-3.0**. JUCE bundles third-party libraries including the **Steinberg VST3 SDK** (licensed under **GPL-3.0**), **Independent JPEG Group `jpglib`** (*"this software is based in part on the work of the Independent JPEG Group"*), **zlib**, **libpng**, **FLAC** (BSD-3-Clause), **Ogg Vorbis** (BSD-3-Clause), and **Apple AudioUnit SDK** (Apache-2.0). Full upstream license texts are packaged into `licenses/JUCE/` in release archives by `scripts/package_notices.py`.

## Build & Test Dependencies (Not Distributed in Plugin Binaries)

- **Catch2 v3.9.1** (`https://github.com/catchorg/Catch2/tree/v3.9.1`) — Boost Software License 1.0 (BSL-1.0). Linked into unit test executables only.
- **pluginval v1.0.4** (`https://github.com/Tracktion/pluginval/releases/tag/v1.0.4`) — GPL-3.0. Downloaded ephemerally in CI to validate the VST3 bundle; not bundled in releases.
