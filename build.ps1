[CmdletBinding()]
param(
    [string]$Toolchain = '',
    [string]$OutputDirectory = '',
    [switch]$ReleaseOnly
)

$ErrorActionPreference = 'Stop'
$projectRoot = (Resolve-Path -LiteralPath $PSScriptRoot).Path
if (-not $OutputDirectory) {
    $OutputDirectory = Join-Path $projectRoot 'build'
}

function Resolve-Toolchain {
    param([string]$Requested)
    $candidates = @()
    if ($Requested) { $candidates += $Requested }
    if ($env:LLVM_MINGW) { $candidates += $env:LLVM_MINGW }
    $candidates += Join-Path (Split-Path $projectRoot -Parent) 'Stellaris Multithreading\.tools\llvm-mingw-20260826-ucrt-x86_64'

    foreach ($dir in $candidates) {
        if ($dir -and (Test-Path -LiteralPath (Join-Path $dir 'bin\clang++.exe'))) {
            return (Resolve-Path -LiteralPath $dir).Path
        }
    }

    $onPath = Get-Command clang++.exe -ErrorAction SilentlyContinue
    if ($onPath) {
        return (Split-Path (Split-Path $onPath.Source -Parent) -Parent)
    }
    throw 'x64 LLVM-MinGW toolchain not found. Pass -Toolchain <path> or set LLVM_MINGW.'
}

$tcRoot = Resolve-Toolchain -Requested $Toolchain
$cxx = Join-Path $tcRoot 'bin\clang++.exe'
$cc = Join-Path $tcRoot 'bin\clang.exe'

New-Item -ItemType Directory -Path $OutputDirectory -Force | Out-Null
$out = (Resolve-Path -LiteralPath $OutputDirectory).Path
$objDir = Join-Path $out 'obj'
New-Item -ItemType Directory -Path $objDir -Force | Out-Null

$version = (Get-Content -LiteralPath (Join-Path $projectRoot 'VERSION') -Raw).Trim()
if ($version -notmatch '^\d+\.\d+(\.\d+)?$') {
    throw "Invalid VERSION value: '$version'"
}

$reproFlags = @(
    "-ffile-prefix-map=$projectRoot=."
    "-ffile-prefix-map=$($projectRoot.Replace('\', '\\'))=."
    "-ffile-prefix-map=$tcRoot=$(Split-Path -Leaf $tcRoot)"
    '-fdebug-compilation-dir=.'
)
$reproLink = @('-Wl,--Xlink=-Brepro')

# Compile MinHook (x64)
$minhookDir = Join-Path $projectRoot 'third_party\minhook'
$minhookObjs = @()
foreach ($src in @('buffer.c', 'hook.c', 'trampoline.c', 'hde\hde64.c')) {
    $obj = Join-Path $objDir ((Split-Path $src -Leaf) + '.o')
    & $cc --target=x86_64-w64-mingw32 @reproFlags -O2 -DNDEBUG -I "$minhookDir\include" -c "$minhookDir\src\$src" -o $obj
    if ($LASTEXITCODE -ne 0) { throw "MinHook compile failed: $src" }
    $minhookObjs += $obj
}

# Build version.dll proxy
$cameraHooksCpp = Join-Path $projectRoot 'src\camera_hooks.cpp'
if (-not (Test-Path -LiteralPath $cameraHooksCpp)) {
    throw "Missing $cameraHooksCpp"
}

$dllSources = @(
    (Join-Path $projectRoot 'src\dllmain.cpp'),
    (Join-Path $projectRoot 'src\proxy.cpp'),
    (Join-Path $projectRoot 'src\config.cpp'),
    (Join-Path $projectRoot 'src\log.cpp'),
    $cameraHooksCpp,
    (Join-Path $projectRoot 'src\version.def')
)

& $cxx --target=x86_64-w64-mingw32 @reproFlags @reproLink `
    -std=c++20 -O2 -Wall -Wextra -static -shared `
    "-DHOI4_ROTATOR_VERSION=`"$version`"" `
    -I "$projectRoot\src" -I "$minhookDir\include" `
    @dllSources @minhookObjs -luser32 -lkernel32 `
    -o "$out\version.dll"
if ($LASTEXITCODE -ne 0) { throw 'version.dll build failed' }

Copy-Item -LiteralPath (Join-Path $projectRoot 'hoi4_map_rotator.ini') -Destination (Join-Path $out 'hoi4_map_rotator.ini') -Force

if (-not $ReleaseOnly) {
    & $cxx --target=x86_64-w64-mingw32 @reproFlags @reproLink `
        -std=c++20 -O2 -Wall -Wextra -static `
        -I "$projectRoot\src" `
        "$projectRoot\tests\test_config.cpp" "$projectRoot\src\config.cpp" `
        -o "$out\test_config.exe"
    if ($LASTEXITCODE -ne 0) { throw 'test_config.exe build failed' }

    $testPatternsCpp = Join-Path $projectRoot 'tests\test_patterns.cpp'
    if (Test-Path -LiteralPath $testPatternsCpp) {
        & $cxx --target=x86_64-w64-mingw32 @reproFlags @reproLink `
            -std=c++20 -O2 -Wall -Wextra -static `
            -I "$projectRoot\src" `
            $testPatternsCpp `
            -o "$out\test_patterns.exe"
        if ($LASTEXITCODE -ne 0) { throw 'test_patterns.exe build failed' }
    }

    $testAllOrNothingCpp = Join-Path $projectRoot 'tests\test_all_or_nothing.cpp'
    if (Test-Path -LiteralPath $testAllOrNothingCpp) {
        & $cxx --target=x86_64-w64-mingw32 @reproFlags @reproLink `
            -std=c++20 -O2 -Wall -Wextra -static `
            -I "$projectRoot\src" -I "$minhookDir\include" `
            $testAllOrNothingCpp $cameraHooksCpp @minhookObjs -luser32 -lkernel32 `
            -o "$out\test_all_or_nothing.exe"
        if ($LASTEXITCODE -ne 0) { throw 'test_all_or_nothing.exe build failed' }
    }
}

Write-Host "Built version.dll ($version) in $out"
