# Builds the single release ZIP with a clean drop-in layout:
#   generals-zero-hour-fps-unlock/
#     INSTALL.txt, fps-unlock.dll, fps-unlock.ini.example
#     connectors/  (dinput8.dll, winmm.dll - pick one)
#     docs/        (README translations, license, notes)
param(
	[string]$Version = 'v1.0.2'
)
$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent $PSScriptRoot
$bin = Join-Path $root 'bin'
$stage = Join-Path $bin 'package'
$app = Join-Path $stage 'generals-zero-hour-fps-unlock'
$zip = Join-Path $bin "generals-zero-hour-fps-unlock-$Version.zip"

if (-not (Test-Path (Join-Path $bin 'fps-unlock.dll'))) {
	throw 'Missing bin\fps-unlock.dll; run scripts\build.ps1 first'
}

if (Test-Path $stage) { Remove-Item $stage -Recurse -Force }
New-Item -ItemType Directory -Path (Join-Path $app 'connectors') -Force | Out-Null
New-Item -ItemType Directory -Path (Join-Path $app 'docs') -Force | Out-Null

$files = @(
	@('bin\fps-unlock.dll', 'fps-unlock.dll'),
	@('bin\connectors\dinput8.dll', 'connectors\dinput8.dll'),
	@('bin\connectors\winmm.dll', 'connectors\winmm.dll'),
	@('fps-unlock.ini.example', 'fps-unlock.ini.example'),
	@('INSTALL.txt', 'INSTALL.txt'),
	@('README.md', 'docs\README.md'),
	@('README.es.md', 'docs\README.es.md'),
	@('README.pt-BR.md', 'docs\README.pt-BR.md'),
	@('DISCLAIMER.md', 'docs\DISCLAIMER.md'),
	@('CONTRIBUTING.md', 'docs\CONTRIBUTING.md'),
	@('LICENSE', 'docs\LICENSE'),
	@('docs\REVERSE_ENGINEERING.md', 'docs\REVERSE_ENGINEERING.md')
)
foreach ($f in $files) {
	Copy-Item (Join-Path $root $f[0]) (Join-Path $app $f[1]) -Force
}

Compress-Archive -Path $app -DestinationPath $zip -Force
Remove-Item $stage -Recurse -Force
Write-Host "Package: $zip"
