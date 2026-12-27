param(
    [string]$ObsInstallDir = "C:\Program Files\obs-studio",
    [ValidateSet("x64", "Win32")]
    [string]$Arch = "x64",
    [switch]$RemoveUserConfig
)

$ErrorActionPreference = "Stop"

$ObsArch = if ($Arch -eq "x64") { "64bit" } else { "32bit" }
$DllPath = Join-Path $ObsInstallDir "obs-plugins\$ObsArch\obs-scene-groups-manager.dll"
$DataDir = Join-Path $ObsInstallDir "data\obs-plugins\obs-scene-groups-manager"

if (Test-Path $DllPath) { Remove-Item -Force $DllPath }
if (Test-Path $DataDir) { Remove-Item -Recurse -Force $DataDir }

if ($RemoveUserConfig) {
    $CfgDir = Join-Path $env:APPDATA "obs-studio\plugin_config\obs-scene-groups-manager"
    if (Test-Path $CfgDir) { Remove-Item -Recurse -Force $CfgDir }
}

Write-Host "OBS Scene Groups Manager removed from $ObsInstallDir"
