# OBS Live Studio v0.1
Offline cue-deck prototype + agent setup protocol. No OBS install or scene export included. No third-party Python packages.

1. Extract to a permanent folder. Run `START.cmd` (Python 3 required).
2. In OBS, add Browser Source 1920×1080 with URL `http://127.0.0.1:8765/overlay`. Leave Local File off. Use existing source across scenes. Clear before privacy.
3. Open `http://127.0.0.1:8765/control` in a browser or OBS custom browser dock. Click a cue. Next, Previous, Repeat, Clear, Mark. Focus-only keyboard shortcuts. For global keys, agent configures macro runner calling `cue.py`.
4. Change episode by stopping server (Ctrl+C), then `py -3 server.py --episode episodes/teaching.json` (or reading/travel/tutorial). Copy a JSON to create your own. Starts hidden. One server per episode. Do not expose port outside localhost.
5. Give AGENT.md to local agent. It builds scenes, installs compatible plugins if needed, configures audio, tests and exports OBS configuration.

The included episode texts are illustrative, not transcripts. No actual camera, media or plugin is controlled by this prototype. The scene and audio protocol requires local execution. Browser cue animations use 250ms fade/rise, contrast and numbered rows. Diagrams require separate media; no speech-triggered animation or subtitle engine is included. `cue-events.jsonl` logs wall/controller elapsed time, not recording timecode. Keep server running while recording. No external service, account or API key required.
