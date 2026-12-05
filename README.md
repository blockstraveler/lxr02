# Tincture: drum synthesizer plugin (VST3 / AU)

Tincture is a six-voice drum synthesizer plugin for macOS (VST3, Audio Unit and a standalone app).
Its sound engine is the **open-source firmware of the Erica Synths LXR-02**, compiled for desktop and
otherwise unchanged, so it sounds like the hardware's synthesis engine.

> **Not an official product.** Tincture is an independent, modified version of the GPL-3.0 LXR
> firmware. It is not made, endorsed or supported by Erica Synths. "Erica Synths", "LXR" and
> "LXR-02" are trademarks of Erica Synths. They are used here only to truthfully say where the
> engine comes from. The hardware design and front panel are not part of this project.

## What's in the plugin

* All six voices from the firmware: three drum voices, snare, cymbal/clap and hi-hat (closed and open).
  The engine code includes oscillators, FM, transient "click" samples, filters, envelopes, LFOs,
  velocity modulation, per-voice drive and sample-rate reduction, and the FX bus.
* 233 automatable parameters. They are generated from the firmware's own parameter tables
  (`tools/gen_params.py`), with the same value ranges and menu options. Defaults come from the
  firmware's init kit.
* **Multichannel out:** a Main stereo output plus optional stereo buses for *Out 2* and one per voice
  (Drum 1, Drum 2, Drum 3, Snare, Cymbal, Hi-hat). Enable them in your DAW's multi-output mode.
  When a voice's own output is enabled, that voice leaves the main mix (and the FX bus) and plays
  on its own output. The *Output* parameter on each voice's Mixer panel still routes voices
  between Main, Out 2 and the FX bus, just like the hardware.
* Several instances can run in one project. The firmware keeps its state in global variables,
  so each instance keeps its own copy of the engine's memory, and the copies are swapped while
  rendering (`engine/shim/host_sections.h`).

### MIDI

| Input | Plays |
|---|---|
| Channel 1, *GM drum keys* (default) | 36 kick → Drum 1, 41/43/45/47 → Drum 2, 48/50 → Drum 3, 37/38/40 → Snare, 39/49/51… → Cymbal, 42/44 → closed hat, 46 → open hat |
| Channel 1, *C1 upward* | C1–F#1 (36–42) → the seven voices in order |
| Channels 2–8 | voices 1–7, with the key setting the pitch (like the per-voice MIDI channels on the hardware) |

The engine runs at the firmware's native 44.14 kHz in 64-sample blocks, the same as the hardware,
and is resampled to the host's sample rate.

## Building

Requires CMake ≥ 3.22, Ninja and **clang** (Xcode on macOS). JUCE 8 is a git submodule.

```sh
git clone --recursive https://github.com/blockstraveler/lxr02.git
cd lxr02
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"
cmake --build build --target Tincture_VST3 Tincture_AU Tincture_Standalone
ctest --test-dir build --output-on-failure
```

The bundles are written to `build/Tincture_artefacts/Release/{VST3,AU,Standalone}`.
On Linux, configure with `-DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++`. The VST3 and
the tests build there too.

## Code signing and notarization (GitHub Actions)

`.github/workflows/build.yml` builds a universal (arm64 + x86_64) binary on a macOS runner and runs
the tests and `auval`. It signs the VST3, AU and app with your **Developer ID Application**
certificate (hardened runtime, secure timestamp), notarizes them with an App Store Connect API key,
staples the tickets, and uploads zips plus an (unsigned) `.pkg` installer as the `Tincture-macOS`
build artifact. Signing and notarizing are done by `scripts/ci-codesign.sh` and
`scripts/ci-notarize.sh`, the same scripts and secret names as the other plug-in repositories.

**Never commit certificates or private keys.** Add them as repository secrets instead
(*Settings → Secrets and variables → Actions*):

| Secret | Value |
|---|---|
| `MACOS_CERT_P12` | your **Developer ID Application** certificate + private key, exported from Keychain Access as `.p12`, then `base64 -i cert.p12 \| pbcopy` |
| `MACOS_CERT_PASSWORD` | the password you set when exporting that `.p12` |
| `NOTARY_KEY_P8` | your App Store Connect API key (`AuthKey_XXXXXXXXXX.p8`) as base64: `base64 -i AuthKey_XXXXXXXXXX.p8 \| pbcopy` |
| `NOTARY_KEY_ID` | that key's ID (the `XXXXXXXXXX` part) |
| `NOTARY_ISSUER_ID` | the Issuer ID shown above the key list in App Store Connect → Users and Access → Integrations |

Without the certificate secrets the workflow still builds and tests, but the bundles are only
ad-hoc signed; without the notary secrets they are signed but not notarized.
`packaging/sign_and_package.sh` can still sign locally with `APP_IDENTITY` set (see its header).

## Repository layout

```
engine/firmware/   LXR firmware sources used by the engine (GPL-3.0, from erica-synths/lxr-desktop-app,
                   commit in UPSTREAM_COMMIT). Host-specific changes are marked "HOST PORT".
engine/shim/       stand-ins for the STM32 HAL / CMSIS headers and DSP intrinsics
engine/host/       desktop glue: init, kit loading, rendering, state snapshots, stubs for UI/sequencer
plugin/Source/     JUCE processor and editor; ParamTable.h is generated
plugin/Tests/      headless plugin tests
tools/gen_params.py  regenerates ParamTable.h from the firmware sources
```

## Not included (yet)

The hardware's step sequencer, pattern/song modes, kit morphing and SD-card kit/sample loading are not
ported. Your DAW does the sequencing, and kits are saved with the plugin state.

## Licence

GNU General Public License v3.0 only. See [LICENSE](LICENSE) and the firmware's additional terms in
[engine/firmware/NOTICE.md](engine/firmware/NOTICE.md).

JUCE 8 is used under its open-source licence, the GNU AGPL v3. GPLv3 section 13 explicitly allows
combining GPLv3 code (the firmware and this project) with AGPLv3 code (JUCE). Each part keeps its
own licence, and the combined plugin is distributed with its complete source code.
Anyone you distribute binaries to is entitled to the complete corresponding source (this repository).
