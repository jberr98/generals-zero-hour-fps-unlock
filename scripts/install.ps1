# Copies bin/dinput8.dll into the game installation.
# Writes OUTSIDE the sandbox: requires an explicit -Yes.
param(
	[string]$GameDir = 'C:\Programas\Steam\steamapps\common\Command & Conquer Generals - Zero Hour',
	[switch]$Yes,
	[switch]$Force
)
$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent $PSScriptRoot
$src = Join-Path $root 'bin\dinput8.dll'
if (-not (Test-Path $src)) { throw "Missing $src; run scripts\build.ps1 first" }
if (-not (Test-Path $GameDir)) { throw "Game folder not found: $GameDir" }

$dest = Join-Path $GameDir 'dinput8.dll'
if (-not $Yes) {
	Write-Host "Will copy $src -> $dest"
	Write-Host "Confirm with: powershell -File scripts\install.ps1 -Yes"
	exit 1
}

if (Test-Path $dest) {
	if (-not $Force) { throw "$dest already exists (another ASI loader?). Use -Force to back it up as .bak" }
	Move-Item $dest "$dest.bak" -Force
	Write-Host "Backup: $dest.bak"
}

Copy-Item $src $dest -Force
Write-Host "Installed: $dest"
