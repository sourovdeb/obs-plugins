# OBS lav voice prototype

**Target: Zoom H1n speech.** Use **Voice Match H1n** for reference-based processing. Use **Voice Engine Lua** for a stock-OBS trial. Choose one per source.

| What you want | Use this |
|---|---|
| Reference tone, adaptive loudness, true-peak detection | Voice Match H1n 0.5.1 native filter |
| Quick lav cleanup inside OBS | Voice Engine 1.1 Lua |

## Native filter

1. Install the Windows x64 build for your OBS version. See [Windows build instructions](https://github.com/sourovdeb/obs-plugins/blob/obs/obs_plugins/README.md#obs-plugin) and [build status](https://github.com/sourovdeb/obs-plugins/actions).
2. Open **Lav source → Filters → + → Voice Match H1n**.
3. Set OBS to **48 kHz**, mono or stereo. Set your interface gain first. Speak loudly without input clipping. Aim for peaks around **−12 to −6 dBFS** before filtering.
4. Read for about **45 seconds**. Use normal speaking distance. Include pauses and louder phrases. Check **Help → Log Files** for `Voice Match state: Locked`. Reopen Filters for updated meter readings.
5. Record another 30–60 seconds. Compare at matched playback volume. Measure the encoded recording.

**Processing:** 70 Hz high-pass → reference-based parametric EQ → compression → adaptive gain → lookahead limiter.

| Reference field | Value | How it is used |
|---|---:|---|
| Integrated loudness | −17.92 LUFS | Target where headroom permits |
| True peak | −1.86 dBTP | Original measurement. Prototype targets ≤ −2 dBTP under test. |
| Spectrum | 15 bands | Fits a bounded correction after learning |
| Active-frame RMS and spread | −17.4 dBFS, 11.96 dB | Starting points for matching dynamics |
| Loudness range | 8.8 LU | Reference context |

If you switch microphones, recreate the filter or use the [relearn hotkey](https://github.com/sourovdeb/obs-plugins/blob/obs/obs_plugins/scripts/voice_match.lua). For fan noise, try OBS **Noise Suppression → RNNoise** ahead of Voice Match. Compare consonants and breaths. Use one denoiser.

## Lua trial

1. Unload the previous script. Disable its `VE 01` through `VE 05` filters in the lav's **Filters** panel. Disable any other compressor or EQ on that source.
2. Open **Tools → Scripts → +**. Add [`voice_engine.lua`](scripts/voice_engine.lua).
3. Select your lav. Click **Apply / restore**. Record 30 seconds. Use **Bypass for comparison** to record the same passage again.
4. Adjust one control at a time. Click **Apply** after changes.

| If you hear | Try |
|---|---|
| Thin voice | Start at +1.5 dB Body. Raise by 0.5 dB at a time. |
| Rumble or boom | Reduce Body. Move the lav away from fabric. For persistent rumble, use a high-pass before the chain. |
| Hiss or sharp S sounds | Leave Highs at 0 dB. Try −1 dB. |
| Fan or room noise | Compare RNNoise on and off. |
| Peaks jump or words disappear | Start at 2:1, −18 dBFS. Lower threshold for more compression. Raise it if syllables flatten. |
| Output sits too low | Raise Output trim by 1 dB. Record again. Stop before limiting becomes audible. |

The Lua chain uses broad OBS EQ bands, optional RNNoise, compression, trim and a sample limiter. It performs manual color and level adjustment. Use **Remove Voice Engine filters** to remove its stages. OBS saves filters with the source. Removing the script leaves its applied filters attached.

## Listening and level checks

- Record the same passage twice. Keep mic and distance fixed. Use plosives, S sounds, pauses, quiet phrases and loud phrases.
- Match playback loudness before judging. Listen for body, articulation, breaths and pumping.
- Verify final capture near **−18 LUFS-I** with peaks **≤ −2 dBTP**. Keep extra headroom for the mix and encoding.
- Lower upstream gain if input clips. Clipping, fabric rub, room echo and missing bandwidth constrain the match.
- See the [agent handover](AGENT-HANDOVER-VOICE-ENGINE.md) for measurements and the Windows acceptance run.

[OBS Lua docs](https://docs.obsproject.com/scripting) · [OBS 32.0.4 EQ source](https://github.com/obsproject/obs-studio/blob/32.0.4/plugins/obs-filters/eq-filter.c) · [OBS noise suppression](https://obsproject.com/kb/noise-suppression-filter)
