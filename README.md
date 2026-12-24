# SoSorry

**Yet another AI-built audio plugin.**

[简体中文](README.zh-CN.md) · [Listen to the 15-second demo](docs/sosorry-preview.mp3?raw=true) · [Download for Windows x64](https://github.com/shush-audio/sosorry-random-interrupter/releases)

Your mix was missing something. Turns out it was a robot interrupting the chorus to say “purchase your tracks today.”

SoSorry drops noise, vinyl crackles, stray notes and samples into your audio. Tell it when to interrupt, give it a few sounds to choose from, then watch it apologize. You can mute the apologies.

![SoSorry in English with the robot, four sound sources and event timeline](docs/sosorry-windows-en.png)

## Hear what went wrong

[▶ Same beat, three takes · MP3, 15 seconds](docs/sosorry-preview.mp3?raw=true)

| Time | What you hear |
| --- | --- |
| 0:00 | Two bars at 96 BPM. The robot has yet to contribute. |
| 0:05 | **Pocket Signals** scatters pitched pulses and little clicks across the stereo field. |
| 0:10 | **Many Small Apologies** brings in all four sources. Listen for the chopped-up voice tag. |

We ran the same loop through the Windows VST3 and matched the playback levels for comparison.

## Give it a chance to misbehave

1. Load **SoSorry** as a VST3 or CLAP effect on a track. The standalone app works too. Start with your speakers turned down. SoSorry can make sounds even when the input is silent.
2. Pick **Sync** for interruptions on the beat, **Free** for random intervals, or **Poisson** for unpredictable bursts. The timeline shows the last eight seconds.
3. Open **Sample → Library** to add a clip, or drag a WAV or AIFF onto **Import**. Trim the waveform, hit **Play**, then try **Reverse Cameo**. Switching presets keeps your sample pool.
4. Hit **Roll** to randomize the sound. **Undo** and **Redo** remember up to 32 rolls. Click the robot if you need someone to blame.

The release includes 12 presets, eight meme clips and the original voice tag. The source build includes the tag and file import. Change languages or resize the editor from the bottom right. Windows remembers both choices.

## Install

Download the **setup EXE** for a guided install, or pick a ZIP for just the standalone app, VST3 or CLAP. Keep the VST3 folder intact. The Windows x64 downloads are **unsigned**. The installer requires administrator privileges. If you have the older per-user installation, uninstall it first to avoid duplicate plugins.

[Installation paths and controls](docs/guide.md) · [Build from source](docs/development.md) · [Report a bug](https://github.com/shush-audio/sosorry-random-interrupter/issues)

Code by Skey · Shush Audio · [MIT](LICENSE) · [Third-party notices and audio credits](resources/THIRD-PARTY-NOTICES.txt)
