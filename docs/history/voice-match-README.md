# OBS Voice Match (historical plugin notes)

Copied from the private `obs_plugins` snapshot (commit `09f1afd`, 25 Nov 2026). Current 0.5.0 source and docs: [`obs_plugins/README.md`](../../obs_plugins/README.md).

Audio filter that matches a live microphone to a Zoom H1n-style reference profile, then lands loudness at **-17.92 LUFS** under a **-2.0 dBTP** ceiling.

Blueprint: [`legacy/obs/obs/blueprints/voice-match-blueprint.json`](../../legacy/obs/obs/blueprints/voice-match-blueprint.json) (v0.3, 25 Nov 2026). Companion design: voice isolation should run *before* this filter ([`legacy/obs/obs/blueprints/voice-isolation-blueprint.md`](../../legacy/obs/obs/blueprints/voice-isolation-blueprint.md)).

## Status (as of 25 Nov 2026)

The maths, limiter design, slider rules and validation targets are written up in the blueprint. The plugin still needed a Windows or macOS build in OBS's CI. The C core (`vmcore`) was specified as header-only C11 with no OBS dependency so it can be tested standalone. Source files from that work were not in the collection folder yet; they are now in `obs_plugins/`.

## Two builds (same formula)

| Build | Path (as specified then) | When to use |
| --- | --- | --- |
| Python script | `obs/script/voice_match.py` | First. Needs no compiler. Point it at a raw 30–60 s WAV of the microphone (filters off). It can render the matched WAV and can push an *approximate* mapping into OBS's stock filters. |
| Plugin | `obs/plugin/` (id: `voice_match_filter`) | Live correction. Based on the [obs-plugintemplate](https://github.com/obsproject/obs-plugintemplate) (GPL-2.0). |

The stock 3-band EQ cannot separate mud (320 Hz) from body, and the stock limiter is sample-peak rather than true-peak. Treat any stock-filter mapping as approximate; the matched WAV is the honest reference.

## Sliders

Defaults are the matcher's defaults. They scale a solved curve; they do not add a second colour.

| Slider | Default | Scales |
| --- | --- | --- |
| Depth | 75 | Body (140 Hz) and mud (320 Hz) |
| Presence | 75 | Presence (3.2 kHz) and air (10 kHz shelf) |
| Control | 45 | Compressor ratio only (threshold stays as solved) |

There is no Level slider: loudness is computed. The status line is Listening or Locked. Re-learn by turning the eye off and on.

## Processing order (plugin)

1. 70 Hz 2-pole high-pass
2. Body / mud / presence peaking and air high shelf, gains = solved × slider / 100
3. Compressor (only if ratio > 1.02), ratio scaled by Control
4. Lander gain toward -17.92 LUFS
5. Zero-overshoot lookahead limiter at -2.0 dBTP (5 ms lookahead, 60 ms release)

Until the filter is locked, audio passes through unchanged. Learning needs about 45 seconds enabled and at least 8 gated frames. Correction fades in over 2 seconds.

At 44.1 kHz the processing chain works, but learning waits for a proper resampler (integer decimation only works at 48 kHz today).

## Intended chain

Voice isolation, then Voice Match, then nothing else on that source (no extra gain, compressor or limiter).
