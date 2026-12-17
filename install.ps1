[CmdletBinding()]
param(
    [string]$GameDirectory = 'D:\SteamLibrary\steamapps\common\Hearts of Iron IV',
    [string]$BuildDirectory = "$PSScriptRoot\build",
    [switch]$OverwriteConfig
)

$ErrorActionPreference = 'Stop'

if (-not (Test-Path -LiteralPath (Join-Path $GameDirectory 'hoi4.exe'))) {
    throw "hoi4.exe not found in '$GameDirectory'. Pass -GameDirectory <path>."
}

$srcDll = Join-Path $BuildDirectory 'version.dll'
$srcIni = Join-Path $BuildDirectory 'hoi4_map_rotator.ini'
if (-not (Test-Path -LiteralPath $srcDll)) {
    throw "Built DLL not found at '$srcDll'. Run .\build.ps1 first."
}
if (-not (Test-Path -LiteralPath $srcIni)) {
    $srcIni = Join-Path $PSScriptRoot 'hoi4_map_rotator.ini'
}

$dstDll = Join-Path $GameDirectory 'version.dll'
$dstIni = Join-Path $GameDirectory 'hoi4_map_rotator.ini'

Copy-Item -LiteralPath $srcDll -Destination $dstDll -Force
$srcHash = (Get-FileHash -LiteralPath $srcDll -Algorithm SHA256).Hash
$dstHash = (Get-FileHash -LiteralPath $dstDll -Algorithm SHA256).Hash
if ($srcHash -ne $dstHash) {
    throw "SHA-256 verification failed for $dstDll"
}

if ($OverwriteConfig -or -not (Test-Path -LiteralPath $dstIni)) {
    Copy-Item -LiteralPath $srcIni -Destination $dstIni -Force
    Write-Host "Installed: $dstIni"
} else {
    Write-Host "Kept existing config: $dstIni (pass -OverwriteConfig to replace)"
}

Write-Host "Installed: $dstDll (SHA-256: $dstHash)"
