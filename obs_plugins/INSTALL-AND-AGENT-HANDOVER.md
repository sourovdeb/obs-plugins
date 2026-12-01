# Installation and agent handover
Date: 2026-12-01
Repository: sourovdeb/obs-plugins
Delivery branch: obs

## Evidence
Downloaded four Sound Devices lav recordings. Compared 0.5.1 and 0.6.0. Both passed three loudness checks. Both missed the fourth tolerance. Core and mock-host tests passed. ASan/UBSan passed with leak-detection disabled. Environment tracing blocked leak checks.

Additional speech tests added noise/clipping. They established no fidelity improvement. SI-SDR penalizes EQ and phase. It cannot establish listening preference. No listening verdict was obtained. The user's lav remains untested. Windows OBS capture remains untested.

The execution environment became unavailable. This update documents deployment requirements. Windows build and DSP tests passed. Run 46649587417 produced voice-match-windows.
Source commit 3abec6d91985b68d9ec43b57902fd2dca81007c2.
Artifact ID 15489127535.
Download https://github.com/sourovdeb/obs-plugins/actions/runs/46649587417/artifacts/15489127535
This build includes manifest packaging. Check BUILD-MANIFEST.json after extracting.
Windows runtime loading remains unverified.

See validation/MOCK-COMPARISON-2026-12-01.md and validation/QUALITY-COMPARISON-2026-12-01.md.

## Runtime and builds
User computer runs Windows OBS x64. Local compilation is outside deployment.
Visual Studio belongs on CI. CMake belongs on CI.
Use GitHub Actions for builds. Download the matching Windows artifact.
The workflow is .github/workflows/obs-plugins.yml.
Artifact name is voice-match-windows.
Match the artifact's source commit. Check both job results.
Archive the ZIP after downloading. Record its SHA256 and commit.
Actions artifacts can expire.

Native DSP changes require compilation. Perform those builds on CI.
Lua and configuration remain editable. They cannot change native DSP.
A DLL replacement delivers DSP upgrades.
If Actions fails, repair CI. Never redirect compilation onto the user.

## Installation
1. Identify OBS version and architecture.
2. Export the scene collection.
3. Close OBS before file changes.
4. Download the verified CI artifact.
5. Extract its outer artifact ZIP.
6. Find the packaged plugin ZIP.
7. Inspect its directory structure.
8. Install one matching plugin tree.
9. Reopen OBS and inspect logs.
10. Add Voice Match H1n once.

For standard Windows installation, target:
C:\ProgramData\obs-studio\plugins\voice-match-h1n\bin\64bit\voice-match-h1n.dll
C:\ProgramData\obs-studio\plugins\voice-match-h1n\data\locale\en-US.ini

The folder and DLL names match.
Portable OBS needs its configured path.
Inspect package structure before copying.
Avoid another nested plugin-name directory.

The repository's packaging/install.ps1 targets Program Files.
It also searches build directories.
Treat it as a developer utility.
Use the packaged installation layout above.
Its sync-offset message is outdated.
Matcher compensation uses packet timestamps.

If loading fails, inspect OBS logs.
Record missing dependency names exactly.
Runtime redistributables may be required.
Install only the identified runtime.
A compiler is not runtime software.

## One processing chain
Use one microphone source.
Optional OBS RNNoise comes first.
Voice Match H1n follows it.
Start with defaults 75/75/45.
Read normally through calibration.
Compare bypass at matched loudness.

Native processing includes these stages:
- High-pass filtering
- Learned reference EQ
- Dynamic low/high attenuation
- Compression
- Loudness gain
- Peak limiting

These extend beyond noise isolation.
The reference JSON supplies targets.
It cannot encode microphone identity.
Depth and Presence scale EQ corrections.
Control adjusts compression.
Current cleanup strength remains fixed.
Zero sliders do not bypass processing.
Use the filter eye for bypass.

Select noise suppression through listening.
OBS documents higher RNNoise CPU use.
Speex offers configurable suppression.
Excessive suppression can distort speech.
Do not stack the spectral isolator.
It needs separate performance validation.

## Existing tools and rollback
Inventory this project's filters and scripts.
Save screenshots and settings first.
Disable duplicate project processing chains.
Disable automatic Lua chain recreation.
Archive prior plugin DLLs outside loaders.
Record their paths and hashes.
Keep unrelated plugins intact.
Retain rollback until capture succeeds.
Then remove obsolete project copies.

The Lua fallback creates OBS filters.
It lacks the native matching algorithm.
The native plugin runs without Lua.
Python controllers are optional.
The CLI serves offline validation.
Resolve tools belong to another application.
Leave those installations intact.

## CPU and latency
Windows CPU use remains unmeasured.
No percentage guarantee is available.
The cleanup uses per-sample filters.
It adds no FFT or lookahead.
The matcher includes learning work.
Its limiter adds eight milliseconds.
Denoising contributes additional processing.

Measure with the user's recording settings.
Record ten minutes per condition.
Compare bypass, matcher, and RNNoise+matcher.
Use identical sources and encoders.
Log OBS CPU and process memory.
Log rendering and encoding lag.
Check clicks, dropouts, and sync.
Check whispering, shouting, and pauses.
Repeat while other workloads run.
Measure settling after calibration completes.
Publish measurements with hardware details.

## Upgrade acceptance
CI must pass before Windows packaging.
Include source commit and artifact checksums.
Include this handover with artifacts.
Check DLL loading in Windows OBS.
Check filter creation and shutdown.
Check restart and device changes.
Check rollback using the archived DLL.
Check learned-state behavior after restart.
Recalibration is currently required.

Do not combine the two implementations.
lav-clean-0.6 contains different cleanup algorithms.
Reconcile deliberately using comparisons first.

## Quality limits and next work
Dolby equivalence remains unestablished.
Universal drastic improvement is unsupported.
Clipping and missing frequencies limit recovery.
The tested cleanup barely changed fidelity.
Strong bass can trigger attenuation.
High-band detection can dull consonants.
Noise can rise with makeup gain.
Offline gain differs from live gain.

Prioritize user listening and CPU measurement.
Use level-matched before/after recordings.
Then tune thresholds using those recordings.
Expose cleanup strength before increasing complexity.
Retain tests for silence and stereo.
Keep sustained-vowel preservation as a regression.
Confirm live/offline policies explicitly.

## Documentation alignment
OBS documents suppression, compression, and limiting.
Matching categories does not certify performance.
Dolby documents dynamic EQ and de-essing.
It also includes widening and fades.
The live voice chain has narrower scope.
Its quality must be demonstrated separately.

References:
https://obsproject.com/kb/plugins-guide
https://obsproject.com/kb/noise-suppression-filter
https://obsproject.com/kb/compressor-filter
https://obsproject.com/kb/limiter-filter
https://dolbyon.dolby.io/hc/en-us/articles/18150353136015-What-audio-effects-does-Dolby-On-apply-to-my-recordings

## Assessment verification

Read validation/ASSESSMENT-VERIFICATION-2026-12-01.md.
Feature expansion pauses for acceptance.
Fix reproduced defects during testing.
Use packaged installation for user deployment.
