param(
    [ValidateSet("Release", "Debug")]
    [string]$Config = "Release",

    [ValidateSet("x64", "Win32")]
    [string]$Arch = "x64"
)

$ErrorActionPreference = "Stop"

$Root = Split-Path -Parent $PSScriptRoot
$BuildDir = Join-Path $Root "build-win-$Arch"
$StageDir = Join-Path $Root "dist\obs-scene-groups-manager-1.0.0-win-$Arch"
$ZipPath = "$StageDir.zip"

$ObsArch = if ($Arch -eq "x64") { "64bit" } else { "32bit" }
$DllSrc = Join-Path $BuildDir "$Config\obs-scene-groups-manager.dll"

if (!(Test-Path $DllSrc)) {
    throw "DLL not found: $DllSrc. Run scripts\build-windows.ps1 first."
}

if (Test-Path $StageDir) { Remove-Item -Recurse -Force $StageDir }
New-Item -ItemType Directory -Force -Path (Join-Path $StageDir "obs-plugins\$ObsArch") | Out-Null
New-Item -ItemType Directory -Force -Path (Join-Path $StageDir "data\obs-plugins\obs-scene-groups-manager\locale") | Out-Null

Copy-Item $DllSrc -Destination (Join-Path $StageDir "obs-plugins\$ObsArch\obs-scene-groups-manager.dll")
Copy-Item (Join-Path $Root "data\locale\*.ini") -Destination (Join-Path $StageDir "data\obs-plugins\obs-scene-groups-manager\locale\")
Copy-Item (Join-Path $Root "README.md") -Destination $StageDir
Copy-Item (Join-Path $Root "LICENSE") -Destination $StageDir

if (Test-Path $ZipPath) { Remove-Item -Force $ZipPath }
Compress-Archive -Path (Join-Path $StageDir "*") -DestinationPath $ZipPath

Write-Host "Package created: $ZipPath"
