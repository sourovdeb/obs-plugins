# Progress

## 0.6.0

Added dynamic de-essing and bass-burst control. Shared live/offline implementation. Tested with downloaded raw lav recordings. See MANUAL-0.6.md and AGENT-NOTE-0.6.md.


## 2026-12-01 — Lav prototype

- Audited both identical Lua uploads. Confirmed checksum against the versioned H1n reference.
- Added Voice Engine 1.1. Stock-filter fallback and controller regression.
- Hardened native Voice Match 0.5.1. Heap-backed analyzer, bounded learning, smooth trim, independent limiter verification, and packet timestamp compensation.
- See [setup](README-Voice-Engine.md) and [validation handover](AGENT-HANDOVER-VOICE-ENGINE.md).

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
