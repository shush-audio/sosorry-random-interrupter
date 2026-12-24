# SoSorry

**Developed by Skey · Shush Audio**

![SoSorry on Windows](docs/sosorry-windows.png)

[Windows x64 downloads and release notes](https://github.com/shush-audio/sosorry-random-interrupter/releases)

A playful generator plug-in: it sprinkles **noise bursts, vinyl crackles and one-shot
samples** into your signal at random times — freely, on the beat grid, or as a Poisson
process. Built on [iPlug2](https://github.com/iPlug2/iPlug2), shipping as **VST3 + CLAP**
with a standalone app for debugging.

The UI is an "AI assistant gone wrong" paper collage: a robot whose **eyes follow your
mouse**, a chat bubble that comments on what it just did (with a **CHAT mute** switch),
and a token-receipt timeline that overlays the **beat grid in SYNC mode**. All parameter
labels stay standard audio terminology — the personality lives in the characters, not
in the controls.

## Trigger modes

| Mode | Behaviour |
|---|---|
| **FREE** | Uniform random interval between `MIN` and `MAX` ms |
| **SYNC** | Fires on host-transport grid points (`GRID`) with probability `PROB`; loop-aware, sample-accurate |
| **POISSON** | Exponential inter-arrival times at `DENSITY` events/s, with `CLUSTER` burst tendency |

Every event picks a voice by weight: **NOISE** (white/pink/brown, band-limited, shaped
envelope), **CRACKLE** (exp/lin/tri decays, stereo spread), or **SAMPLE** (built-in
"purchase your tracks today" tag, or your own drag-and-drop WAV/AIFF, with pitch
scatter, reverse probability and random start offset).

Output stage: dry always passes; `MIX` sets event level, `GAIN` trims, and an optional
**LIMITER** (tanh soft clip, `DRIVE`) keeps peaks civilized.

## Determinism

A seeded xoshiro256\*\* PRNG drives scheduling and per-voice randomness in separate
streams. With the same seed and settings the output is **bit-identical regardless of
host block size** (verified 128 vs 512). `ROLL` re-seeds, `LCK` freezes the seed.

## Parameters (37)

| Group | Parameters |
|---|---|
| Trigger | Mode, Interval Min/Max (ms), Grid, Probability (%), Density (/s), Cluster (%), Cooldown (ms), Voices, Seed, Seed Lock |
| Weights | Noise / Crackle / Sample (%) |
| Noise | Type, Cutoff Min/Max (Hz), Length Min/Max (ms), Gain Min/Max (dB) |
| Crackle | Shape, Length Min/Max (ms), Gain Min/Max (dB), Pan Spread (%) |
| Sample | Pitch Range (st), Reverse Prob (%), Random Start, Gain Min/Max (dB) |
| Output | Mix (%), Gain (dB), Limiter, Drive |
| UI | Chat Mute |

Factory presets include **Init**, **Ambient Drift**, **Rhythmic Glitch**, **Parrot
Mode**, **Poisson Static**, **Glitch Test Card**, and **Broken Toy Keys**.
Factory preset changes retain the current language, chat setting and sample pool.

Five more presets highlight specific parts of the engine:

| Preset | What to listen for |
| --- | --- |
| Dust Between Beats | Short stereo crackles on a sixteenth-note triplet grid when the host transport is running. |
| Underwater Radio | Long, low-passed brown-noise bursts. |
| Reverse Cameo | Reversed clips from the current sample pool with up to an octave of pitch variation. |
| Pocket Signals | Clustered short pulses whose pitch follows the Hirajoshi scale, with occasional crackles. |
| Many Small Apologies | A dense Poisson mix of all four sources with partial reverse and random sample starts. |

On Windows, changing the language or resizing from the zoom menu or corner
grip saves the choice in `%LOCALAPPDATA%\SoSorry\editor.ini`. A saved DAW
project can still restore its own language. Click the robot for a reaction.

## Sample card

Choose **Library** to add a built-in clip to the current pool on Windows.
The packaged Windows release groups eight meme clips and the built-in Tag
under Voices, Impacts and Effects. The public source build includes the Tag.
A new instance starts with only the Tag. **Import** opens a file
picker and accepts dropped WAV or uncompressed AIFF files. Use the pool arrows
to select a clip, drag its waveform handles to trim playback, and use **Play**
to preview it. The project stores the active clips and their trim regions.
The pool holds up to 16 entries, 10 seconds per clip, and 60 seconds total.

SoSorry is developed by **Skey** and published as **Shush Audio**.

## Build

The current release targets Windows x64. Use Git, PowerShell, CMake,
Visual Studio 2019 or 2022 C++ Build Tools and the Windows SDK.
NSIS is required to generate the installer. The build and packaging scripts
can also use portable CMake and NSIS installations under `.tools/`.

```powershell
./scripts/bootstrap-windows.ps1
./scripts/build-windows.ps1 -Package
```

The bootstrap script fetches pinned iPlug2, VST3 and CLAP dependencies and applies
the Windows CLAP and application icon patch. The public source builds without
the separately distributed WAVs. A release maintainer who has those assets can
build the full library using `./scripts/build-windows.ps1 -BundleMemeSamples -Package`.

The Windows build embeds its images, fonts and any bundled library WAVs in
all three binaries. It uses the static C++ runtime and keeps outputs
under `build-windows/out/`. The installer and portable ZIP archives are written
to `dist/`. Building does not deploy into DAW plugin directories.

The installer requests administrator privileges for the all-users installation.
On a standard Windows installation, the defaults are:

| Component | Default |
| --- | --- |
| Standalone | `C:\Program Files\Shush Audio\SoSorry` |
| VST3 | `C:\Program Files\Common Files\VST3\Shush Audio` |
| CLAP | `C:\Program Files\Common Files\CLAP\Shush Audio` |

The installer supports selectable components and custom folders on first install.
Uninstall the earlier per-user release before installing this one. To move an
existing system installation to a different folder, uninstall it first. The
standalone audio settings remain in the user's local app-data directory.
Use the UI zoom selector or drag the bottom-right corner (75–175%) to resize the editor.

### Windows release signing

The default package command produces files marked `unsigned` for testing. For
a signed release, use a trusted code-signing certificate with an accessible
private key in the Windows certificate store. Pass its public thumbprint:

```powershell
./scripts/build-windows.ps1
./scripts/package-windows.ps1 -Sign -CertificateThumbprint '<thumbprint>'
```

The signing script also accepts `SOSORRY_SIGNING_THUMBPRINT`,
`-MachineCertificateStore`, `-TimestampUrl`, and `-SignTool`. It signs staged
binaries, signs the uninstaller during NSIS compilation, then signs the setup
EXE. It checks the Authenticode signature and timestamp before exporting any
signed package. Windows shows the certificate's verified identity as the
publisher in the elevation dialog.

Linux and macOS sources and their historical validation remain in the repository.

## Tests & validation

```powershell
ctest --test-dir build-windows -C Release --output-on-failure
```

Full results and the issues fixed along the way: [`docs/validation.md`](docs/validation.md).

Verified on Linux (x86_64):

- **pluginval v1.0.4, strictness 10** — SUCCESS, zero warnings
- **clap-validator 0.4.1** — 36 passed / 0 failed / 0 warnings (8 skipped: note-ports/GUI not applicable)
- Minimal VST3 & CLAP smoke hosts — process, state round-trip (byte-exact, user sample
  embedded), bypass bit-transparency, preset recall
- **CPU audit** — ~25 ns/frame ≈ **0.12 % realtime CPU** per instance at 48 kHz,
  **zero allocations** on the audio thread in steady state (malloc interposition),
  block sizes 64–1024, all three modes

Host matrix: **Reaper 7.86 (Linux) verified** — VST3 and CLAP render bit-identical
output (`tests/reaper_smoke.lua`, evidence in `demo/`). Bitwig / Live on real desktops
is tracked separately.

## v1.1 additions

- **One panel and the dice**: all sound modules open together. The compact Roll
  button in Trigger randomizes sound parameters while keeping the limiter and
  output safety caps in place. Seed Lock keeps the current seed. Undo and Redo
  step through up to 32 rolls for the current instance. Rolling after Undo
  starts a new branch. Language, chat and sample-pool contents stay unchanged.
  The legacy view parameter remains in saved states for compatibility.
- **TONE source**: fourth event type with sine/tri/saw/square/pulse/random waveforms,
  scale-quantized pitch (root + octave range + 12-key mask, 8 scale presets + custom),
  and a PULSE style for short hard-gated high-band glitch bursts with extreme pan.
- **Per-source enable switches** on all four cards (off = effective weight zero,
  card dims; weights preserved).
- **Sample pool**: multiple samples, uniform random pick per event, per-entry playback
  region selectable by dragging handles on the retained waveform preview; the built-in
  tag is just default content and can be removed/replaced; pool embedded in state.
- **EN / 中文 and UI zoom**: the footer holds both controls. Display headings use
  Patrick Hand, numeric readouts use Roboto, and Chinese uses a subset of LXGW
  WenKai (all open fonts). Host parameter and preset names stay English.
- Window widened to 910×480; four-column event cards; four-color token timeline.
- 12 factory presets, including *Glitch Test Card* and *Broken Toy Keys*.

## License

SoSorry's own code is **MIT** (see `LICENSE`). Third-party components keep their own
licenses:

| Component | License |
|---|---|
| iPlug2 / WDL | zlib-style (permissive) |
| dr_wav | public domain / MIT-0 |
| NanoVG / NanoSVG | zlib |
| stb | public domain / MIT |
| Roboto font | Apache 2.0 |
| Patrick Hand, Space Mono fonts | SIL OFL 1.1 |
| LXGW WenKai (subsetted, renamed "SoSorry Zh") | SIL OFL 1.1 (`resources/fonts/OFL-LXGWWenKai.txt`) |
| Paper & grain textures | procedurally generated for this project (CC0) |

The built-in "purchase your tracks today" tag was supplied by the project owner.
