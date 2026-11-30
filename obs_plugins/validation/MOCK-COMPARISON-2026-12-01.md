# Mock comparison, 2026-12-01

Compared commits 2196704 and cb81b2b. Both CLIs were rebuilt. Downloaded GainForward Examples again. Ran all four recordings through both.

| Recording | 0.5.1 LUFS | 0.6.0 LUFS | Both dBTP |
|---|---:|---:|---:|
| Scream to Whisper Astral | -18.0 | -18.0 | -3.2 |
| Whisper to Scream Astral | -17.9 | -17.9 | -3.2 |
| Whisper to Scream A10 | -17.8 | -17.8 | -5.0 |
| Scream to Whisper A10 | -18.3 | -18.3 | -3.2 |

Both versions fail the last loudness tolerance. Whisper to Scream Astral outputs were sample-identical. Other measured differences do not establish perceptual improvement.

## Mock checks

Core and host-stub suites passed. Host checks cover creation, two instances, settings, relearn, missing channel plane, timestamps, unsupported rate and destruction. Added stereo polarity/ratio preservation, silence recovery and reset checks. All passed at 44.1/48 kHz.

Found a test-harness bug. Missing audio returned success with empty results. The script now requires four recordings. Verified missing-input exit 1.

## Algorithm review

Cleanup uses complementary one-pole bands. Unity reconstruction passes. Stereo detectors share gain. Finite-input recovery passes. Strong 80 Hz attenuation measures 1.10 dB. Strong 8 kHz attenuation measures 2.33–2.39 dB. The tested 1 kHz signal remains unchanged.

Bass attenuation uses energy dominance. It lacks onset classification. Sustained bass can trigger attenuation. Sibilance detection uses energy dominance too. Fricatives and brightness can trigger attenuation. Cleanup strength remains fixed at one. Sliders do not disable these stages. No dereverberation or clipping reconstruction is implemented here.

The corpus verifies level behavior. It cannot establish voice quality. Windows OBS loading, device changes, listening and capture remain unverified. The separate lav-clean-0.6 branch implements different detectors. This comparison uses the obs branch only.

## Reproduction

Run make test, make host, and make asan under obs_plugins. Run tests/lav_compare_reproduction.py from the workspace. It requires the downloaded corpus and baseline CLI, as documented in its header.

## Memory instrumentation

LeakSanitizer failed under environment tracing. Leak coverage remains unavailable. Retried ASan/UBSan with ASAN_OPTIONS=detect_leaks=0. See the accompanying log for outcome.

ASan/UBSan retry passed. Leak detection remained disabled.
