# SoSorry user guide

[English](../README.md) · [简体中文](../README.zh-CN.md)

## Windows installation

The installer requests administrator privileges for the all-users installation.
The table shows the default Windows folders.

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

## Trigger modes

| Mode | Behaviour |
|---|---|
| **FREE** | Uniform random interval between `MIN` and `MAX` ms |
| **SYNC** | Fires on host-transport grid points (`GRID`) with probability `PROB`; loop-aware, sample-accurate |
| **POISSON** | Exponential inter-arrival times at `DENSITY` events/s, with `CLUSTER` burst tendency |

Every event picks a voice by weight: **NOISE** (white/pink/brown, band-limited, shaped
envelope), **CRACKLE** (exp/lin/tri decays, stereo spread), **SAMPLE** (built-in
"purchase your tracks today" tag, or your own drag-and-drop WAV/AIFF, with pitch
scatter, reverse probability and random start offset), or **TONE** (scale-quantized notes or short glitch pulses).

Output stage: dry always passes; `MIX` sets event level, `GAIN` trims, and an optional
**LIMITER** (tanh soft clip, `DRIVE`) keeps peaks civilized.

## Determinism

A seeded xoshiro256\*\* PRNG drives scheduling and per-voice randomness in separate
streams. With the same seed and settings the output is **bit-identical regardless of
host block size** (verified 128 vs 512). Roll changes the seed when Seed Lock is off.

## Parameter groups

| Group | Parameters |
|---|---|
| Trigger | Mode, Interval Min/Max (ms), Grid, Probability (%), Density (/s), Cluster (%), Cooldown (ms), Voices, Seed, Seed Lock |
| Weights | Noise / Crackle / Sample / Tone (%) |
| Noise | Type, Cutoff Min/Max (Hz), Length Min/Max (ms), Gain Min/Max (dB) |
| Crackle | Shape, Length Min/Max (ms), Gain Min/Max (dB), Pan Spread (%) |
| Sample | Pitch Range (st), Reverse Prob (%), Random Start, Gain Min/Max (dB) |
| Tone | Wave, Pulse, Edge, Follow Scale, Root, Octave range, Scale, Note mask, Length and Gain ranges |
| Output | Mix (%), Gain (dB), Limiter, Drive |
| UI | Chat Mute, Language |

Factory presets include **Init**, **Ambient Drift**, **Rhythmic Glitch**, **Parrot
Mode**, **Poisson Static**, **Glitch Test Card**, and **Broken Toy Keys**.
Factory preset changes retain the current language, chat setting and sample pool.

Five more presets highlight specific parts of the engine.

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
