param(
    [Parameter(Mandatory = $true)]
    [string]$ObsBin,

    [Parameter(Mandatory = $true)]
    [string]$FrontendDll,

    [Parameter(Mandatory = $true)]
    [string]$Out
)

$ErrorActionPreference = "Stop"

$dumpbin = Get-Command dumpbin.exe -ErrorAction Stop
$lib = Get-Command lib.exe -ErrorAction Stop

if (-not (Test-Path (Join-Path $ObsBin "obs.dll"))) {
    throw "obs.dll não encontrado em: $ObsBin"
}
if (-not (Test-Path $FrontendDll)) {
    throw "obs-frontend-api.dll não encontrado em: $FrontendDll"
}

New-Item -ItemType Directory -Force -Path $Out | Out-Null

function New-ImportLibrary {
    param(
        [Parameter(Mandatory = $true)][string]$DllPath,
        [Parameter(Mandatory = $true)][string]$LibraryName
    )

    $dumpOutput = & $dumpbin.Source /nologo /exports $DllPath 2>&1
    if ($LASTEXITCODE -ne 0) {
        throw "dumpbin falhou ao ler exports de $DllPath"
    }

    $exports = @(
        foreach ($line in $dumpOutput) {
            if ($line -match '^\s*\d+\s+[0-9A-Fa-f]+\s+[0-9A-Fa-f]+\s+(\S+)\s*$') {
                $matches[1]
            }
        }
    ) | Sort-Object -Unique

    if ($exports.Count -lt 5) {
        throw "Poucos símbolos exportados encontrados em $DllPath ($($exports.Count))."
    }

    $defPath = Join-Path $Out "$LibraryName.def"
    $libPath = Join-Path $Out "$LibraryName.lib"
    @("LIBRARY $([IO.Path]::GetFileName($DllPath))", "EXPORTS") + $exports |
        Set-Content -Path $defPath -Encoding ascii

    & $lib.Source /nologo "/def:$defPath" /machine:x64 "/out:$libPath"
    if ($LASTEXITCODE -ne 0 -or -not (Test-Path $libPath)) {
        throw "Não foi possível gerar $LibraryName.lib"
    }

    Write-Host "Import library gerada: $libPath ($($exports.Count) exports)"
}

New-ImportLibrary -DllPath (Join-Path $ObsBin "obs.dll") -LibraryName "obs"
New-ImportLibrary -DllPath $FrontendDll -LibraryName "obs-frontend-api"
