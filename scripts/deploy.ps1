[CmdletBinding()]
param(
    [string]$QtRoot = $env:QT6_MINGW_ROOT,
    [string]$MingwBin = $env:MINGW_BIN,
    [string]$Version = '1.1.0',
    [switch]$CreateZip
)

$ErrorActionPreference = 'Stop'

$ProjectRoot = Split-Path -Parent $PSScriptRoot
$BuildDir = Join-Path $ProjectRoot 'build-release'
$DistDir = Join-Path $ProjectRoot 'dist'

if ($MingwBin) {
    $env:PATH = "$MingwBin;" + $env:PATH
}
if ($QtRoot) {
    $QtBin = Join-Path $QtRoot 'bin'
    $env:PATH = "$QtBin;" + $env:PATH
}

$qmakeCmd = Get-Command 'qmake.exe' -ErrorAction SilentlyContinue
if (-not $qmakeCmd) {
    throw "qmake.exe not found. Pass -QtRoot <Qt6 mingw_64 path>, set `$env:QT6_MINGW_ROOT, or add Qt bin to PATH."
}
$QtBin = Split-Path -Parent $qmakeCmd.Source
$ResolvedQtRoot = Split-Path -Parent $QtBin
$QtTrans = Join-Path $ResolvedQtRoot 'translations'
$windeployqtExe = Join-Path $QtBin 'windeployqt.exe'

$makeCmd = Get-Command 'mingw32-make.exe' -ErrorAction SilentlyContinue
if (-not $makeCmd) {
    throw "mingw32-make.exe not found. Pass -MingwBin <MinGW bin path>, set `$env:MINGW_BIN, or add MinGW bin to PATH."
}
$makeExe = $makeCmd.Source
$ResolvedMingwBin = Split-Path -Parent $makeExe

# 1. Compile application translations (.ts -> .qm) before linking resources
& (Join-Path $PSScriptRoot 'build_translations.ps1') -QtRoot $ResolvedQtRoot -MingwBin $ResolvedMingwBin
if ($LASTEXITCODE -ne 0) { throw "build_translations.ps1 failed with exit code $LASTEXITCODE" }

# 2. Clean out-of-source Release build
if (Test-Path -LiteralPath $BuildDir) {
    Remove-Item -LiteralPath $BuildDir -Recurse -Force
}
New-Item -ItemType Directory -Path $BuildDir -Force | Out-Null

Push-Location $BuildDir
try {
    & $qmakeCmd.Source (Join-Path $ProjectRoot 'DefaultBrowserSwitcher.pro') -spec win32-g++
    if ($LASTEXITCODE -ne 0) { throw "qmake failed with exit code $LASTEXITCODE" }

    & $makeExe release -j8
    if ($LASTEXITCODE -ne 0) { throw "mingw32-make release failed with exit code $LASTEXITCODE" }
} finally {
    Pop-Location
}

$ReleaseExe = Join-Path $BuildDir 'src\app\release\DefaultBrowserSwitcher.exe'
if (-not (Test-Path -LiteralPath $ReleaseExe -PathType Leaf)) {
    throw "Release executable not found: $ReleaseExe"
}

if (Test-Path -LiteralPath $DistDir) {
    Remove-Item -LiteralPath $DistDir -Recurse -Force
}
New-Item -ItemType Directory -Path $DistDir -Force | Out-Null

$DistExe = Join-Path $DistDir 'DefaultBrowserSwitcher.exe'
Copy-Item -LiteralPath $ReleaseExe -Destination $DistExe -Force

& $windeployqtExe --release --no-translations --no-opengl-sw --dir $DistDir $DistExe
if ($LASTEXITCODE -ne 0) { throw "windeployqt failed with exit code $LASTEXITCODE" }

foreach ($dll in @('libgcc_s_seh-1.dll', 'libstdc++-6.dll', 'libwinpthread-1.dll')) {
    $src = Join-Path $ResolvedMingwBin $dll
    $dst = Join-Path $DistDir $dll
    if ((Test-Path -LiteralPath $src) -and (-not (Test-Path -LiteralPath $dst))) {
        Copy-Item -LiteralPath $src -Destination $dst -Force
    }
}

# 3. Copy only the 7 supported Qt base translation files for standard dialogs & menus
$DistTransDir = Join-Path $DistDir 'translations'
New-Item -ItemType Directory -Path $DistTransDir -Force | Out-Null
foreach ($lang in @('ar', 'en', 'es', 'fr', 'ru', 'zh_CN', 'zh_TW')) {
    $srcQm = Join-Path $QtTrans "qtbase_$lang.qm"
    if (Test-Path -LiteralPath $srcQm -PathType Leaf) {
        Copy-Item -LiteralPath $srcQm -Destination (Join-Path $DistTransDir "qtbase_$lang.qm") -Force
    }
}

Write-Host "Release package ready at: $DistExe" -ForegroundColor Green

# 4. Optional portable ZIP archive + SHA256SUMS.txt for GitHub Releases
if ($CreateZip) {
    $ArtifactsDir = Join-Path $ProjectRoot 'release-artifacts'
    if (Test-Path -LiteralPath $ArtifactsDir) {
        Remove-Item -LiteralPath $ArtifactsDir -Recurse -Force
    }
    New-Item -ItemType Directory -Path $ArtifactsDir -Force | Out-Null

    $StageDir = Join-Path $ArtifactsDir "DefaultBrowserSwitcher-v$Version-win64"
    Copy-Item -LiteralPath $DistDir -Destination $StageDir -Recurse -Force
    foreach ($doc in @('LICENSE', 'README.md')) {
        $docPath = Join-Path $ProjectRoot $doc
        if (Test-Path -LiteralPath $docPath -PathType Leaf) {
            Copy-Item -LiteralPath $docPath -Destination (Join-Path $StageDir $doc) -Force
        }
    }

    $ZipName = "DefaultBrowserSwitcher-v$Version-win64-portable.zip"
    $ZipPath = Join-Path $ArtifactsDir $ZipName
    Compress-Archive -Path $StageDir -DestinationPath $ZipPath -CompressionLevel Optimal -Force
    Remove-Item -LiteralPath $StageDir -Recurse -Force

    $Hash = (Get-FileHash -LiteralPath $ZipPath -Algorithm SHA256).Hash.ToLowerInvariant()
    $SumsPath = Join-Path $ArtifactsDir 'SHA256SUMS.txt'
    "$Hash  $ZipName" | Set-Content -LiteralPath $SumsPath -Encoding Ascii

    Write-Host "Portable release archive created: $ZipPath" -ForegroundColor Green
    Write-Host "SHA256: $Hash" -ForegroundColor Cyan
}
