# Agent handover — lav guard 0.6.0

Date of this note: 2026-12-01. Repo: `sourovdeb/obs-plugins`, branch `lav-clean-0.6`. Core version string: `VM_API_VERSION` `0.6.0` in `core/include/vm_api.h`. License remains GPL-2.0-or-later. Do not paste `match_voice.py` into this tree; the formulas are already reimplemented in `core/`.

This branch is `main` plus the lav guard, then merged with `obs` at `2196704` (Voice Match 0.5.1: heap analyzer, continuous compressor knee, packet timestamps instead of a stacked sync offset, live true-peak meter, Voice Engine 1.1 Lua). Keep both. Do not “simplify” the live mailbox back to the 0.5.0 worker, and do not delete `lav.hpp` because the Lua file does not call it. The Lua file is the stock fallback. The lav DSP is only in the native core.

The user asked for something that *functions* like Dolby on an Android lav: deep, rich, clean. They did not ask for a Dolby clone, a new brand, or a second equaliser. The supplied `voice_engine.lua` and `OBS-Voice-Match-H1n-0.5.1-Windows-x64.zip` were the prototypes under doubt.

## Audit of the Lua prototype

`voice_engine.lua` (the attachment, not `scripts/voice_engine.lua`) only creates stock OBS filters. That is a real limitation, not a style issue.

- `basic_eq_filter` is three bands with crossovers at 800 Hz and 5000 Hz, ±20 dB in OBS, and the script used ±6 dB. The H1n mud cut is at 320 Hz, which falls in the low band together with the body. The mid band was hardcoded to 0. No 3.2 kHz presence peak and no 10 kHz shelf.
- `compressor_filter` used a fixed −18 dB threshold, attack 12, release 120, ratio from the slider (1–4). The matcher’s ratio is `1 + min(2, excess/6)` scaled by Control, and the threshold comes from speech RMS P70. A stock compressor can pump a lav.
- Isolation was `noise_suppress_filter` method `rnnoise`, then a compressor. RNNoise into a compressor turns residual noise up in the gaps. It does not remove another person, a TV, or music.
- `limiter_filter` is a sample-peak limiter. The script set the threshold to −3 dB. A sample peak of −2 dBFS can still read about +1 dBTP (see the legacy counterexample in `PROGRESS.md`). The script’s own log said there is no true-peak guarantee. That part was honest.
- Optional gain was `target − measured`, clamped ±12, with no true-peak check.
- Lua `script_*` callbacks do not receive audio samples. This script cannot run the matcher, a de-esser, or an expander. `with_source` returns false so the Apply button does not rebuild the property list. That return value is correct for OBS.

`scripts/voice_engine.lua` in this branch replaces that behaviour: native filters when `voice_match_h1n` is registered, otherwise a stock chain that logs the word APPROXIMATE, uses a sample-peak threshold of −2 (still not true peak), and refuses to add RNNoise when `voice_isolation_spectral` is already enabled.

## Audit of the 0.5.1 Windows zip

The zip contains `voice-match-h1n.dll`, a PDB, and `en-US.ini`. No source. Strings in the DLL match this repo’s 0.5 core: `voice_match_h1n`, `voice_isolation_spectral`, `cascade-4`, `regularized-8`, Listening / Locked / Insufficient speech. PDB paths point at `obs_plugins/core/src/` in a GitHub Actions checkout. There are no strings for a de-esser, a plosive duck, or an expander. Do not treat that DLL as 0.6. It was not loaded in OBS here, and it was not listened to.

The auditable 0.5 source is `main` of this repo (and the parent of this branch).

## What 0.6 adds

New file: `core/src/lav.hpp` (`LavGuard`). New coefficient helper: `design_bandpass` in `core/src/biquad.hpp` (RBJ, 0 dB peak).

Chain, both in `vm_engine_process` and in offline `render_once`:

```text
HPF 70 Hz
→ plosive duck          (Control)
→ EQ cascade            (Depth / Presence, unchanged solver)
→ de-esser ~6.8 kHz     (Presence)
→ downward expander     (Control)
→ linked RMS compressor (Control, unchanged solver)
→ makeup toward −17.92 LUFS (±12 dB, same AGC)
→ true-peak limiter     (ceiling −2.0 dBTP)
```

`render_once` takes the three slider fractions. `render_common` passes `depth/100`, `presence/100`, `control/100`. A call that omits them still compiles, at 0, so an old call site does not silently enable the guard. Depth does not drive a fifth colour stage; it still only scales the solved body/mud gains. The parameter is accepted so the offline and live calls stay parallel.

Live sliders are the same atomics as 0.5. Relearn sets `lav_reset` as well as `relearn`, because the worker consumes `relearn` and the audio thread owns `LavGuard`.

Cloth-rustle detection was considered and not implemented. Fricatives trip it.

Isolation is still the separate filter. Do not stack it with RNNoise.

## Constants (so the next edit does not “clean them up” by accident)

Plosive: band-pass 110 Hz, Q 1.2. Onset when the fast envelope (1.5 ms) exceeds the slow one (40 ms) by 2.5×, the fast level is above −24 dBFS, and low-band power is more than 0.55 of the full-band power. Hold 40 ms. Cut up to 8 dB times strength times Control. Release of the duck 60 ms.

De-esser: detector band-pass 6.8 kHz, Q 2.2. Cut when that band is above −36 dBFS and its power share versus the broadband envelope exceeds 0.35. Peaking cut at 6.8 kHz, Q 1.4, up to 10 dB times Presence. This is a sustained cut, not an onset detector. A steady 7 kHz tone must be reduced.

Expander: threshold −42 dBFS, ratio 1.8 downward, max 8 dB, hang 90 ms, detector release 20 ms, gain close 50 ms, gain open 5 ms. The hang, not a slow detector, is what protects word tails.

## What was measured in this sandbox

`make test` and `make asan` (g++, ASan/UBSan) and `make host` (stub libobs, not an OBS plugin):

| Check | Result |
| --- | --- |
| 30 ms 100 Hz burst, Control 1 versus 0 | −5.88 dB |
| Same tone, 250–500 ms (settled) | −0.08 dB |
| 7 kHz, Presence 1 versus 0, second half | −9.89 dB |
| Floor after a −20 dBFS tone, Control 1 versus 0 | −7.99 dB |
| Synthetic 8 s speech, sliders 75/75/45 | FFmpeg −17.80 LUFS, −7.20 dBTP, feasible |
| Reference SHA-256 | `62301ba7068fb83ca90424eed8ba3f14e2be97f9c79c89f551334ace553eab68` |
| Host stub | `HOST CHECKS PASSED` |

Silence through the guard stayed finite. No NaNs on those buffers.

## What was not measured

- No OBS process, no Windows DLL, no load of the 0.5.1 zip.
- No microphone, including the user’s lav. No listening test. “Deep, rich, clean” is the intent of the stages, not a result.
- The limiter regression is unchanged from 0.5: worst non-silence FFmpeg true peak on that set was −2.10 dBTP. Still not a proof for arbitrary input.
- Latency is a timestamp shift on the processed packet (`voice_match_filter.cpp`), not an extra source sync offset. Eye bypass skips that shift for the bypassed packets. Isolation is a separate filter and still has its own delay (~1024 samples).
- If the lav’s SNR is poor, the H1n low match will boost the noise. The code does not yet halve Depth automatically. The manual tells the operator to isolate first and back Depth off.

## Next agent

Do not add a fourth slider. Do not stack RNNoise on `voice_isolation_spectral`. Do not retune the four-band solver to “sound warmer” without a new reference measurement; warmth for this product is Depth plus the plosive duck, not a second EQ. A Windows DLL is still produced only by `Build-Windows.ps1` (or CI), then `packaging/install.ps1`. If that DLL’s version resource does not say 0.6.0, the lav stages are not in it.
