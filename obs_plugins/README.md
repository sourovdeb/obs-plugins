# Voice Match and Voice Isolation — 0.6.0

This repository, [sourovdeb/obs-plugins](https://github.com/sourovdeb/obs-plugins), is the living home for these plugins.

Two OBS filters. One C++ core.

For the lav prototype, see [Voice Engine setup](README-Voice-Engine.md).

| Filter id | What it is |
|---|---|
| `voice_match_h1n` | Three integer sliders: Depth 75, Presence 75, Control 45. 0 is zero correction for that group, not bypass. Loudness and the ceiling stay on. 0.6 adds a lav guard on those same sliders: plosive duck and expander follow Control, a 6.8 kHz de-esser follows Presence. |
| `voice_isolation_spectral` | One filter, no sliders. Fixed spectral speech enhancer. Not speaker separation. |

The OBS eye bypasses processing. Voice Match adjusts packet timestamps and preserves the source's sync setting. Avoid stacking the two development filters until A/V capture parity is measured.

Engineering target: **≤ −2.0 dBTP**. Measure encoded output separately. The default loudness target is **−17.92 LUFS** from `reference/Zoom-H1n-Voice-Reference.json` (SHA-256 `62301ba7068fb83ca90424eed8ba3f14e2be97f9c79c89f551334ace553eab68`). `--user-measurement` selects −17.70 LUFS. It does not relax the ceiling.

The DSP is `core/`. The CLI and the plugin both call it. There is no second copy of the limiter or the loudness meter.

## CLI

```text
voice-match profile --input in.wav --output profile.json
voice-match plan    --input in.wav --output plan.json
voice-match render  --input in.wav --output out.wav --report report.json
voice-match verify  --input out.wav --report report.json
```

Exit 0 when the file meets the targets, 3 when it does not, 1 on I/O failure, 2 on usage. On Windows the CLI does not shell out to FFmpeg, so the FFmpeg fields in the report stay empty. The limiter itself still runs.

Build the CLI without OBS:

```bash
make -C obs_plugins
# or
cmake -S obs_plugins -B obs_plugins/build-cli
cmake --build obs_plugins/build-cli --config Release
```

## OBS plugin

The plugin project is the official OBS 31.1.1 template plus `plugin/src/*.cpp` and `core/src/vm_api.cpp`. It is built by that template's Windows script, which compiles OBS. This sandbox has no Visual Studio, CMake, or libobs, so it does not contain a DLL.

```powershell
$env:CI = "true"
pwsh obs_plugins/plugin/.github/scripts/Build-Windows.ps1
pwsh obs_plugins/packaging/install.ps1
```

`install.ps1` copies a DLL that is already on disk. If it cannot find one, it exits. It does not write a placeholder.

GitHub Actions on the `obs` branch runs `make test` and `make host` on Ubuntu, and the Windows script above. A green Windows job is what produces `voice-match-h1n.dll`.

### Manual Windows install

If you already have `voice-match-h1n.dll` (for example from a CI artifact):

1. Close OBS Studio.
2. Copy the `.dll` into `C:\Program Files\obs-studio\obs-plugins\64bit\` (or the same path under `%PROGRAMFILES%\obs-studio\` on a per-user layout).
3. Copy data files into `C:\Program Files\obs-studio\data\obs-plugins\voice-match-h1n\`.
4. Restart OBS. The filters appear on a source under **Filters**.

Lua scripts can also be copied into `%APPDATA%\obs-studio\scripts\` and added from **Tools → Scripts**.

## Scripts

| File | Role |
|---|---|
| `scripts/isolate_voice.lua` | Adds stock `noise_suppress_filter` method `rnnoise`, or removes it. Refuses to stack that on an enabled `voice_isolation_spectral`. Uses `bit.band`. Releases every source list and every `obs_get_source_by_name` reference once. |
| `scripts/voice_match.lua` | Relearn hotkey for the native filter. Does not read audio. |
| `scripts/voice_engine.lua` | Stock-filter fallback when the native DLL is not installed. It does not run the lav guard. See [setup](README-Voice-Engine.md). |
| `scripts/voice_match.py` | **APPROXIMATE.** Neutral stock EQ, compressor, gain and limiter, and only if the native filter is absent. Not a true-peak limiter and not an H1n match. |

Load the Lua files from Tools → Scripts. Do not pass live audio through the Python script.

Operator notes: [docs/MANUAL.md](docs/MANUAL.md). What changed in 0.6, and what was not listened to: [docs/AGENT-HANDOVER-0.6.md](docs/AGENT-HANDOVER-0.6.md).

## What was measured here

See [validation/VALIDATION.md](validation/VALIDATION.md) for the 0.5.0 run, and [PROGRESS.md](PROGRESS.md) for the 0.6 lav checks. Short version: `make test`, `make asan`, and `make host` passed again after the lav guard. The host binary is not an OBS plugin. No lav recording was in the handoff, so there is no claim that a real microphone was matched or that it sounds like Dolby. No listening test. No OBS process. No 8-hour soak. No Windows DLL was produced in this sandbox.

## Earlier collection notes

v0.3 blueprints and the 2026-11-25 validation report are already in this tree:

- [`legacy/obs/obs/blueprints/voice-match-blueprint.json`](../legacy/obs/obs/blueprints/voice-match-blueprint.json) (v0.3) and [`legacy/obs/obs/attachments/voice-match-blueprint.json`](../legacy/obs/obs/attachments/voice-match-blueprint.json) (v0.1 draft)
- [`legacy/obs/obs/blueprints/voice-isolation-blueprint.md`](../legacy/obs/obs/blueprints/voice-isolation-blueprint.md) (v0.3)
- [`validation/LEGACY-VALIDATION-REPORT.md`](validation/LEGACY-VALIDATION-REPORT.md) (same text as the 2026-11-25 report)
- [`reference/Zoom-H1n-Voice-Reference.json`](reference/Zoom-H1n-Voice-Reference.json) (current H1n reference)

Install and design notes from the earlier private collection are under [`docs/history/`](../docs/history/).

## License

GPL-2.0-or-later, because the plugin links libobs. See `LICENSE`.
