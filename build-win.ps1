# Compila Zapada en Windows (para iterar rapido). Uso: .\build-win.ps1 [-Config Release]
param([string]$Config = "Release")

$ErrorActionPreference = "Stop"
$vsPath = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath
$vcvars = Join-Path $vsPath "VC\Auxiliary\Build\vcvars64.bat"

# ruta corta: Windows se queja con rutas de mas de 250 caracteres
$build = "C:\zb"
$bat = Join-Path $env:TEMP "zapada-build.bat"

@"
@echo off
set "PATH=%PATH%;${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer"
call "$vcvars" >nul
if errorlevel 1 exit /b 1
cmake -S "$PSScriptRoot" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=$Config -DFETCHCONTENT_BASE_DIR=C:/zb/deps
if errorlevel 1 exit /b 1
cmake --build "$build"
"@ | Set-Content -Path $bat -Encoding ascii

cmd /c "`"$bat`" 2>&1"
if ($LASTEXITCODE -ne 0) { throw "La compilacion fallo ($LASTEXITCODE)" }
