# Audio setup

Use one microphone capture source.
Choose the lavalier or H1n.
Do not stack both devices.
Keep microphone placement consistent.
Reduce room reflections before processing.

## Calibration

Record silence, speech, whispers, and emphasis.
Allow ten seconds for each.
Set hardware gain before filters.
Target speech peaks around −12 dBFS.
Allow emphasis near −6 dBFS.
Never permit clipping during capture.
Filters cannot restore clipped waveforms.

## Baseline chain

Apply filters to `SD Mic`.
These values are starting points.
Measure and listen before accepting.

| Order | Filter | Starting setup |
|---|---|---|
| 1 | Noise Suppression | RNNoise only when needed |
| 2 | EQ, optional | ReaEQ VST2; measured corrections |
| 3 | Expander, optional | 2:1; measured noise threshold |
| 4 | Compressor | 3:1; −18 dB threshold |
| 5 | Limiter | −3 dB; 60 ms release |

Compressor attack: 10 ms.
Compressor release: 150 ms.
Start makeup gain at zero.
Raise it only after measurement.
Expander attack: 10 ms.
Expander release: 150 ms.
Place its threshold below whispers.
Disable expansion when words disappear.
Avoid gating dramatic reading.

Reading can use 2:1 compression.
Compare consonants and breath tails.
Noise suppression can damage articulation.
EQ requires listening and spectral evidence.
Do not boost bass by habit.
A high-pass may reduce rumble.
Test around 70–90 Hz initially.
Preserve the voice's fundamental energy.

OBS limiting acts per source.
Summed sources can exceed its ceiling.
Measure the complete programme mix.
Leave headroom on music and applications.
OBS peak limiting isn't true-peak certification.

## Tracks

Open Advanced Audio Properties.
Assign tracks using this matrix.
Enable these tracks under Recording.

| Input | Track 1 | Track 2 | Track 3 | Track 4 |
|---|---|---|---|---|
| SD Mic | Yes | Yes | No | No |
| SD App Audio | Yes | No | Yes | No |
| SD Music | Yes | No | No | Yes |
| SD Travel audio, if used | Yes | No | Yes | No |

Track 1 contains the programme.
Track 2 contains processed microphone audio.
Track 3 contains demonstration audio.
Track 4 contains music alone.
Separate tracks are not dry backups.
OBS filters precede track routing.
Use hardware recording for dry backup.

Disable monitoring unless needed.
Never route monitoring into capture.
Measure sync using a clap.
Apply offsets only after measurement.
Test transitions for duplicate audio.

## Music ducking

Music is optional under teaching.
Omit it beneath literature dialogue initially.
Put a Compressor on SD Music.
Choose SD Mic as sidechain.
Start ratio at 6:1.
Start threshold around −25 dB.
Try attack/release: 30/350 ms.
Tune by listening to sentences.
Check recovery during natural pauses.
These are kit recommendations, not measurements.

## Existing voice plugins

Retain installations and their versions.
Do not enable them by default.
Build success does not prove quality.
Loudness matching does not prove quality.
A/B recordings need matching loudness.
Compare noise, articulation, pumping, and timbre.
Test whispers and emphatic speech.

Choose one dynamics chain.
Avoid stacking Voice Match and compression.
Avoid stacking noise-removal systems.
Replace overlapping processing after testing.
This kit modifies no DSP code.
Its microphone gain remains your decision.

## Measurement

Use an existing FFmpeg installation.
Measure the programme and microphone tracks.

```powershell
ffmpeg -hide_banner -i pilot.mkv -map 0:a:0 -af ebur128=peak=true -f null NUL
ffmpeg -hide_banner -i pilot.mkv -map 0:a:1 -af ebur128=peak=true -f null NUL
```

Proposed speech target: −18 LUFS-I.
Treat ±1 LU as rehearsal tolerance.
Target programme peak: ≤−1 dBTP.
These are production choices, not standards.
Match platforms after checking their requirements.
The previous reference was approximately −17.92.
Re-measure the actual reference file.
Never claim reference matching without comparison.
