# Acceptance and rollback

Status starts as NOT VALIDATED.
Change status only after playback.
Keep failed evidence for diagnosis.

## Construction

- [ ] Existing settings backed up.
- [ ] Recording profile created separately.
- [ ] Collection created separately.
- [ ] Ten output scenes exist.
- [ ] Graphics uses one shared scene.
- [ ] Every required device resolves.
- [ ] Comparison images are user assets.
- [ ] Detail crop excludes application controls.
- [ ] Travel source contains the intended media.
- [ ] No placeholders appear in output.

## Recording checks

Record a two-minute rehearsal.
Use the actual tutorial application.
Inspect the resulting file afterwards.

- [ ] Next advances once per press.
- [ ] Previous at start does nothing.
- [ ] Next at end does nothing.
- [ ] Repeat redraws the current card.
- [ ] Chapter hides after four seconds.
- [ ] Expiry does not advance cues.
- [ ] Clear preserves the question gate.
- [ ] Contrast has two columns.
- [ ] Questions hold during pauses.
- [ ] Graphics avoid faces and controls.
- [ ] Text survives phone-size playback.
- [ ] Hotkeys work outside OBS focus.
- [ ] Caps Lock changes nothing.
- [ ] Modifier hotkeys avoid typing conflicts.
- [ ] No accidental recording/stream commands.

## Privacy checks

Record microphone, app, and music together.
Activate privacy during a transition.
Watch and listen to the recording.

- [ ] Slate replaces the picture immediately.
- [ ] Graphics disappear.
- [ ] Microphone becomes silent.
- [ ] Application audio becomes silent.
- [ ] Music becomes silent.
- [ ] Global audio becomes silent.
- [ ] Scene selection cannot defeat privacy.
- [ ] Next cannot reveal a graphic.
- [ ] Resume returns the previous picture.
- [ ] Resume keeps audio muted.
- [ ] Open microphone restores only speech.
- [ ] Restore preserves prior mute choices.
- [ ] Studio Mode repeats these results.

Privacy affects future output frames.
It cannot retract buffered broadcasts.
Mute latency requires measurement locally.
Hardware microphone mute remains a fallback.

## Audio checks

- [ ] No clipping enters the microphone.
- [ ] No duplicated microphone capture.
- [ ] No monitor feedback.
- [ ] Whispers retain word endings.
- [ ] Consonants remain intelligible.
- [ ] Compression avoids audible pumping.
- [ ] Programme loudness measured.
- [ ] Programme true peak measured.
- [ ] Each audio track auditioned separately.
- [ ] Clap sync verified in playback.
- [ ] Experimental plugins compared at matching loudness.

## Performance checks

Record a thirty-minute programme rehearsal.
Use the expected applications simultaneously.
Inspect OBS View → Stats.
Inspect the OBS log afterwards.

Target zero rendering/encoding lag.
Investigate sustained increases at any level.
Proposed tolerance ceiling: 0.1% each.
This threshold is a kit policy.
It is not an OBS guarantee.

- [ ] No overload warnings.
- [ ] No missing frames during transitions.
- [ ] No memory growth trend.
- [ ] CPU/GPU/memory readings recorded.
- [ ] Remaining disk space recorded.
- [ ] MKV remux completes.
- [ ] Resolve imports every audio track.
- [ ] Media paths survive restart.
- [ ] Script reload requires deliberate Arm.
- [ ] Rebuilt scene names never duplicate.
- [ ] Marks align using the clap.

## Delivery evidence

| Evidence | Actual result |
|---|---|
| OBS version | Fill locally |
| Plugin versions | Fill locally |
| Scene export | Fill locally |
| Profile export | Fill locally |
| Pilot recording | Fill locally |
| Programme LUFS-I | Measure locally |
| Programme dBTP | Measure locally |
| Rendering lag | Measure locally |
| Encoding lag | Measure locally |
| Privacy test | Pass/fail with timestamp |
| Restart test | Pass/fail |
| Remaining defects | List explicitly |

## Rollback

Stop recording and streaming first.
Switch to your previous collection.
Remove studio.lua through Tools → Scripts.
Select your previous profile.
Restore device mutes deliberately.
Never restore configuration during OBS operation.

For full configuration rollback:

1. Close OBS.
2. Preserve the current configuration separately.
3. Restore the backup's obs-studio folder.
4. Reopen OBS.
5. Check devices, paths, and audio.

Do not delete the failed recording.
Keep it for diagnosis.
