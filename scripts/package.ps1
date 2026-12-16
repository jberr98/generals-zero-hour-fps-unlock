# Builds the single release ZIP (core + connectors + docs).
param(
	[string]$Version = 'v1.0.1'
)
$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent $PSScriptRoot
$bin = Join-Path $root 'bin'
$stage = Join-Path $bin 'package'
$zip = Join-Path $bin "generals-zero-hour-fps-unlock-$Version.zip"

if (-not (Test-Path (Join-Path $bin 'fps-unlock.dll'))) {
	throw 'Missing bin\fps-unlock.dll; run scripts\build.ps1 first'
}

if (Test-Path $stage) { Remove-Item $stage -Recurse -Force }
New-Item -ItemType Directory -Path $stage -Force | Out-Null
New-Item -ItemType Directory -Path (Join-Path $stage 'docs') -Force | Out-Null

$files = @(
	@('bin\fps-unlock.dll', 'fps-unlock.dll'),
	@('bin\connectors\dinput8.dll', 'dinput8.dll'),
	@('bin\connectors\winmm.dll', 'winmm.dll'),
	@('fps-unlock.ini.example', 'fps-unlock.ini.example'),
	@('INSTALL.txt', 'INSTALL.txt'),
	@('README.md', 'README.md'),
	@('README.es.md', 'README.es.md'),
	@('README.pt-BR.md', 'README.pt-BR.md'),
	@('DISCLAIMER.md', 'DISCLAIMER.md'),
	@('CONTRIBUTING.md', 'CONTRIBUTING.md'),
	@('LICENSE', 'LICENSE'),
	@('docs\REVERSE_ENGINEERING.md', 'docs\REVERSE_ENGINEERING.md')
)
foreach ($f in $files) {
	Copy-Item (Join-Path $root $f[0]) (Join-Path $stage $f[1]) -Force
}

Compress-Archive -Path (Join-Path $stage '*') -DestinationPath $zip -Force
Remove-Item $stage -Recurse -Force
Write-Host "Package: $zip"
