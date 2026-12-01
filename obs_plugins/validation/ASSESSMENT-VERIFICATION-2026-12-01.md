# Assessment verification — 1 December 2026

Verdict: suitable for supervised trials.
Production readiness remains unestablished.

Reviewed the supplied assessment.
Checked current repository evidence.
Checked GitHub Actions results.
Checked OBS installation guidance.
No audio tests were rerun.
No Windows runtime was exercised.

## Claim verification

| Claim | Finding | Evidence or qualification |
|---|---|---|
| Windows compilation passed | Confirmed | Run 46649587417 succeeded |
| DSP regressions passed | Confirmed | CI and saved test logs |
| OBS runtime unverified | Confirmed | No runtime acceptance evidence |
| Audio improvement unproven | Confirmed | Measurements cannot establish preference |
| Four-recording table | Confirmed | MOCK-COMPARISON-2026-12-01.json |
| Three loudness passes | Confirmed | Accepted interval −18.17 through −17.67 LUFS |
| A10 scream–whisper fails | Confirmed | −18.3 is 0.38 LU below target |
| Neither version demonstrates superiority | Supported for these comparisons | Equal rounded LUFS cannot establish waveform equality |
| Shared engine avoids duplication | Supported structurally | Live/offline gain policies still differ |
| Limiter defect addressed | Supported on regression fixtures | Worst tested non-silence result −2.10 dBTP |
| Eight-band EQ promising | Qualified | Synthetic MAE 0.36 dB; lav fit MAE roughly 3.91–5.51 dB |
| Three-slider interface good | Design opinion | Cleanup remains fixed-strength |
| CI eliminates local compilation | Confirmed for installation | DSP edits still require CI compilation |
| Isolation needs testing | Confirmed | Noise reduction alone cannot establish speech preservation |
| De-essing may suppress consonants | Plausible risk | Detector has no phoneme recognition |
| CPU efficiency unknown | Confirmed | No Windows recording benchmark |
| Installer needs revision | Confirmed | Developer installer targets legacy Program Files |
| Ready for controlled testing | Reasonable recommendation | Requires rollback and supervised capture |

## Interpretation corrections

Matching loudness is one criterion.
It cannot measure warmth or clarity.
Waveform comparisons found three differences.
One recording remained sample-identical.
Those differences establish no preference.

Eight-band fitting is conditional.
The solver also uses four bands.
Synthetic fitting success has limited scope.
Lav recordings retain spectral residuals.
Their speakers and rooms differ.
Those residuals cannot isolate microphone quality.

The limiter has engineering margin.
Its detector targets −3.2 dBTP.
FFmpeg verifies the regression fixtures.
Arbitrary-input guarantees remain unsupported.

The mock host exercises callbacks.
It cannot reproduce Windows OBS.
Sanitizers passed with leaks disabled.
Leak coverage remains unavailable.

OBS still documents legacy installation.
ProgramData is its recommended layout.
“Paths changed” needs that qualification.
The legacy installer also prints outdated sync guidance.
The matcher now shifts packet timestamps.

## Updated delivery evidence

Source commit: 3abec6d91985b68d9ec43b57902fd2dca81007c2
Build run: 46649587417
Artifact: voice-match-windows
Artifact ID: 15489127535
Run result: success
Artifact expiry flag: false when checked

Download:
https://github.com/sourovdeb/obs-plugins/actions/runs/46649587417/artifacts/15489127535

This package includes deployment guidance.
The workflow includes build provenance.
Verify the downloaded manifest locally.
A build pass establishes compilation.
Runtime acceptance remains a separate step.

## Remediation order

1. Install the packaged plugin layout.
2. Keep rollback copies outside loaders.
3. Disable duplicate project filter chains.
4. Verify loading and ten-minute capture.
5. Measure CPU, memory, and dropouts.
6. Compare loudness-matched voice recordings.
7. Test restart and device changes.
8. Tune DSP after identifying failures.

Freeze feature expansion during acceptance.
Continue fixing reproduced defects.
The assessment supports this priority.
An architectural rewrite lacks supporting evidence.

Existing installation and agent instructions:
../INSTALL-AND-AGENT-HANDOVER.md

Official installation reference:
https://obsproject.com/kb/plugins-guide
