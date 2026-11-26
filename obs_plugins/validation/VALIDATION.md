# Validation — Voice Match / Voice Isolation 0.5.0

Measured on the sandbox that produced this commit. Nothing below is a substitute for the missing device recordings.

| Tool | Version |
|---|---|
| g++ | Debian 12.2.0-14+deb12u1 |
| Python | 3.10, numpy 2.2.6 |
| FFmpeg | 7.0.2 static (`ebur128=peak=true`) |
| Reference JSON | `reference/Zoom-H1n-Voice-Reference.json` |
| SHA-256 | `62301ba7068fb83ca90424eed8ba3f14e2be97f9c79c89f551334ace553eab68` |

Commands: `make test` and `make asan` in `obs_plugins`. Both printed `ALL CHECKS PASSED`. `make host` printed `HOST CHECKS PASSED (stub libobs, not an OBS plugin binary)`.

## Legacy limiter, reproduced

12 kHz sine, 48 kHz, phase π/4, amplitude 1.2, 50 ms fades, passed through absolute-magnitude interpolation aimed at −2.0 dBFS.

| Meter | Result |
|---|---|
| Sample peak | −2.00 dBFS |
| FFmpeg true peak | **+1.00 dBTP** |

The old C tests that only check sample maxima do not catch this. The handoff audit's failure stands. The print in an earlier run of this file showed −240 dBFS because it took `log10` of a negative sample; that printer is fixed. The FFmpeg figure was +1.00 both times.

## New limiter

Same core offline and live: 4× 49-tap Hann-sinc, 8 ms lookahead, 60 ms release, gain applied to the delayed signal. FFmpeg's 192 kHz resampler reads hotter than this detector (about 0.5 dB on fs/4 sines, about 1 dB on noise once the gain is moving). Aiming the detector at −2.3 dBTP was measured and still missed −2.0 on FFmpeg. The detector ceiling used here is **−3.2 dBTP**. The engineering ceiling remains −2.0 dBTP. This is not a mathematical guarantee for arbitrary input.

FFmpeg true peak of the limited regression signals:

| Signal | FFmpeg true peak |
|---|---|
| Counterexample (12 kHz, π/4, fades) | −3.20 dBTP |
| 12 kHz phase 0 | −2.70 |
| 12 kHz phase π/4 | −2.70 |
| 20 kHz | −2.60 |
| 1 kHz | −3.20 |
| Square | −2.60 |
| Impulse | −3.20 |
| White-ish noise | −2.10 |
| Silence | −120 (FFmpeg printed `-inf`, mapped) |
| 44.1 kHz fs/4 | −2.70 |

Worst non-silence: **−2.10 dBTP**. Partitioned and whole-buffer processing of a 3 kHz sine matched (max abs diff 0, asserted in the test).

## Loudness

BS.1770 K-weight (libebur128 bilinear shelf then high-pass). Channel energy is summed, not averaged. 400 ms blocks, 100 ms hop, −70 LUFS absolute gate, −10 LU relative gate.

| Signal | Our meter | Expect |
|---|---|---|
| Stereo −23 dBFS 997 Hz, 48 kHz | −23.000 LUFS | −23 |
| Mono, same | −26.010 LUFS | about −26 (mono is −3 LU vs stereo in this sum) |
| Stereo, 44.1 kHz | −22.997 LUFS | −23 |

A peaking filter set to +6 dB measured +6.00 dB at its centre.

## Curve fit

8-band regularized fit beat the 4-band cascade on the contrived +6 dB at 3.2 kHz and 4.48 kHz case: MAE 0.36 dB, residual 3200 Hz −0.38 dB, residual 4480 Hz −0.85 dB. The 8-band fit is what the synthetic render used. High bands with weight 0 are not forced.

## Analyzer

Schema-1 bands, 24 kHz, 2048 FFT, natural-order Hann. One voiced frame versus numpy: max abs error **7.15e−7 dB**.

## Resampler

48 kHz → 24 kHz, peak ratio 1.001, 23984 output samples plus a 32-sample tail.

## Isolation

Native enhancer, not RNNoise and not DeepFilterNet. Pause reduction on the synthetic noise bed: **18.0 dB**. Latency **1024 samples** (21.3 ms at 48 kHz), under 60 ms. No RNNoise binary and no NVIDIA filter was loaded here. The Lua script only *asks* OBS to create `noise_suppress_filter` with method `rnnoise`. That path was not executed inside OBS.

## Synthetic render

8 s of synthetic speech, not a recording. `vm_render_wav` at the default sliders:

| | |
|---|---|
| Our LUFS | −17.82 |
| FFmpeg LUFS | −17.80 |
| Detector true peak | −7.19 dBTP |
| FFmpeg true peak | −7.20 dBTP |
| Fit | regularized-8 |
| Target error | 0.12 LU, inside ±0.25 |

The signal is easy (the limiter barely worked; true peak is far under the ceiling). It does not show that a real clipped or band-limited mic can be matched.

## Plugin glue

`make host` compiles `plugin/src/plugin-main.cpp`, both filters, and `vm_api.cpp` against `tests/hoststub/obs-module.h`, then runs the callbacks: two instances, default sliders 75/75/45, relearn flag consumed, sync offset installed from zero and cleared on destroy, a foreign offset left alone by isolation, unsupported 22050 Hz left the sample untouched. **This is not a load of the DLL in OBS.**

## Explicitly not measured

- No H1n, USB, headset, or laptop WAV or MOV. The reference JSON is a description of a recording, not a microphone transfer function.
- No A/B listening, consonant check, or loudness-matched comparison.
- No OBS 31 process, no filter list, no log line from `obs_module_load` inside OBS.
- No Windows DLL in this tree. The workflow `.github/workflows/obs-plugins.yml` is what builds it. Until that job is green, there is no Windows binary.
- No 8-hour soak, no encoder-drop count, no CPU percent, no capture-to-disk parity, no codec path.
- User measurement −17.70 LUFS / −1.92 dBTP is a separate target. It was not mixed into the −17.92 default, and it does not move the −2.0 output ceiling.
- v0.4's validation note that treated a −1.90 dBTP result as a pass against −2.0 is withdrawn. See the banner on `VALIDATION-REPORT-v0.4.md`.
