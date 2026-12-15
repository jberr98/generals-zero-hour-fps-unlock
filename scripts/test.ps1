# Builds and runs the 32-bit test host against bin/dinput8.dll.
$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent $PSScriptRoot
$vs = 'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars32.bat'
if (-not (Test-Path $vs)) { throw "vcvars32.bat not found at $vs" }

New-Item -ItemType Directory -Force (Join-Path $root 'bin') | Out-Null

$bat = @"
@echo off
call "$vs" >nul
cd /d "$root"
cl /nologo /O2 /MT /EHsc /W4 tests\host.cpp /Fo:bin\ /Fe:bin\host.exe
"@

$batPath = Join-Path $root 'bin\test.bat'
Set-Content -Path $batPath -Value $bat -Encoding ASCII
cmd /c "`"$batPath`""
if ($LASTEXITCODE -ne 0) { throw "Host build failed (exit $LASTEXITCODE)" }

Push-Location (Join-Path $root 'bin')
try {
	& .\host.exe
	if ($LASTEXITCODE -ne 0) { throw "Host failed (exit $LASTEXITCODE)" }
} finally { Pop-Location }

$log = Join-Path $root 'bin\zh-60fps.log'
if (Test-Path $log) { Get-Content $log }
