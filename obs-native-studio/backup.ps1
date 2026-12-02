# Run with OBS closed. Backups can contain credentials. Never commit them.
[CmdletBinding()]
param([string]$Destination = (Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'OBS-Studio-Backups'))
$ErrorActionPreference = 'Stop'
if (Get-Process obs64,obs32 -ErrorAction SilentlyContinue) { throw 'Close OBS before backup.' }
$obsConfig = Join-Path $env:APPDATA 'obs-studio'
if (-not (Test-Path -LiteralPath $obsConfig)) { throw 'OBS configuration not found. Check portable installation paths.' }
$backupDir = Join-Path $Destination (Get-Date -Format 'yyyyMMdd-HHmmss-fff')
New-Item -ItemType Directory -Path $backupDir | Out-Null
Copy-Item -LiteralPath $obsConfig -Destination (Join-Path $backupDir 'obs-studio') -Recurse
$obsExe = Join-Path $env:ProgramFiles 'obs-studio\bin\64bit\obs64.exe'
$version = if (Test-Path -LiteralPath $obsExe) { (Get-Item -LiteralPath $obsExe).VersionInfo.FileVersion } else { 'Locate portable/custom installation' }
$inventory = [ordered]@{
  captured_at=(Get-Date).ToString('o')
  obs_version=$version
  configuration=$obsConfig
  backup=$backupDir
  graphics=@(Get-CimInstance Win32_VideoController | Select-Object Name,DriverVersion)
  audio=@(Get-CimInstance Win32_SoundDevice | Select-Object Name,Status)
  disks=@(Get-CimInstance Win32_LogicalDisk -Filter 'DriveType=3' | Select-Object DeviceID,FreeSpace,Size)
}
$inventory | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $backupDir 'inventory.json') -Encoding UTF8
Write-Host "Backup saved: $backupDir"
Write-Host 'Keep this backup private. Read SETUP.md next.'
