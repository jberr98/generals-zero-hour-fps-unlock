# Builds bin/fps-unlock.dll (core) and the connector DLLs in bin/connectors/.
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$vs = 'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars32.bat'
if (-not (Test-Path $vs)) { throw "vcvars32.bat not found at $vs" }

foreach ($d in 'bin','bin\connectors','bin\obj_core','bin\obj_dinput8','bin\obj_winmm') {
	New-Item -ItemType Directory -Force (Join-Path $root $d) | Out-Null
}

$bat = @"
@echo off
call "$vs" >nul
if errorlevel 1 exit /b 1
cd /d "$root"
cl /nologo /LD /O2 /MT /EHsc /W4 /D_CRT_SECURE_NO_WARNINGS ^
  /Ivendor\minhook\include /Ivendor\minhook\src /Ivendor\minhook\src\hde ^
  src\core.cpp src\log.cpp src\asi_loader.cpp src\sigscan.cpp src\hooks.cpp src\interp.cpp ^
  vendor\minhook\src\buffer.c vendor\minhook\src\hook.c vendor\minhook\src\trampoline.c vendor\minhook\src\hde\hde32.c ^
  /Fo:bin\obj_core\ /link /OUT:bin\fps-unlock.dll /IMPLIB:bin\fps-unlock.lib
if errorlevel 1 exit /b 1
cl /nologo /LD /O2 /MT /EHsc /W4 /D_CRT_SECURE_NO_WARNINGS ^
  src\connectors\dinput8.cpp /Fo:bin\obj_dinput8\ ^
  /link /DEF:src\connectors\dinput8.def /OUT:bin\connectors\dinput8.dll /IMPLIB:bin\connectors\dinput8.lib
if errorlevel 1 exit /b 1
cl /nologo /LD /O2 /MT /EHsc /W4 /D_CRT_SECURE_NO_WARNINGS ^
  src\connectors\winmm.cpp /Fo:bin\obj_winmm\ ^
  /link /DEF:src\connectors\winmm.def /OUT:bin\connectors\winmm.dll /IMPLIB:bin\connectors\winmm.lib
if errorlevel 1 exit /b 1
"@
$batPath = Join-Path $root 'bin\build.bat'
Set-Content -Path $batPath -Value $bat -Encoding ASCII
cmd /c "`"$batPath`""
if ($LASTEXITCODE -ne 0) { throw "Build failed (exit $LASTEXITCODE)" }

# Remove the obsolete monolithic proxy if an old build left it around.
$old = Join-Path $root 'bin\dinput8.dll'
if (Test-Path $old) { Remove-Item $old -Force }

Write-Host "OK core: $root\bin\fps-unlock.dll"
Write-Host "OK connectors: $root\bin\connectors\dinput8.dll, $root\bin\connectors\winmm.dll"
