# Voice Match 0.6 — manual

This is the operator note for a lavaliere on OBS. It is not a Dolby product. Dolby on Android is the behaviour to aim at: a close voice that stays even, a bit warm, and free of the worst plosives, hiss, and room wash. The plugin does that with the existing three sliders. It does not add a fourth knob.

## What to put on the source

1. Voice Isolation (`voice_isolation_spectral`), if the room is not already quiet.
2. Voice Match (`voice_match_h1n`).
3. Nothing after that which changes gain, compression, or limiting. A second limiter will fight the ceiling.

The filter delays the voice by the limiter lookahead and shifts that packet’s timestamp so it does not also add OBS’s source sync offset. Do not stack a second delay. The eye icon bypasses the filter; the next enabled packet is compensated on its own.

Sample rate must be 44.1 or 48 kHz, mono or stereo. Other layouts are rejected and the audio is left alone.

## The three sliders

| Slider | Default | What it scales | What stays on at 0 |
| --- | --- | --- | --- |
| Depth | 75 | Body and mud in the H1n match (about 140 Hz and 320 Hz) | Loudness and the ceiling |
| Presence | 75 | The rest of the match, including the air shelf, and the 6.8 kHz de-esser | Loudness and the ceiling |
| Control | 45 | The compressor ratio, the plosive duck, and the expander | Loudness and the ceiling |

0 is “do not apply that correction”, not “bypass the filter”. 100 is the full solved correction, not an extra colour.

The match still aims at **−17.92 LUFS** and a ceiling of **−2.0 dBTP**. That loudness figure is the Zoom H1n reference, not a claim that every lav will sound like that recorder.

## What the lav guard does

Inside Voice Match, after the 70 Hz high-pass:

1. **Plosive duck.** A short burst that is mostly energy around 110 Hz is turned down, up to 8 dB, for about 40 ms. Control 0 leaves it at unity. A steady low note is not held down.
2. **H1n equaliser**, the same cascade as 0.5 (body, mud, presence, air).
3. **De-esser.** Sustained energy around 6.8 kHz is cut, up to 10 dB, scaled by Presence.
4. **Expander.** After a 90 ms hang, material under about −42 dBFS is lowered, up to 8 dB, scaled by Control. Pauses shorter than the hang are left alone.
5. Compressor, makeup toward −17.92 LUFS, then the true-peak limiter.

Voice Isolation is unchanged: a fixed spectral enhancer, about 21 ms of delay, not speaker separation. It will not remove a second person, a television, or music. Do not stack OBS RNNoise on it.

## Drawbacks, so they are not a surprise

- The de-esser will dull “s” if Presence is high. Turn Presence down before you reach for another EQ.
- The expander can shorten a breath or the tail of a quiet word. It is capped and it waits 90 ms, but it is still a gate.
- A deliberate low, close vowel can look like a plosive for one syllable if the detector is hot. Control is the amount.
- Matching the H1n curve on a noisy lav boosts lows. Isolate first. If the noise is still obvious, do not leave Depth at 100.
- Spectral isolation can warble (“musical noise”) and it delays the voice by about one FFT (1024 samples).
- The limiter held the regression set at or under −2.1 dBTP here. That is not a mathematical guarantee for every input. See `PROGRESS.md`.
- This build was not listened to on your lav, and this sandbox did not compile an OBS DLL. The Windows zip you already have is 0.5.1 and does not contain these stages.

## Windows

Build on a machine with Visual Studio 2022 and CMake, from this repo:

```powershell
$env:CI = "true"
pwsh obs_plugins/plugin/.github/scripts/Build-Windows.ps1
pwsh obs_plugins/packaging/install.ps1
```

`install.ps1` only copies a DLL that the build actually produced.

Until that DLL is installed, `scripts/voice_engine.lua` can still run. It will use the native filters if they are present. If they are not, it installs stock OBS filters and writes **APPROXIMATE** in the script log. That stock chain is the thing the 0.5 prototype was: a 3-band EQ whose crossovers sit at 800 Hz and 5 kHz, a compressor, an optional gain, and a sample-peak limiter. It is not this DSP.

Copy `obs_plugins/scripts/voice_engine.lua` to `%APPDATA%\obs-studio\scripts\` and add it from Tools → Scripts. The script never sees the audio samples.

## Offline check

```bash
make -C obs_plugins
obs_plugins/build/voice-match render --input take.wav --output out.wav --report report.json
```

Exit 0 means the file met the loudness and ceiling gates. Exit 3 means it did not, and the report says why. Do not treat a green report on a sine wave as a verdict on your voice.
