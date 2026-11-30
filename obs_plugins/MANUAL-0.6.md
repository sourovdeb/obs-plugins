# Voice Match H1n 0.6.0

## Install

1. Close OBS.
2. Extract the Windows ZIP.
3. Copy the voice-match-h1n folder.
4. Use this destination.

`C:\ProgramData\obs-studio\plugins\voice-match-h1n`

Restart OBS. Select your microphone. Open Filters. Add Voice Match H1n.

Use 48 kHz mono/stereo. Read for 45 seconds. Watch for “Locked” in logs. Record another 30 seconds.

## Controls

| Control | Function |
|---|---|
| Depth | Scales learned bass correction |
| Presence | Scales learned upper-band correction |
| Control | Scales compression |
| Filter eye | Bypasses the whole processor |

The cleanup stages run automatically. The limiter runs throughout learning. Input clipping requires gain adjustment.

## Noise

Add OBS Noise Suppression first. Select RNNoise. Then add Voice Match H1n. Compare consonants with suppression bypassed. Use headphones while recording.

## Processing

| Stage | Purpose |
|---|---|
| 70 Hz high-pass | Removes sub-bass |
| Learned parametric EQ | Fits the H1n reference |
| Bass-burst controller | Attenuates dominant low-frequency energy |
| De-esser | Attenuates dominant high-frequency energy |
| Compressor | Reduces dynamic spread |
| Loudness feedback | Adjusts speech level |
| Lookahead limiter | Controls reconstructed peaks |

The bass controller caps attenuation. Its limit is 6 dB. De-essing caps at 5 dB. These limits apply within bands. Stereo detectors share their gains.

## Limits

| Condition | Potential drawback | Response |
|---|---|---|
| Clipped transmitter | Distortion survives processing | Lower transmitter gain |
| Sibilant speech | Consonants may soften | Compare against bypass |
| Bass-heavy voice | Body may lose weight | Compare matched-volume takes |
| Clothing rub | Speech overlaps the noise | Reposition the lav |
| Echo | Reflections remain audible | Reduce room reflections |
| Gain changes | Learning becomes stale | Relearn after changes |
| Sustained noise | Loudness gain raises noise | Enable RNNoise and compare |
| CPU overload | Learning loses incoming frames | Close competing workloads |
| Music | Speech settings alter instruments | Use a separate source |

Target loudness remains −17.92 LUFS-I. Peak target remains ≤−2 dBTP. Measure the encoded OBS capture. Headroom takes priority over loudness.

## Dolby comparison

Dolby documents noise reduction, dynamic EQ, compression, de-essing and normalization. Those functions inform this prototype. Dolby's processing remains proprietary. Equivalent quality remains unverified.

[Dolby processing overview](https://dolbyon.dolby.io/hc/en-us/articles/18150353136015-What-audio-effects-does-Dolby-On-apply-to-my-recordings)

## Downloaded lav tests

Four recordings were tested. Three met the loudness tolerance. One measured −18.3 LUFS-I. All stayed below −3.2 dBTP. Baseline rounded measurements were identical. Listening improvement remains unverified.

## Source and build

See SOURCE in the bundle. Build instructions follow.

```bash
cd obs_plugins
make cli test host
```

Windows build uses GitHub Actions. Install the resulting plugin ZIP.
