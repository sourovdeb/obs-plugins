# Voice Match 0.6 engineering handover

This version adds linked dynamic band attenuation to both render_once and vm_engine_process. The shared implementation lives in core/src/voice_cleanup.hpp. Two one-pole complementary splits reconstruct unity exactly. An 8 ms energy detector compares absolute energy and spectral dominance. Gain attacks over 3 ms and releases over 100 ms. Low attenuation caps at 6 dB. High attenuation caps at 5 dB. There are no added buffers, worker threads or FFTs.

Noise suppression remains OBS RNNoise, ahead of the native filter. The existing spectral isolation prototype is optional and needs separate validation. The new dynamic bands do not solve clothing rub, echo or microphone clipping. Avoid combining denoisers without listening.

Tests verify unity reconstruction, 44.1/48 kHz, stereo linkage, finite output, low-burst attenuation, high-band attenuation and midrange preservation. Existing limiter, loudness, native-host-stub and live-learning tests remain required. The learning regression now feeds calibration at real-time pacing. The earlier accelerated feed could overflow its analysis queue under concurrent renders, causing a false scheduling failure. Preserve this distinction in reporting.

Makefile dependencies now include DSP headers. A header edit previously could leave a stale test binary.

The external lav corpus is Sound Devices' GainForward Examples. The publisher states these are unaltered isolated recordings from Shure TwinPlex TL46 lavs. A10 examples intentionally demonstrate transmitter clipping and noise from gain staging. These are professional lavs under adverse conditions. Test results establish level and peak behavior. Listening on the user's lav remains necessary.

Source page https://www.sounddevices.com/gainforward-samples/
Download https://cdn.sounddevices.com/wp-content/uploads/2025/09/GainForward-Examples.zip

Download locally for reproduction. Convert to 48 kHz float mono with FFmpeg, preserving original files. Run both version 0.5.1 and 0.6.0 render commands, then meter with FFmpeg ebur128=peak=true. See LAV-RESULTS.json for checksums and results. Source audio redistribution is omitted from this release.

Future acceptance must include level-matched blind listening, whispers, consonants, clothing rub, same-passage recordings across microphones, long OBS capture, device switching and encoder load. Compare speech distortion and noise independently of loudness. Consider neural suppression only after latency, licensing and CPU tests. Avoid claims of Dolby equivalence, declipping recovery or universal reference matching.

Known architecture limitations persist. Learned EQ is lost on reload. Learning uses amplitude gating rather than a trained VAD. Live loudness uses a rolling approximation. Source-format changes require recreating the filter. Real OBS capture parity and long-duration stability remain unverified.

Measured lav results (independent FFmpeg meter):

| Recording | 0.6 LUFS-I | 0.6 dBTP | Loudness tolerance |
|---|---:|---:|---|
| Scream to Whisper Astral | -18.0 | -3.2 | Passed |
| Whisper to Scream Astral | -17.9 | -3.2 | Passed |
| Whisper to Scream A10 | -17.8 | -5.0 | Passed |
| Scream to Whisper A10 | -18.3 | -3.2 | Failed ±0.25 LU |

Baseline 0.5.1 rounded meter results were identical. These clips establish regressions and expose the existing loudness limitation. They do not prove an audible advantage from the added cleanup. The frequency fixtures independently establish attenuation when detectors engage. Retain the A10 failure in future reports. The source recordings contain gain-stage errors that processing cannot reconstruct.

The existing offline solver used +24.25 dB makeup on the noisy A10 file. That can amplify its noise substantially. Live trim remains bounded at ±12 dB. Offline and live share processing stages but have different gain-solving policies. Validate both separately.
