# obs_plugins (historical collection README)

Copied from the private `obs_plugins` snapshot (commit `09f1afd`, 25 Nov 2026). The living home is now https://github.com/sourovdeb/obs-plugins. Current source is 0.5.0 under [`obs_plugins/`](../../obs_plugins/).

Sourov's collection of OBS Studio plugins, current and future. In that snapshot, each plugin lived in its own folder under `plugins/`.

## Plugin index

| Plugin | Folder | Type | Status (as of 25 Nov 2026) |
| --- | --- | --- | --- |
| [OBS Voice Match](voice-match-README.md) | `plugins/voice-match` | Audio filter (`voice_match_filter`) plus a Python script | Design complete (blueprint v0.3). The C core and script were specified; a Windows or macOS build against the OBS SDK was still needed. That build now lives in `obs_plugins/` as 0.5.0. |

## How to install a plugin into OBS

### Compiled plugins (Windows)

1. Close OBS Studio.
2. Copy the plugin's `.dll` into `C:\Program Files\obs-studio\obs-plugins\64bit\`.
3. Copy any data files into `C:\Program Files\obs-studio\data\obs-plugins\<plugin-id>\`.
4. If the plugin ships a zip under `plugins/<name>/releases/`, use that layout instead of copying files by hand.
5. Restart OBS. The filter should appear on a source under **Filters**.

On a user-level install, the same folders live under `%PROGRAMFILES%\obs-studio\`.

### Python or Lua scripts

1. In OBS, open **Tools → Scripts**.
2. Click **+** and choose the script, or copy it into `%APPDATA%\obs-studio\scripts\` and add it from there.
3. Set any script properties in the Scripts window.

### Adding a new plugin here

Create `plugins/<plugin-name>/` with the source, a short README, and optional `releases/` packages. Then add a row to the index above. New work should land in this public repository, not only in the private snapshot.

## OBS Voice Match

Takes any microphone, measures it the same way `match_voice.py` measures a WAV, and applies that correction live, with a true-peak limiter so loudness can reach the target. Three sliders (Depth, Presence, Control) only scale a finished calculation; loudness itself is computed, not left as a fourth knob.

The intended chain on the source is: voice isolation, then this filter, then no other gain, compressor or limiter.

- Blueprint v0.3: [`legacy/obs/obs/blueprints/voice-match-blueprint.json`](../../legacy/obs/obs/blueprints/voice-match-blueprint.json)
- Plugin notes: [`voice-match-README.md`](voice-match-README.md)

The intended on-disk layout in that snapshot was `obs/script/voice_match.py` and `obs/plugin/` from the blueprint, kept under `plugins/voice-match/`. In this repository the 0.5.0 source is under `obs_plugins/`.

## Layout (snapshot)

- `docs/blueprints/` — Voice Match blueprints (v0.1 draft, v0.3) and the Voice Isolation blueprint (v0.3). See the table in [README.md](README.md) for where those files already live here.
- `docs/validation/` — Validation report from 2026-11-25 (already at `obs_plugins/validation/LEGACY-VALIDATION-REPORT.md`).
- `presets/` — Voice reference profiles, starting with the Zoom H1n reference (already at `obs_plugins/reference/Zoom-H1n-Voice-Reference.json`).
- `plugins/` — One folder per plugin (source was still to be added in that snapshot).
