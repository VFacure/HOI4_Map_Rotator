[CmdletBinding()]
param(
    [string]$GameDirectory = 'D:\SteamLibrary\steamapps\common\Hearts of Iron IV',
    [switch]$RemoveConfig
)

$ErrorActionPreference = 'Stop'

$files = @(
    (Join-Path $GameDirectory 'version.dll'),
    (Join-Path $GameDirectory 'hoi4_map_rotator.log')
)
if ($RemoveConfig) {
    $files += (Join-Path $GameDirectory 'hoi4_map_rotator.ini')
}

foreach ($f in $files) {
    if (Test-Path -LiteralPath $f) {
        Remove-Item -LiteralPath $f -Force
        Write-Host "Removed: $f"
    }
}

Write-Host 'Uninstall complete.'
