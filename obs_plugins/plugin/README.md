# voice-match-h1n

OBS plugin half of Voice Match. The engineering notes, the CLI, and the measured results are in the parent [README](../README.md) and [validation/VALIDATION.md](../validation/VALIDATION.md).

This directory is the OBS 31.1.1 plugin template. `src/plugin-main.cpp` registers `voice_match_h1n` and `voice_isolation_spectral`. Both call `../core`. Do not configure this directory on its own if you only want the CLI; build the parent `CMakeLists.txt` or the Makefile for that.

Windows, from the repository root, with PowerShell 7:

```powershell
$env:CI = "true"
./obs_plugins/plugin/.github/scripts/Build-Windows.ps1
```

That script compiles OBS. It is not run in the Linux sandbox that produced this tree. `packaging/install.ps1` installs a DLL only when one is already built.
