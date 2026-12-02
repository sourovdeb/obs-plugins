# Setup protocol

## Preserve

Close OBS before backup.
Run `backup.ps1` using PowerShell.
Keep its backup outside GitHub.
Reopen OBS after backup completes.

Create profile `SD Recording 1080p30`.
Create collection `SD Studio`.
Keep existing collections available.
Disable global Desktop Audio capture.
Disable redundant global microphone devices.

## Bind sources

Create a scene named `Bindings`.
Add these inputs there first.
Use the names below exactly.
Select devices through OBS properties.

| Source | OBS source | Setup |
|---|---|---|
| SD Mic | Audio Input Capture | Select the actual microphone |
| SD Camera | Video Capture Device | Select camera; disable camera audio |
| SD App | Window Capture | Select application; test menus |
| SD App Audio | Application Audio Capture | Select application audio only |
| SD Music | Media Source | Optional licensed music; initially muted |
| SD Before | Image | Actual before photograph |
| SD After | Image | Actual after photograph |
| SD Travel | Media Source | Prepared travel footage; control audio |

Reusing sources prevents duplicate devices.
Do not capture application audio twice.
Capture microphone through one source.
A webcam microphone causes doubling.
Monitoring can cause feedback loops.
Use headphones during calibration.

Display Capture remains a fallback.
Use it when Window Capture fails.
Enable Windows Do Not Disturb.
Exclude passwords and private windows.
Test dropdowns, dialogs, and fullscreen.

## Set video and output

Set canvas/output: 1920×1080.
Set framerate: 30 fps.
Use NVENC H.264 when available.
Start recording quality at CQP 20.
Try P4 or P5.
Use single-pass under GPU pressure.
Disable look-ahead for this baseline.
Keep two B-frames where offered.
These settings require performance testing.

Record MKV to an SSD.
Enable automatic MP4 remux afterwards.
Keep the original MKV recording.
Set audio sampling: 48 kHz.
Enable recording tracks 1–4.
Use AAC 320 kbps where available.
Streaming uses a separate configuration.
Select bitrate through platform guidance.
Test upload bandwidth before streaming.
Never use CQP for streaming.

## Load and build

Keep this folder permanently available.
Open Tools → Scripts → +.
Select `studio.lua` from this folder.
Choose teaching, tutorial, reading, or travel.
Check every source-name field.
Click `Build scenes once`.
Read the Scripts log afterwards.

The builder requires 1920×1080 canvas.
It refuses conflicting scene names.
It never overwrites existing scenes.
A partial failure requires inspection.
Rebuild within another empty collection.

Building enters privacy and mutes audio.
Complete calibration before production.
For rehearsal, tick checks completed.
Arm, resume, then open microphone.
Untick checks after any failed test.
Only retain it after acceptance.

## Scene map

| Scene | Use | Preparation |
|---|---|---|
| 00 Privacy | Interruption | Opaque slate; no graphics |
| 01 Presenter | Explanation | Camera composition and lighting |
| 02 Screen | Demonstration | Readable application interface |
| 03 Screen Camera | Tutorial opening | Camera avoids application controls |
| 04 Detail | Photograph inspection | Per-scene crop; application zoom |
| 05 Compare | Before/after | Genuine images; matching framing |
| 06 Board | Teaching | Examples; question; answer; contrast |
| 07 Reading | Literature | Text verification; camera framing |
| 08 Travel | Narration | Selected footage; location labels |
| 09 End | Closing | Summary or next action |

The builder creates the layout.
Detail initially matches screen capture.
Set its crop before production.
Right-click item → Transform → Edit Transform.
Unlock the item before adjustment.
Crop the photograph, excluding sliders.
Set the application zoom to 100%.
OBS scaling cannot create image detail.
Relock after checking the composition.

Shared source filters affect every scene.
Use per-scene transforms for cropping.
Replace comparison images between episodes.
Do not invent before/after evidence.
Reading contains no generated quotations.
Replace labels with your script.

## Graphics and movement

Graphics occupy y=540–880 initially.
The bottom remains available for captions.
Move graphics away from application controls.
Inspect layouts at phone viewing size.
Edit wording inside `decks.lua`.
Reload the script after editing.
Reloading requires another Arm action.

Keep cue titles within their box.
Use line breaks for supporting text.
Contrast uses left and right columns.
Questions hold until another action.
Chapter titles expire after four seconds.
Expiry never advances the deck.
Clear preserves the question gate.
Repeat redraws the current card.
Previous at the start does nothing.
Next at the end does nothing.

Cue movement uses OBS transforms.
It introduces no browser dependency.
Move adds scene-to-scene reframing optionally.
Avoid continuous motion during instruction.
Choose motion at meaning changes.

## Controls

Open Settings → Hotkeys.
Search for `Studio:`.
Bind these proposed combinations.
Check conflicts inside your teaching application.

| Action | Suggested binding |
|---|---|
| Next cue | Ctrl+Alt+Right |
| Previous cue | Ctrl+Alt+Left |
| Repeat cue | Ctrl+Alt+R |
| Clear graphic | Ctrl+Alt+Backspace |
| Privacy | Ctrl+Alt+0 |
| Resume picture | Ctrl+Alt+Enter |
| Open microphone | Ctrl+Alt+U |
| Restore previous audio states | Ctrl+Alt+A |
| Mark correction | Ctrl+Alt+M |
| Scenes 1–9 | Ctrl+Alt+1 through 9 |

Use script scene hotkeys during shows.
They clear graphics before scene changes.
Privacy blocks scene and cue hotkeys.
Resume is always an explicit action.
Audio restoration follows separately.
Open microphone affects only SD Mic.
Restore states preserves previously muted sources.
After reload, verify every mixer mute.

Hotkeys remain active while typing.
OBS cannot infer your typing intent.
Modifier combinations reduce accidental activation.
A keypad or pedal reduces handling.
Caps Lock needs a rehearsal test.
Record and stream controls stay unbound.

## Daily launcher

After setup, use OPEN-STUDIO.cmd.
It selects the named profile/collection.
It does not start outputs.
Custom installations need their executable path.
Windows launch execution remains untested here.

## Finish and export

Run docs/ACCEPTANCE.md before production.
Save the profile and collection exports.
Create screenshots for every scene.
Record the exact plugin versions.
Keep this folder beside the exports.
Paths remain necessary for media.

This setup reduces editing work.
It cannot repair spoken mistakes live.
Marks identify corrections for Resolve.
Marks use elapsed show time.
They are not recording timecodes.
Pauses and delayed starts cause offsets.
Record a clap for alignment.
