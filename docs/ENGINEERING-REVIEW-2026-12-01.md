# Independent engineering review — OBS Voice Match 0.6.0
Date: 2026-12-01. Reviewed immutable commit: 3abec6d91985b68d9ec43b57902fd2dca81007c2 (branch obs).

## Executive decision
**Conditional GO for controlled Windows trials; NO-GO for production or quality-superiority claims.** Unlike earlier versions, this source has a successful Windows CI build and downloadable artifact. No reason to rewrite from scratch. Prefer one native Voice Match filter; keep stock RNNoise optional before it. Leave Lua as a separate fallback. Do not simultaneously install competing versions or stack matching chains.

## Evidence provenance
This review inspected the branch tree, read the current source for the live matching and isolation filters, DSP processing and search, limiter and cleanup, Lua controller, packaging, workflow, comparison and test reports. Verified GitHub Actions job and artifact metadata directly. Did NOT compile the code, download/inspect the artifact bytes, launch Windows OBS, reproduce the audio measurements or conduct listening tests in this review. Repository test measurements below are reported results, not independent measurements. This is a source/CI evidence audit, not a certification.
- Latest reviewed run: [46649587417](https://github.com/sourovdeb/obs-plugins/actions/runs/46649587417), exact reviewed commit. Linux DSP tests, Windows plugin build, packaging, standalone CLI build, manifest generation and upload all successful.
- [Artifact 15489127535](https://github.com/sourovdeb/obs-plugins/actions/runs/46649587417/artifacts/15489127535), voice-match-windows, 495228 bytes, not expired when checked; expiry 2027-03-01 12:47:06 UTC. GitHub-reported archive SHA256 6c51cbe971c47f909cbe232b35bf535f56f7947d11800ed10920f0b4a1557a73. This digest identifies the outer Actions archive, not the inner DLL. Handover links older successful artifact 15488902300; update instructions to point to matching current builds and a durable release after acceptance. Verify extracted manifest commit and hashes.
- [Earlier run 46648912192](https://github.com/sourovdeb/obs-plugins/actions/runs/46648912192) also succeeded; it is not the latest reviewed build.

## Positive findings and justification
| Area | Finding | Judgment |
|---|---|---|
| Architecture | Native and CLI call shared C++ core; controls scale learned filters. | Retain. Less duplicated DSP. |
| Build | Real Windows compilation/package now succeeds in CI. | Major progress; local compiler unnecessary. |
| Limiting | Signed polyphase FIR, actual delay and monotonic deque replace absolute interpolation. Regression set worst -2.10 dBTP by FFmpeg; prior counterexample +1.00 dBTP. | Clear measured improvement over legacy limiter on fixtures. No universal ceiling proof. |
| Loudness | K-weighted channel energy and gates; reported stereo/mono tests -23/-26.01 LUFS, 44.1k -22.997. | Evidence of meter correctness on these signals. |
| Equalization | Regularized 8-band fit reduced synthetic spectral MAE to 0.36 dB; residuals -0.38/-0.85 dB at 3.2/4.48 kHz. | Better design than four independent boosts; real-speech evidence missing. |
| Learning | Worker owns resampler and FFT; atomic queue/mailbox; linked detector and per-instance state. | Appropriate direction. Test queue overruns and actual callback cost. |
| Controls | 3 sliders remain; output gain and limiting automatic. | Meets requested simplicity on native path. |
| Documentation | Recent comparisons explicitly reject unsupported quality claims; record missing tests. | Retain honesty. |
| Lua | Explicit apply/bypass/remove, UUID selection, ownership markers, conflict checks, no compiler. | Useful manual stock-chain fallback, not reference matching. |

## Comparative quality: no established 0.6 improvement
Source: validation/MOCK-COMPARISON-2026-12-01.md, QUALITY-COMPARISON-2026-12-01.md, TESTS-0.6.0.txt.
| Sound Devices lav recording | 0.5.1 LUFS-I | 0.6.0 LUFS-I | Both dBTP |
|---|---:|---:|---:|
| Scream to Whisper Astral | -18.0 | -18.0 | -3.2 |
| Whisper to Scream Astral | -17.9 | -17.9 | -3.2 |
| Whisper to Scream A10 | -17.8 | -17.8 | -5.0 |
| Scream to Whisper A10 | -18.3 | -18.3 | -3.2 |
Target -17.92 LUFS-I; tolerance ±0.25; engineering true-peak ceiling -2.0 dBTP. Three of four pass rounded loudness check; fourth misses by ~0.38 LU. Four pass reported peak check. One output sample-identical. Both versions perform similarly on this corpus. Twelve-second SI-SDR comparisons (clean 1.281→1.267, noise -1.507→-1.508, clipped 0.332→0.320) do not demonstrate fidelity gains; SI-SDR penalizes intentional EQ/phase, so they also do not establish perceptual regression. Original source not ground-truth clean. No blind listening result. The synthetic fit cannot prove H1n matching. The reference waveform and user's microphone recordings are missing from current test evidence. Dolby equivalence, dereverberation, clipping reconstruction and target-speaker separation remain unproven/unimplemented as applicable.

## Negative findings and concrete remediation
Severity: P0 = release blocker; P1 = important defect/risk; P2 = maintenance.

### P0 — Deployment/runtime evidence absent
CI compiles/links/packages, but does not run actual OBS with the DLL. Stub tests cannot verify source callbacks, ABI, timestamps, loader behavior or audio capture. The user previously reported versions failing. Acceptance: one Windows x64 OBS session with exact version, plugin path and DLL checksum; capture module-load log, screenshot of filter list, 45-second calibration plus 30-second capture; verify audible output, sliders, bypass, restart and removal. Do not count CI as runtime success.

### P0 — Installation layout/compatibility drift
The handover recommends ProgramData plugin/bin/64bit; install.ps1 copies to legacy Program Files. OBS 33 documentation describes new flattened ProgramData plugin layout (DLL at plugin folder root) with older layouts treated as legacy. Existing README references OBS 31.1.1 template and no Windows artifact, contrary to current CI. Detect installed OBS major/version and architecture before selecting path; use official version-specific docs, preserve existing copies outside loader directories, provide one artifact-based installer and rollback. Never auto-select an arbitrary recursive DLL hit. No compile dependency for deployment. Validate actual artifact structure and VC runtime dependencies from load log. Test install/uninstall on standard and portable OBS. Sources: https://obsproject.com/kb/plugins-guide ; https://obsproject.com/kb/legacy-plugin-developer-info ; https://obsproject.com/kb/legacy-plugin-locations .

### P1 — Fixed cleanup is not validated as improvement
core/src/voice_cleanup.hpp: fixed strength=1; 180 Hz and 4500 Hz complementary one-pole split, energy dominance, absolute floors, maximum cuts 6/5 dB. It is not a robust plosive or sibilance classifier: sustained low vowels and normal fricatives can trigger it. Cleanup occurs even while learning and with all three sliders zero (vm_api.cpp processing loop). Proposed solution: separate internal experiment flag, default OFF until matched-volume blind preference and consonant/vowel preservation established. Keep three UI sliders; if adopted, derive behavior from reliable calibration and relate to intended Depth/Presence control only after tests. Compare against identical engine with cleanup bypass, not only different release commits. No new algorithm for its own sake.

### P1 — Live and offline policies differ
core/src/vm_api.cpp: render_common searches -12..12 dB in 1 dB steps then local 0.25 dB refinement. Candidate selection minimizes loudness error without independently filtering peak-compliant candidates; fill_report checks afterward. Windows CLI does not use external FFmpeg meter, so internal meter is used. Live controller uses rolling/short-term feedback and stops increasing gain when limiter reduction exceeds 1 dB; this may leave high-crest-factor speech below target. Both are legitimate strategies but cannot promise equal output. Keep conservative control, retain independently measured feasible candidate, report unreachable targets and gain reduction. Explicitly label peak/loudness verification source. Compare fixed plan and live 30-second settled capture; measure final encoded mix independently. Limit candidate CPU cost; offline repeatedly renders whole WAV (~35 candidates), unsuitable for long audio without profiling.

### P1 — Learning and format lifecycle
plugin/src/voice_match_filter.cpp returns unchanged when mixer rate/channels change; no automatic recovery or warning at that point. User may assume processing still applies. Require deliberate recreation or safe non-audio-thread reset, visible Unsupported/Needs recalibration status. vm_api.cpp worker attempts fit after 30 seconds accumulated and >=24 gated frames; at 60 seconds marks insufficient and continues. 45 seconds in manual is recommendation not a guaranteed lock. Calibration profile not persisted across restart. Expose status that updates while recording; current properties text samples meter when properties are constructed, not continuous polling. Add explicit relearn action without requiring separate Lua where practical. Validate silence, fan, intermittent speech, device switches and restart. Log queue-overrun counts (currently internal) and reject unreliable calibration.

### P1 — Timing/bypass and isolation callback
voice_match_filter.cpp subtracts lookahead from packet timestamp. Actual OBS A/V capture alignment and eye-bypass discontinuity unverified. voice_isolation_filter.cpp changes parent sync offset, restores only on destruction if equal to applied value, and can call open_iso (destroy/create, allocation, logging, sync changes) from filter_audio on format change. Parent may not exist at create; eye bypass can leave stale offset. Do not enable both custom filters together. Use native RNNoise first, and compare with matcher alone. Move isolation recreation and sync mutation out of real-time audio callback; test attach/detach, eye-toggle, nonzero user sync and multiple sources. Use one latency policy, measured with loopback/clap, before stacking. OBS callback reference: https://docs.obsproject.com/reference-sources .

### P1 — Peak ceiling not proven across all cases
core/src/truepeak.hpp uses 4x 49-tap Hann-sinc detector, 8 ms delay, detector threshold -3.2 dBTP. FFmpeg reads hotter; headroom is a useful empirical mitigation. Worst tested output -2.10 dBTP leaves only 0.1 dB of engineering margin. Not mathematical guarantee. Expand randomized phase/frequency/amplitude, transient combinations, stereo and arbitrary callback boundaries, clipping, encoded AAC and resampled output, long speech. Verify output reconstruction with independent meter; count violations, report worst, do not claim clip-proof. No arbitrary increase of ceiling.

### P1 — Resource budget and test coverage
Worker path is improved; live callback still does per-sample EQ, filters, two reconstructed peak calculations, metering and gain control. Isolation uses spectral processing. No Windows CPU/RAM/p95 callback/encoder-drop or long soak data; no claim it is lightweight yet. ASan/UBSan retry passed but leak detection was disabled because of environment tracing. Test on user's Windows computer at actual OBS resolution/encoder, bypass vs match vs RNNoise+match; ten minutes each, then one hour and eight hours if feasible. Record CPU, memory, audio glitches, dropped frames, timing, overruns; assess one/two instances and scene changes. Run leak and race tests where supported.

### P2 — Lua fallback / documentation consistency
scripts/voice_engine.lua provides six manual sliders + noise checkbox; body default 1.5 dB, ratio 2, threshold -18 dBFS, sample limiter -4 dB. It is not the requested measurement-derived three-slider reference matcher. Good ownership, conflict handling and explicit button workflow. RNNoise detection checks default method (not full method enumeration); exact API/IDs and filter order need actual OBS test. Pre-attachment rollback exists, but update/reorder/enable block occurs outside protected pcall; partial updates on runtime error may escape cleanup. Improve transactional cleanup and test saved scene reload. Keep as clearly labeled alternative; do not install alongside native matcher. Root and nested README still 0.5.1; manual 0.6.0; older validation 0.5.0. Consolidate installation/usage, versioned artifacts, current vs legacy reports. Do not delete historical evidence.

## Practical acceptance sequence (one product)
1. Use latest reviewed artifact above; match manifest and OBS version. Close OBS, back up scenes and existing project plugin files. Install one version at correct path. Keep Lua disabled. No Visual Studio on user's computer.
2. Launch OBS; save exact log proving DLL loaded. Add only Voice Match H1n. Record raw and processed samples using same microphone, position and passage. 45 s learning, verify Locked, then record ≥30 s. Test sliders and bypass. Check restart, remove and re-add. If load fails, fix loader/install first, no DSP changes.
3. Independently meter raw and processed captures (e.g. ffmpeg -i INPUT -map 0:a:0 -af ebur128=peak=true -f null -). Compare target -17.92 LUFS-I ±0.25 offline, practical settled live ±0.5 LU, final true peak ≤-2.0. Record LRA, spectral residual, limiter gain, background noise and word integrity. Measure same-speaker/passage vs actual H1n WAV if available; profile JSON alone insufficient.
4. Compare 0.5.1 and 0.6 with cleanup bypass experiment on identical held-out lav/H1n samples. Loudness-normalize audition copies only; randomize labels, score intelligibility, warmth, harshness, plosives, sibilance, word endings and artifacts. Select preferred version, not highest version number.
5. Add stock RNNoise only if it improves noisy speech without damaging words. Test fans, typing, cloth rub, music and competing voices. Do not promise separation.
6. Measure CPU, memory, encoder drops, latency and long stability. If targets conflict, preserve speech quality and report tradeoff. Publish exact source SHA, artifact manifest, OBS log, metrics, before/after audio and test verdicts.

## Release gate
| Requirement | Status at audit |
|---|---|
| CI build + package exact reviewed commit | PASS (verified) |
| Regression and host-stub tests | PASS (CI verified; reported numerical data not rerun) |
| Actual Windows OBS load & audio output | NOT RUN / blocker |
| Real user lav/H1n reference comparison | NOT RUN |
| 0.6 cleanup quality benefit | NOT DEMONSTRATED |
| Peak ceiling across published fixtures | PASS as reported; general guarantee unproven |
| 4-recording loudness tolerance | PARTIAL (3/4) |
| CPU/memory/latency/soak and rollback | NOT RUN |
| Production release | NO-GO |

Recommendation: freeze features, test the existing artifact, repair deployment/runtime and then choose 0.5.1 vs 0.6 based on matched-level listening. No further speculative rewrites. This report changes no code.

## Evidence links (immutable reviewed source)
- [Repository tree](https://github.com/sourovdeb/obs-plugins/tree/3abec6d91985b68d9ec43b57902fd2dca81007c2)
- [Installation handover](https://github.com/sourovdeb/obs-plugins/blob/3abec6d91985b68d9ec43b57902fd2dca81007c2/obs_plugins/INSTALL-AND-AGENT-HANDOVER.md)
- [Mock comparison](https://github.com/sourovdeb/obs-plugins/blob/3abec6d91985b68d9ec43b57902fd2dca81007c2/obs_plugins/validation/MOCK-COMPARISON-2026-12-01.md)
- [Quality comparison](https://github.com/sourovdeb/obs-plugins/blob/3abec6d91985b68d9ec43b57902fd2dca81007c2/obs_plugins/validation/QUALITY-COMPARISON-2026-12-01.md)
- [Core processing](https://github.com/sourovdeb/obs-plugins/blob/3abec6d91985b68d9ec43b57902fd2dca81007c2/obs_plugins/core/src/vm_api.cpp)
- [Cleanup](https://github.com/sourovdeb/obs-plugins/blob/3abec6d91985b68d9ec43b57902fd2dca81007c2/obs_plugins/core/src/voice_cleanup.hpp)
- [Limiter](https://github.com/sourovdeb/obs-plugins/blob/3abec6d91985b68d9ec43b57902fd2dca81007c2/obs_plugins/core/src/truepeak.hpp)
- [Plugin matching glue](https://github.com/sourovdeb/obs-plugins/blob/3abec6d91985b68d9ec43b57902fd2dca81007c2/obs_plugins/plugin/src/voice_match_filter.cpp)
- [Isolation glue](https://github.com/sourovdeb/obs-plugins/blob/3abec6d91985b68d9ec43b57902fd2dca81007c2/obs_plugins/plugin/src/voice_isolation_filter.cpp)
- [Lua fallback](https://github.com/sourovdeb/obs-plugins/blob/3abec6d91985b68d9ec43b57902fd2dca81007c2/obs_plugins/scripts/voice_engine.lua)
- [Installer](https://github.com/sourovdeb/obs-plugins/blob/3abec6d91985b68d9ec43b57902fd2dca81007c2/obs_plugins/packaging/install.ps1)
