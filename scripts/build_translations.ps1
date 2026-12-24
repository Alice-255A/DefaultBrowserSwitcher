[CmdletBinding()]
param(
    [string]$QtRoot = $env:QT6_MINGW_ROOT,
    [string]$MingwBin = $env:MINGW_BIN
)

$ErrorActionPreference = 'Stop'

$ProjectRoot = Split-Path -Parent $PSScriptRoot
$TransDir = Join-Path $ProjectRoot 'translations'

if ($QtRoot) {
    $QtBin = Join-Path $QtRoot 'bin'
    $env:PATH = "$QtBin;" + $env:PATH
}
if ($MingwBin) {
    $env:PATH = "$MingwBin;" + $env:PATH
}

$lreleaseCmd = Get-Command 'lrelease.exe' -ErrorAction SilentlyContinue
if (-not $lreleaseCmd) {
    throw "lrelease.exe not found. Pass -QtRoot <Qt6 mingw_64 path>, set `$env:QT6_MINGW_ROOT, or add Qt bin to PATH."
}
$lreleaseExe = $lreleaseCmd.Source

$tsFiles = Get-ChildItem -LiteralPath $TransDir -Filter 'app_*.ts' | Sort-Object Name
if ($tsFiles.Count -eq 0) {
    throw "No translation .ts files found in: $TransDir"
}

foreach ($ts in $tsFiles) {
    $qm = [System.IO.Path]::ChangeExtension($ts.FullName, '.qm')
    & $lreleaseExe $ts.FullName -qm $qm
    if ($LASTEXITCODE -ne 0) {
        throw "lrelease failed for $($ts.Name) with exit code $LASTEXITCODE"
    }
}

Write-Host "Compiled $($tsFiles.Count) translation .qm files in $TransDir" -ForegroundColor Green
