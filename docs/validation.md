# SoSorry validation report (Linux x86_64)

Environment: Ubuntu 22.04, GCC 11, 48 kHz test rate. Plugin version 1.0.0.

## Official validators

| Tool | Version | Result |
|---|---|---|
| pluginval | 1.0.4, strictness **10**, seed 42 | **SUCCESS** — 25 test groups, 0 warnings |
| clap-validator | 0.4.1 | **36 passed / 0 failed / 0 warnings**, 8 skipped |

The 8 clap-validator skips are note-ports and GUI-extension tests that do not apply
(SoSorry has no MIDI note ports; GUI tests require host-side conditions).

### Issues found & fixed during validation

1. **Use-after-free in `OnIdle` after editor close** (pluginval SIGSEGV): raw control
   pointers dangled once IGraphics destroyed them. Fixed by overriding `OnUIClose()`
   to null all control pointers + a `GetUI()` guard in `OnIdle`.
2. **CLAP sleep-status inconsistency** (`process-sleep-process-status` FAILED): a
   generator must never sleep on quiet input. Fixed with `SetTailSize(kTailInfinite)`
   → `CLAP_PROCESS_CONTINUE` / VST3 infinite tail.
3. **Random bytes accepted as state** (`state-invalid-random` WARNING): added a
   validated `SST1` header (magic/version/param-count) to `SerializeState`;
   `UnserializeState` rejects foreign data with -1. Preset chunks from
   `MakePresetFromNamedParams` are wrapped with the same header at construction.

## Smoke hosts (in-repo harnesses)

- CLAP: load → init → activate → process, finite output, expected level.
- VST3: factory/class scan, process, **state round-trip byte-exact** (736 bytes incl.
  embedded 100-frame user sample), **bypass bit-transparent**, preset recall verified
  from state (Poisson Static: mode + density).
- Determinism: same seed at block 128 vs 512 → bit-identical output (dsp-test).

## CPU / real-time safety audit

`tests/cpu_bench.c` (target `sosorry-cpu-bench`) loads the CLAP in-process and
interposes malloc/calloc/realloc/free to count allocations during steady-state
processing. 10 s rendered per cell, 200-block warmup.

| Mode | 64 | 128 | 256 | 512 | 1024 |
|---|---|---|---|---|---|
| FREE | 25.8 | 24.5 | 24.4 | 24.7 | 23.9 |
| SYNC | 27.9 | 27.2 | 26.3 | 25.9 | 25.0 |
| POISSON | 27.8 | 26.7 | 26.8 | 26.3 | 25.3 |

Values in **ns/frame**; ≈ **0.12–0.13 % realtime CPU** per instance at 48 kHz.
**Zero allocations** in every measured window (all modes × block sizes).

## Real-host matrix

- **Reaper 7.86 (Linux, Xvfb + ALSA null device)** — **PASS**. ReaScript harness
  (`tests/reaper_smoke.lua`) inserts `VST3: SoSorry` and `CLAP: SoSorry` on two tracks,
  renders 4 s of each via the master mix (offline, full speed, ~62× realtime):
  - both formats load and process without errors;
  - renders are 4.00 s / 48 kHz / stereo, RMS ≈ 0.42, peak 1.0 (limiter active);
  - **VST3 and CLAP renders are bit-identical** (same seed, free-running transport).
  Evidence render: `demo/SoSorry_reaper_render.wav`.
  Harness notes: Reaper 7.86's Lua API lacks `SetProjectLength`/`EnumerateActions`;
  render bounds use `RENDER_BOUNDSFLAG=0` + `RENDER_STARTPOS`/`RENDER_ENDPOS`,
  string settings need `GetSetProjectInfo_String`. Headless audio uses ALSA `null`
  (`linux_audio_mode=1`); JACK cannot run in the sandbox (mlock restricted).
- Bitwig / Ableton Live: require licensed desktop sessions — tracked for the user's
  real-machine matrix.
## Historical v1.1 regression (SORRY/dice, TONE/scale/pulse, pool+region, i18n, switches)

- Unit: `sosorry-dsp-test` 23 checks PASS (adds scale quantization, enable-switch
  gating, tone hard/soft edge, sample region forward/reverse); `sosorry-sample-test` PASS.
- Dual-format smoke: VST3 + CLAP PASS; state v1→v2 migration (37-param + float32 single
  sample → 57-param + 16-bit pool) and v2→v2 roundtrip byte-exact; bypass bit-transparent;
  preset recall (Poisson Static) verified via state.
- **pluginval 1.0.4 strictness 10**: SUCCESS (zero warnings).
- **clap-validator 0.4.1**: 36 passed / 0 failed / 0 warnings (8 n/a skipped).
- **CPU / realtime audit** (`tests/cpu_bench.c`, malloc interposition): 3 modes × 5 block
  sizes, **zero steady-state allocations**, ~25 ns/frame ≈ 0.12% realtime CPU @48 kHz.
- **Reaper 7.86 (Linux, Xvfb + ALSA null)**: VST3 and CLAP load and render 4 s;
  renders **bit-identical**; evidence `demo/SoSorry_reaper_render.wav`.
- UI walkthrough (Xvfb 2×): SORRY default / dice roll / undo / view switch; ADVANCED
  default / PULSE-on / source-off; pool add (file dialog) / region drag / remove / cycle;
  EN↔ZH relayout with subsetted WenKai. Screenshots in `demo/`.
- Naming audit: no third-party product / real-artist names in plugin-visible strings
  (UI, presets, chat, param labels). Presets renamed to *Glitch Test Card* / *Broken Toy Keys*.
- Font license: LXGW WenKai subsetted + renamed "SoSorry Zh"; OFL text shipped in
  `resources/fonts/OFL-LXGWWenKai.txt` and bundled in all three format resource packs.

## Windows single-panel refresh

- Release builds of the standalone, VST3 and CLAP passed both CTest targets.
- The Windows editor rendered in English and Chinese at 100%. Trigger selections,
  locked seed, consecutive rolls, undo, redo and branch replacement were checked
  in the standalone. Dragging the corner resized it from 910 × 480 to 759 × 400.
- VST3 passed pluginval at strictness 5. A minimal Win32 CLAP host loaded and activated
  the plugin, attached and showed its editor, resized it to 1138 × 600, and closed it.
- All three Release binaries contain four PNGs and four fonts. The three ZIPs contain
  matching Release binaries. The NSIS installer passed fresh install, same-path
  reinstall, standalone startup from a Unicode path with a separate working directory,
  and uninstall with both plugin folders inside the workspace.
- Windows DAW-specific editor behavior and multi-monitor DPI changes remain outside
  this test pass.

## Windows sample library and preset fixes

- CTest passed DSP, sample decoder and VST3 factory preset tests. The VST3 test
  changes the program through the host parameter and checks that language, chat
  and the edited sample pool survive both Rhythmic Glitch and Init.
- In the standalone UI diagnostic build, toggling Limiter cleared and restored
  the SAFE stamp. Switching presets also restored the stamp when Limiter turned
  back on. All eight library clips could be added, selected and removed. The
  preset switches retained the selected clip and Chinese UI.
- The final Windows builds passed VST3 pluginval at strictness 5 and the CLAP
  Win32 GUI smoke test. Each binary embeds all eight WAVs, and the ZIPs contain
  the corresponding Release binaries. The installer passed fresh installation,
  same-path reinstall, launch from an independent working directory and
  uninstall in isolated workspace folders, including a Unicode application path.
