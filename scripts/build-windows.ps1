param(
    [Parameter(Mandatory = $true)]
    [string]$ObsSourceDir,

    [Parameter(Mandatory = $true)]
    [string]$ObsBuildDir,

    [Parameter(Mandatory = $true)]
    [string]$Qt5Dir,

    [ValidateSet("Release", "Debug")]
    [string]$Config = "Release",

    [ValidateSet("x64", "Win32")]
    [string]$Arch = "x64"
)

$ErrorActionPreference = "Stop"

$Root = Split-Path -Parent $PSScriptRoot
$BuildDir = Join-Path $Root "build-win-$Arch"

$LibObsInc = Join-Path $ObsSourceDir "libobs"
$FrontendInc = Join-Path $ObsSourceDir "UI\obs-frontend-api"
$LibObsLib = Join-Path $ObsBuildDir "libobs\$Config\obs.lib"
$FrontendLib = Join-Path $ObsBuildDir "UI\obs-frontend-api\$Config\obs-frontend-api.lib"

if (!(Test-Path (Join-Path $LibObsInc "obs.h"))) { throw "obs.h not found at $LibObsInc" }
if (!(Test-Path (Join-Path $FrontendInc "obs-frontend-api.h"))) { throw "obs-frontend-api.h not found at $FrontendInc" }
if (!(Test-Path $LibObsLib)) { throw "obs.lib not found at $LibObsLib" }
if (!(Test-Path $FrontendLib)) { throw "obs-frontend-api.lib not found at $FrontendLib" }
if (!(Test-Path (Join-Path $Qt5Dir "lib\cmake\Qt5\Qt5Config.cmake"))) { throw "Qt5Config.cmake not found under $Qt5Dir" }

Write-Host "Configuring OBS Scene Groups Manager ($Arch / $Config)..."
cmake -S $Root -B $BuildDir `
    -G "Visual Studio 16 2019" -A $Arch `
    -DCMAKE_PREFIX_PATH="$Qt5Dir" `
    -DLIBOBS_INCLUDE_DIR="$LibObsInc" `
    -DOBS_FRONTEND_INCLUDE_DIR="$FrontendInc" `
    -DLIBOBS_LIB="$LibObsLib" `
    -DOBS_FRONTEND_LIB="$FrontendLib" `
    -DOSGM_BUILD_TESTS=ON

Write-Host "Building..."
cmake --build $BuildDir --config $Config

Write-Host "Running unit tests..."
ctest --test-dir $BuildDir -C $Config --output-on-failure

Write-Host "Build finished successfully: $BuildDir\$Config\obs-scene-groups-manager.dll"
