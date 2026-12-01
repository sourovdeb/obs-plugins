# Voice comparison, 2026-12-01

Improvement remains unproven.

Tested 0.5.1 against 0.6.0. Used twelve seconds of speech. Source was Whisper to Scream Astral. Source publisher is Sound Devices. This recording supplies a baseline. It contains its own artifacts. It is not laboratory ground-truth.

Source: https://www.sounddevices.com/gainforward-samples/

Added noise at 10 dB SNR. Also clipped at amplitude 0.12. Seed was 42. Tested default render settings. No RNNoise was included. This tests Voice Match alone.

| Input | 0.5.1 SI-SDR | 0.6.0 SI-SDR |
|---|---:|---:|
| reference | 1.281 | 1.267 |
| noise10db | -1.507 | -1.508 |
| clipped | 0.332 | 0.320 |

SI-SDR measures waveform fidelity. Gain differences are removed mathematically. EQ and phase affect it. It cannot rank listening preference. These scores show no improvement. They cannot establish perceptual superiority.

## Findings

Both versions reshape the recording. Cleanup adds negligible fidelity gains here. Noise suppression requires separate testing. Clipping recovery remains unimplemented. Windows OBS was unavailable here. No listening verdict was obtained.

## Playback

Use files beginning compare-. Each has loudness normalization applied. Target is -23 LUFS. This reduces loudness preference bias. Original renders are also included. Listen for hiss and consonants. Compare vowels and word endings. These are twelve-second review excerpts.

## Decision

Treat 0.6 as experimental. Added algorithms lack listening validation. No DSP changes were justified. Test your lav before adoption.
