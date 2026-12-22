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

### Character and variance

Two knobs in the header add analog-style behaviour. Both are automatable, saved with the project and
**0 % by default, where the output is bit-identical to the original engine.**

* **Character:** each voice's oscillator pitch drifts slowly and independently (a mean-reverting
  random walk, about ±5 cents at 100 % over tens of seconds), and so does its filter cutoff (about
  ±6 %). All outputs also pass through a gentle, slightly asymmetric soft-saturation stage, with
  unity gain for quiet signals and rounder peaks on loud hits, followed by a DC blocker.
* **Variance:** every hit gets its own small random offset of pitch (up to ±18 cents), filter cutoff
  (up to ±10 %) and level (up to ±1.5 dB), so repeated hits are never identical. Small offsets are
  more likely than large ones.

Each plugin instance gets its own random seed, so two instances don't drift in step.

### Oversampling

The **Oversampling** menu in the header (*Off*, *2x*, *4x*; automatable, saved with the project)
runs each voice's per-sample DSP at 2× or 4× the engine rate: the oscillators, FM, click transients,
filter, amp and drive. Each voice then goes through a 10th/11th-order elliptic decimation filter
(flat to 19.5 kHz, at least 96 dB down where aliases would land in the audible band) before the
mixer. Envelopes, LFOs, modulation, the sample-rate reducer, the mixer and the FX bus stay at the
native rate and block timing, so the timing, the delay and the reverb don't change.

* *Off* (the default) is bit-identical to the engine without oversampling, so it sounds like the hardware.
* With it on, kicks and toms keep their pitch, envelopes and level (within about 0.1 dB). The
  FM-heavy hi-hats and cymbals lose the aliasing that's part of their hardware sound. They come out
  cleaner and darker, and the hats are about 4–6 dB quieter.
* The decimation filter adds about 2 samples of group delay (≈45 µs), which isn't reported as latency.
* CPU cost is small: about 2× (2x) or 4× (4x) the engine's own cost.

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
tools/gen_os_filters.py  designs the oversampling decimation filters (needs scipy)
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
