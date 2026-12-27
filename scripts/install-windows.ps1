param(
    [string]$ObsInstallDir = "C:\Program Files\obs-studio",
    [ValidateSet("Release", "Debug")]
    [string]$Config = "Release",
    [ValidateSet("x64", "Win32")]
    [string]$Arch = "x64"
)

$ErrorActionPreference = "Stop"

$Root = Split-Path -Parent $PSScriptRoot
$ObsArch = if ($Arch -eq "x64") { "64bit" } else { "32bit" }
$DllSrc = Join-Path $Root "build-win-$Arch\$Config\obs-scene-groups-manager.dll"

if (!(Test-Path $DllSrc)) {
    throw "Compiled DLL not found at $DllSrc. Run scripts\build-windows.ps1 first."
}

$TargetPlugins = Join-Path $ObsInstallDir "obs-plugins\$ObsArch"
$TargetLocale = Join-Path $ObsInstallDir "data\obs-plugins\obs-scene-groups-manager\locale"

New-Item -ItemType Directory -Force -Path $TargetPlugins | Out-Null
New-Item -ItemType Directory -Force -Path $TargetLocale | Out-Null

Copy-Item -Force $DllSrc -Destination (Join-Path $TargetPlugins "obs-scene-groups-manager.dll")
Copy-Item -Force (Join-Path $Root "data\locale\*.ini") -Destination $TargetLocale

Write-Host "OBS Scene Groups Manager installed into $ObsInstallDir"
Write-Host "Restart OBS Studio 27.2.4 and open Docks -> SCENE GROUPS MANAGER."
