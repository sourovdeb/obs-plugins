# Agent handover · OBS Voice Engine

## Scope

- Primary path: **Voice Match H1n 0.5.1**, one native input filter with the existing shared C++ core.
- Install-free path: **Voice Engine 1.1**, one Lua controller for OBS's stock filter chain.
- Reference: `reference/Zoom-H1n-Voice-Reference.json`, SHA-256 `62301ba7068fb83ca90424eed8ba3f14e2be97f9c79c89f551334ace553eab68`. Uploaded JSON matches exactly. Both uploaded Lua copies also match each other.
- Acceptable source: unclipped speech at 44.1/48 kHz, mono/stereo OBS mixer. Quiet signal, clipping, heavy noise, restricted bandwidth and gaps limit the achievable match.

## Audit and repairs

| Finding | Repair |
|---|---|
| Original Lua referenced the H1n loudness constant. It had three broad EQ bands and a sample limiter. | Keep stock Lua as manual fallback. Native path uses the 15-band reference, bounded parametric fit, high-pass, adaptive gain and reconstructed-peak lookahead. |
| Original Lua changed or removed filters by name. Partial apply could leave duplicate processing. | Private persisted ownership tag; preflight conflict checks; disabled staging and rollback on attach failure; bypass/remove limited to owned stages. |
| Native analyzer put a ~3.8 MiB reservoir and a copy on the worker stack. After lock, analyzer buffers kept growing. | Heap reservoir; in-place fit; stop feeding/resampling after lock. Retry insufficient profiles every five seconds. |
| Native compressor gain jumped at upper knee. | Continuous soft-knee curve. Cache gain smoothing coefficient. |
| Curve and meter publication could race. | Single-producer worker mailbox and atomic UI metrics. Update EQ coefficients every 32 samples. |
| Pause and stale calibration history affected gain. | Activity gate, 100 ms output feedback, pause hold, bounded trim, limiter anti-windup, reset on new profile. |
| Old filter added an offset on top of delayed samples. | Shift processed packet timestamps by the lookahead. Preserve the user's source offset. |
| Native live meter reported sample peaks as true peaks. | Measure reconstructed output peaks separately. Verify with FFmpeg outside the plugin. |

## Build and regression

Run from the `obs_plugins` directory.

```bash
make test
make asan
make host
texlua tests/test_voice_engine.lua
```

- **Host test** uses stub libobs. It covers source offsets, missing right plane, layout rejection and callback wiring.
- **DSP test** includes 44.1/48 kHz, independent true-peak metering, silence hold, a continuous compressor knee, and synthetic live profile acquisition.
- **Lua test** covers stage order, idempotence, ownership, failure rollback, denoiser availability and bypass.
- **Windows test** requires the GitHub Actions artifact and the installed OBS version. See [Actions](https://github.com/sourovdeb/obs-plugins/actions).

## Bench measurements

FFmpeg 7.1.5, independent EBU R128 meter. Three offline renders from the same Flite speech, varied by level and EQ.

| Fixture | Input LUFS-I | Input dBTP | Output LUFS-I | Output dBTP |
|---|---:|---:|---:|---:|
| Quiet | −24.4 | −9.8 | −17.8 | −3.4 |
| Bright / high-passed | −18.8 | −4.7 | −18.0 | −3.3 |
| Overlevel float / bass boost | −4.9 | +9.4 | −17.9 | −3.3 |

The third float WAV preserved overlevel samples. An overloaded mic or ADC would lose that information. The reported modeled spectral residual was 4.8–5.0 dB MAE. Loudness and peak passed on these renders. Lav tone still needs a listening comparison.

The live DSP fixture reached **−17.90 LUFS-I** on the settled 15-second window. Independent stress tests peaked at **−2.10 dBTP** in the limiter-only suite. The Windows OBS host and physical lav remained untested.

## Windows acceptance run

1. Record OBS version, mixer format, device, interface gain and branch SHA. Use a lav source in a duplicate scene collection. Keep other voice dynamics off.
2. Install the `voice-match-windows` artifact. Confirm `Voice Match H1n 0.5.1 loaded` in the OBS log. Confirm **Audio Filters** shows the filter. Record a dry source first.
3. Capture 60 seconds per condition. Include normal speech, deliberate loud and quiet phrases, pauses, plosives and fan noise. Repeat on the lav, a USB mic and a headset. Allow the filter to learn each input. Use `relearn` on device changes.
4. Record the settled processed voice with and without RNNoise. Check lip sync after filter toggles. Check a WAV/file-source replay at 44.1/48 kHz and mono/stereo. Monitor CPU and dropped audio under encoder load.
5. Measure the final encoded output with an independent meter. Keep the loudness and peak for all cases. Favor headroom when both targets cannot be reached.

```bash
ffmpeg -hide_banner -i capture.mkv -map 0:a:0 -af ebur128=peak=true -f null -
```

6. Compare dry, native and Lua takes at matched playback loudness. Rate voice body, articulation, noise, breaths, plosives, pumping and distortion. Compare the same read on the physical H1n if the recorder is available. Report missing recordings and failures.

**Acceptance:** aim for −17.92 LUFS-I on a representative settled voice capture and ≤ −2 dBTP on encoded output. Keep the peak margin ahead of loudness when the signal runs out of headroom. OBS mix gain and encoding can change peaks. Measure them separately. Real lav quality and installation require Windows OBS and recordings.

[OBS source API](https://docs.obsproject.com/reference-sources) · [OBS 32.0.4 source filtering](https://github.com/obsproject/obs-studio/blob/32.0.4/libobs/obs-source.c) · [FFmpeg ebur128](https://ffmpeg.org/ffmpeg-filters.html#ebur128)
