# Builds bin/dinput8.dll (32-bit) with the installed MSVC Build Tools.
$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent $PSScriptRoot
$vs = 'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars32.bat'
if (-not (Test-Path $vs)) { throw "vcvars32.bat not found at $vs" }

New-Item -ItemType Directory -Force (Join-Path $root 'bin') | Out-Null

$bat = @"
@echo off
call "$vs" >nul
cd /d "$root"
cl /nologo /LD /O2 /MT /EHsc /W4 /D_CRT_SECURE_NO_WARNINGS ^
  /Ivendor\minhook\include /Ivendor\minhook\src /Ivendor\minhook\src\hde ^
  src\dllmain.cpp src\log.cpp src\asi_loader.cpp src\proxy_dinput8.cpp src\sigscan.cpp src\hooks.cpp src\interp.cpp ^
  vendor\minhook\src\buffer.c vendor\minhook\src\hook.c vendor\minhook\src\trampoline.c vendor\minhook\src\hde\hde32.c ^
  /Fo:bin\ /link /DEF:src\dinput8.def /OUT:bin\dinput8.dll /IMPLIB:bin\dinput8.lib
"@

$batPath = Join-Path $root 'bin\build.bat'
Set-Content -Path $batPath -Value $bat -Encoding ASCII
cmd /c "`"$batPath`""
if ($LASTEXITCODE -ne 0) { throw "Build failed (exit $LASTEXITCODE)" }
Write-Host "OK: $root\bin\dinput8.dll"
