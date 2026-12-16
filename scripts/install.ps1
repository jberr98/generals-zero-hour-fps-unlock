# Copies fps-unlock.dll (core) and one connector into the game installation.
# Writes OUTSIDE the sandbox: requires an explicit -Yes and -GameDir.
param(
	[string]$GameDir = '',
	[ValidateSet('dinput8','winmm')]
	[string]$Connector = 'dinput8',
	[switch]$Yes,
	[switch]$Force
)
$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent $PSScriptRoot
$core = Join-Path $root 'bin\fps-unlock.dll'
$conn = Join-Path $root "bin\connectors\$Connector.dll"
if (-not (Test-Path $core)) { throw "Missing $core; run scripts\build.ps1 first" }
if (-not (Test-Path $conn)) { throw "Missing $conn; run scripts\build.ps1 first" }
if ([string]::IsNullOrWhiteSpace($GameDir)) {
	throw 'Missing -GameDir. Example: powershell -File scripts\install.ps1 -Yes -Connector dinput8 -GameDir "C:\Steam\steamapps\common\Command & Conquer Generals - Zero Hour"'
}
if (-not (Test-Path $GameDir)) { throw "Game folder not found: $GameDir" }

$destCore = Join-Path $GameDir 'fps-unlock.dll'
$destConn = Join-Path $GameDir "$Connector.dll"

if (-not $Yes) {
	Write-Host "Will copy $core -> $destCore"
	Write-Host "Will copy $conn -> $destConn"
	Write-Host "Confirm with: powershell -File scripts\install.ps1 -Yes -GameDir <game folder> [-Connector dinput8|winmm]"
	exit 1
}

if (Test-Path $destConn) {
	if (-not $Force) { throw "$destConn already exists (another mod/ASI loader?). Use -Force to back it up as .bak" }
	$backup = "$destConn.bak"
	if (Test-Path $backup) { $backup = "$destConn.$(Get-Date -Format 'yyyyMMdd-HHmmss').bak" }
	Move-Item $destConn $backup
	Write-Host "Backup: $backup"
}

Copy-Item $core $destCore -Force
Copy-Item $conn $destConn -Force
Write-Host "Installed: $destCore"
Write-Host "Installed: $destConn (connector: $Connector)"
