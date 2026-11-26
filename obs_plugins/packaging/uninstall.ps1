# Removes the Voice Match plugin files this installer copies.
# Does not remove OBS, scripts you added by path, or any other plugin.
#Requires -Version 5.1
[CmdletBinding()]
param(
    [string]$ObsRoot = ""
)

$ErrorActionPreference = "Stop"
$Name = "voice-match-h1n"

function Find-ObsRoot {
    param([string]$Hint)
    if ($Hint -ne "") { return (Resolve-Path -LiteralPath $Hint).Path }
    $guess = Join-Path $env:ProgramFiles "obs-studio"
    if (Test-Path -LiteralPath $guess) { return (Resolve-Path -LiteralPath $guess).Path }
    throw "OBS was not found. Re-run with -ObsRoot."
}

$obs = Find-ObsRoot -Hint $ObsRoot
$dll = Join-Path $obs "obs-plugins\64bit\$Name.dll"
$data = Join-Path $obs "data\obs-plugins\$Name"

if (Test-Path -LiteralPath $dll) {
    Remove-Item -LiteralPath $dll -Force
    Write-Host "Removed $dll"
} else {
    Write-Host "No DLL at $dll"
}
if (Test-Path -LiteralPath $data) {
    Remove-Item -LiteralPath $data -Recurse -Force
    Write-Host "Removed $data"
} else {
    Write-Host "No data directory at $data"
}
Write-Host "If you added isolate_voice.lua or voice_match.lua, remove them in OBS: Tools > Scripts."
Write-Host "Restart OBS."
