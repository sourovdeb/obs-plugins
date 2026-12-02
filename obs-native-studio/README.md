# OBS Studio setup kit

Build inside OBS itself.
Run `studio.lua` through Tools → Scripts.
No companion server is required.
No Python installation is required.
No binary plugin is required.

AI is optional here.
OBS runs the show.
AI may prepare episodes.
AI may review recordings.

Windows OBS is the target.
Hardware setup remains on your computer.
OBS runtime remains unverified here.

## Start

1. Give [AGENT.md](AGENT.md) to your agent.
2. Follow [SETUP.md](SETUP.md).
3. Run [ACCEPTANCE.md](docs/ACCEPTANCE.md).
4. Export the resulting OBS collection.

## Included

| File | Purpose |
|---|---|
| `studio.lua` | Scene construction; OBS controls |
| `core.lua` | Cue gates; expiry; boundaries |
| `decks.lua` | Four episode examples |
| `backup.ps1` | Configuration backup; inventory |
| `OPEN-STUDIO.cmd` | Launch after setup completes |
| `SETUP.md` | Device binding; installation |
| `docs/AUDIO.md` | Calibration; routing; filter recipes |
| `docs/TOOLS.md` | Plugin choices; automation recipes |
| `docs/ACCEPTANCE.md` | Rehearsal; measurements; rollback |
| `docs/AUDIT.md` | Attachment findings; implementation limits |
| `docs/SOURCES.md` | Documentation and release links |
| `docs/visual-examples.md` | Visual and Mermaid examples |
| `examples/rundown.csv` | Production examples |
| `tests/` | Policy and adapter tests |

## Built by the script

Ten output scenes are created.
One graphics scene is shared.
Cues can select their scenes.
Text rises for 250 milliseconds.
A motion-disable setting is provided.
Contrast uses two text columns.
Timed cards hide without advancing.
Answers require their question gate.
Privacy clears graphics and mutes audio.
Resume restores the picture first.
Open microphone restores speech deliberately.
Hotkeys operate through OBS registration.
Marks use the show clock.

## Requires setup

Bind microphone, camera, and capture.
Bind photographs and travel media.
Configure audio through the protocol.
Measure detail crops before recording.
Bind hotkeys and rehearse transitions.

Speech interpretation is not included.
Captions are not generated here.
Camera movement requires Move configuration.
Audio quality needs recording tests.

## Daily operation

1. Choose the episode before recording.
2. Arm the show.
3. Resume picture; open microphone.
4. Start recording through OBS.
5. Press Next at each cue.
6. Mark corrections while continuing.
7. Finish through the End scene.
8. Stop recording through OBS.

Privacy remains available throughout.
It never starts a stream.

See [visual-examples.md](docs/visual-examples.md).
It shows the scene flows.

## Validation

70 policy assertions passed.
25 adapter assertions passed.
The adapter uses simulated OBS.
Lua syntax checks passed.
Windows rendering remains untested.

Run from this directory:

```sh
luajit tests/core_test.lua ./
luajit tests/adapter_test.lua ./
```
