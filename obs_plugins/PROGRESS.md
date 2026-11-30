# Progress

## 2026-12-01 — 0.6.0 lav guard

On branch `lav-clean-0.6`. The 0.5 chain was HPF, the H1n EQ, one compressor, makeup, limiter. The attached Lua prototype only stacked stock OBS filters (3-band EQ at 800 Hz / 5 kHz, RNNoise, sample-peak limiter at −3). The 0.5.1 Windows zip is that 0.5 core without source and without a de-esser, plosive duck, or expander. Details: `docs/AGENT-HANDOVER-0.6.md`.

Added `core/src/lav.hpp` and wired it into `vm_engine_process` and `render_once`:

HPF → plosive (Control) → EQ → de-esser (Presence) → expander (Control) → compressor → makeup → limiter.

`make test`, `make asan`, and `make host` passed on this machine (g++). Measured here, not on a lav and not in OBS:

- 30 ms 100 Hz burst, Control 100 vs 0: −5.88 dB. Settled part of the same tone: −0.08 dB.
- 7 kHz, Presence 100 vs 0: −9.89 dB.
- Quiet floor after a tone, Control 100 vs 0: −7.99 dB.
- Synthetic 8 s render at 75/75/45 still feasible: FFmpeg −17.80 LUFS, −7.20 dBTP.

No Windows DLL from this sandbox. No listening test. The limiter’s old regression result (−2.10 dBTP worst non-silence on that set) is unchanged and is still not a proof for every input.

## 2026-11-26 — 0.5.0 core, filters, scripts

Shipped from this Linux sandbox (g++ 12.2, no CMake, no libobs, no Visual Studio):

- Shared C++ core and `voice-match` CLI. `make test` passed, including an independent FFmpeg ebur128 check. `make asan` passed on the same sources.
- Legacy absolute-magnitude limiter reproduced: sample peak −2.00 dBFS, FFmpeg true peak +1.00 dBTP on the 12 kHz, phase π/4, faded counterexample. The new limiter's worst non-silence FFmpeg true peak on the regression set was −2.10 dBTP with the detector aimed at −3.2 dBTP. An internal target of −2.3 was measured and was not enough. This is not a proof for arbitrary input.
- Plugin sources `voice_match_h1n` and `voice_isolation_spectral` compile and their callbacks run against a stub libobs (`make host`). That binary is not an OBS plugin and was not loaded by OBS.
- Lua RNNoise controller, Lua relearn hotkey, Python APPROXIMATE stock chain, `install.ps1` / `uninstall.ps1`. The installer refuses to invent a DLL.
- GitHub Actions workflow: Ubuntu `make test` + `make host`, Windows template build. The Windows DLL exists only after that job succeeds.

Not done, and not claimed:

- No real H1n, USB, headset, or laptop WAV. Synthetic speech render is not that test.
- No listening test, no OBS log, no capture parity, no 8-hour soak, no CPU/dropout figures from a live mix.
- Reference SHA-256 checked: `62301ba7068fb83ca90424eed8ba3f14e2be97f9c79c89f551334ace553eab68`.
