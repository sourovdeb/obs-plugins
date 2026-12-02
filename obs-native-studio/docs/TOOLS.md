# Tools and automation

## Installation choices

| Tool | Purpose | Decision |
|---|---|---|
| OBS Studio | Capture, scenes, filters, recording | Required |
| Included Lua scripts | Construction, cues, privacy | Required for supplied automation |
| Move | Camera reframing between scenes | Optional |
| Advanced Scene Switcher | Media-end and conditional automation | Optional |
| ReaPlugs ReaEQ | Measured equalisation | Optional |
| Keypad or pedal | Cue operation without mousing | Optional hardware |
| Stream Deck | Labelled control buttons | Optional paid hardware |
| Teleprompter | Notes outside capture | Optional existing screen |
| FFmpeg | Loudness and peak measurement | Local-agent validation |
| Source Record | Independent source recordings | Defer pending resource tests |
| Caption engine | Live transcription | Defer pending accuracy tests |

Download from docs/SOURCES.md links.
Check installed OBS before selecting releases.
Do not install every listed tool.
The baseline works without binary plugins.

Advanced Scene Switcher currently lists 1.37.2.
Its minimum OBS is 31.1.1.
Its Windows ZIP layout changed.
OBS 33 uses windows-x64.zip.
Earlier supported versions need obs32 archives.
The installer supports both layouts.
Recheck release notes during installation.
Forum minimums can lag packaging requirements.

## Move recipe

Install a matching release build.
Restart OBS and inspect its log.
Add a Move scene transition.
Start duration at 300 milliseconds.
Use the same camera source identity.
Keep bounding types and alignment consistent.
Compare Presenter and Screen Camera scenes.
Disable unnecessary zoom and spring effects.
Privacy retains its Cut override.
Test privacy during an ongoing transition.

## Conditional automation recipes

These are configuration recipes.
They are not imported macro exports.
Export macros after local validation.

| Trigger | Conditions | Actions |
|---|---|---|
| Opening clip ends | Armed; privacy off | Switch to Presenter once |
| Travel clip ends | Travel mode; privacy off | Hold frame or switch Presenter |
| Application gains focus | Tutorial mode; stable two seconds | Switch Screen; retain manual override |
| Question cue | Prepared question selected | Hold until explicit next action |
| Closing cue | Presenter finishes | Switch End; keep recording |
| Operator privacy | Any production scene | Script privacy hotkey |

Never use timer-based answer reveals.
Never switch because speech becomes quiet.
Suppress focus switching during dialogs.
Use one automation owner per action.
Disable competing scene macros during privacy.
Test every macro with recording running.

## Borrow from broadcast workflows

Use a rundown before recording.
Load clips before going live.
Prepare titles before speaking.
Rehearse microphone and camera cues.
Keep a visible programme monitor.
Use Studio Mode for previewing changes.
Keep a privacy control within reach.
Keep replay buffering optional.
Record separated audio for repairs.
Prepare thumbnails from genuine frames.

Production teams often use operators.
Automation cannot replace editorial judgement.
Reduce controls to Next and Privacy.
Keep other controls within reach.

## Speech direction

Floor uses browser speech recognition.
Its interpreter changes application state.
It does not operate OBS.
Browser recognition availability can vary.
Recognition may use external services.
Do not assume it works offline.

A future bridge needs OBS acknowledgements.
Use authenticated obs-websocket for that bridge.
Bind it to localhost operationally.
Restrict inbound access through Windows Firewall.
Keep credentials outside the repository.
WebSocket ships with OBS 28+.
No websocket add-on is needed there.

Start any speech bridge in Assist.
Only accept prepared cue identifiers.
Require Take before changing output.
Preserve question and privacy gates.
Log unrecognised speech without cutting.
Never infer quotations or teaching answers.
Never reopen microphones from recognition alone.
This bridge is not supplied here.

## Resource priorities

Start with 1080p30 and one encode.
Avoid simultaneous Resolve rendering.
Avoid concurrent local speech models.
Avoid duplicate browser instances.
Avoid background-removal models initially.
Enable additions individually after rehearsal.
Downgrade optional effects before resolution.
