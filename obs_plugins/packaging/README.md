# Windows deployment

Use the GitHub Actions plugin ZIP.
Local compilation is unnecessary.
See ../INSTALL-AND-AGENT-HANDOVER.md.

## Script status

install.ps1 targets legacy Program Files.
uninstall.ps1 removes that legacy layout.
Both are developer utilities currently.
The installer searches build directories.
Its sync-offset message is outdated.

## Packaged installation

Close OBS before changing files.
Extract the packaged plugin tree.
Place voice-match-h1n under this directory.

```text
C:\ProgramData\obs-studio\plugins
```

Expected files follow this layout.

```text
voice-match-h1n/bin/64bit/voice-match-h1n.dll
voice-match-h1n/data/locale/en-US.ini
```

Retain rollback outside plugin directories.
Inspect legacy locations for duplicate DLLs.
Archive project duplicates before restarting OBS.
Portable installs require their configured directory.
Read the handover before deployment.

https://obsproject.com/kb/plugins-guide
