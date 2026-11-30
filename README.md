# obs-plugins

This is the living home for Sourov's OBS Studio plugins.

Native prototype: **Voice Match H1n 0.5.1**. See [lav setup and validation](obs_plugins/README-Voice-Engine.md). Source, build instructions, validation, and the Zoom H1n voice reference live under [`obs_plugins/`](obs_plugins/). Start with [`obs_plugins/README.md`](obs_plugins/README.md).

| Filter | Id | Role |
| --- | --- | --- |
| Voice Match H1n | `voice_match_h1n` | Match a live microphone to the Zoom H1n reference profile |
| Voice Isolation | `voice_isolation_spectral` | Fixed spectral speech enhancer (not speaker separation) |

Windows packaging is `obs_plugins/packaging/install.ps1`. Earlier v0.1–v0.3 blueprints and the 2026-11-25 validation report are already in [`legacy/`](legacy/) and [`obs_plugins/validation/`](obs_plugins/validation/). Collection notes from the earlier private snapshot are under [`docs/history/`](docs/history/).

License: GPL-2.0-or-later (see [`obs_plugins/LICENSE`](obs_plugins/LICENSE)).
