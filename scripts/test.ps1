# Builds and runs the 32-bit test host against the connectors and core DLL.
$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent $PSScriptRoot
$vs = 'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars32.bat'
if (-not (Test-Path $vs)) { throw "vcvars32.bat not found at $vs" }

New-Item -ItemType Directory -Force (Join-Path $root 'bin') | Out-Null

$bat = @"
@echo off
call "$vs" >nul
cd /d "$root"
cl /nologo /O2 /MT /EHsc /W4 tests\host.cpp /Fo:bin\obj_host\ /Fe:bin\connectors\host.exe
if errorlevel 1 exit /b 1
cl /nologo /O2 /MT /EHsc /W4 tests\unit.cpp src\sigscan.cpp /Fo:bin\obj_unit\ /Fe:bin\unit.exe
if errorlevel 1 exit /b 1
"@
New-Item -ItemType Directory -Force (Join-Path $root 'bin\obj_host') | Out-Null
New-Item -ItemType Directory -Force (Join-Path $root 'bin\obj_unit') | Out-Null
New-Item -ItemType Directory -Force (Join-Path $root 'bin\connectors') | Out-Null
$batPath = Join-Path $root 'bin\test.bat'
Set-Content -Path $batPath -Value $bat -Encoding ASCII
cmd /c "`"$batPath`""
if ($LASTEXITCODE -ne 0) { throw "Test build failed (exit $LASTEXITCODE)" }

Push-Location (Join-Path $root 'bin\connectors')
try {
	& .\host.exe
	if ($LASTEXITCODE -ne 0) { throw "Host failed (exit $LASTEXITCODE)" }
} finally { Pop-Location }

& (Join-Path $root 'bin\unit.exe')
if ($LASTEXITCODE -ne 0) { throw "Unit tests failed (exit $LASTEXITCODE)" }

Remove-Item (Join-Path $root 'bin\connectors\host.exe') -Force -ErrorAction SilentlyContinue
Remove-Item (Join-Path $root 'bin\unit.exe') -Force -ErrorAction SilentlyContinue

$log = Join-Path $root 'bin\fps-unlock.log'
if (Test-Path $log) { Get-Content $log }
