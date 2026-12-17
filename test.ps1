[CmdletBinding()]
param(
    [string]$Toolchain = '',
    [string]$OutputDirectory = '',
    [string]$GameExecutable = 'D:\SteamLibrary\steamapps\common\Hearts of Iron IV\hoi4.exe',
    [switch]$SkipBuild
)

$ErrorActionPreference = 'Stop'
$projectRoot = (Resolve-Path -LiteralPath $PSScriptRoot).Path
if (-not $OutputDirectory) {
    $OutputDirectory = Join-Path $projectRoot 'build'
}

if (-not $SkipBuild) {
    & (Join-Path $projectRoot 'build.ps1') -Toolchain $Toolchain -OutputDirectory $OutputDirectory
    if ($LASTEXITCODE -ne 0) { throw 'Build failed' }
}

$out = (Resolve-Path -LiteralPath $OutputDirectory).Path

Write-Host '--- Running tools/port.py --check ---'
$portScript = Join-Path $projectRoot 'tools\port.py'
if (Test-Path -LiteralPath $portScript) {
    & python $portScript --check
    if ($LASTEXITCODE -ne 0) { throw "tools/port.py --check failed with exit code $LASTEXITCODE" }
}

Write-Host '--- Running test_config.exe ---'
& (Join-Path $out 'test_config.exe')
if ($LASTEXITCODE -ne 0) { throw "test_config.exe failed with exit code $LASTEXITCODE" }

Write-Host '--- Running test_proxy.py ---'
& python (Join-Path $projectRoot 'tests\test_proxy.py') (Join-Path $out 'version.dll')
if ($LASTEXITCODE -ne 0) { throw "test_proxy.py failed with exit code $LASTEXITCODE" }

$testPatterns = Join-Path $out 'test_patterns.exe'
if (Test-Path -LiteralPath $testPatterns) {
    if (Test-Path -LiteralPath $GameExecutable) {
        Write-Host "--- Running test_patterns.exe against $GameExecutable ---"
        & $testPatterns $GameExecutable
        if ($LASTEXITCODE -ne 0) { throw "test_patterns.exe failed with exit code $LASTEXITCODE" }
    } else {
        Write-Warning "Game executable not found at '$GameExecutable'; skipping pattern scan test."
    }
}

$testAllOrNothing = Join-Path $out 'test_all_or_nothing.exe'
if (Test-Path -LiteralPath $testAllOrNothing) {
    if (Test-Path -LiteralPath $GameExecutable) {
        Write-Host "--- Running test_all_or_nothing.exe against $GameExecutable ---"
        & $testAllOrNothing $GameExecutable
        if ($LASTEXITCODE -ne 0) { throw "test_all_or_nothing.exe failed with exit code $LASTEXITCODE" }
    } else {
        Write-Warning "Game executable not found at '$GameExecutable'; skipping all-or-nothing test."
    }
}

Write-Host 'All offline tests passed.'
