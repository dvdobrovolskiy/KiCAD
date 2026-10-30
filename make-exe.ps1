<# Build the full KiCad executable suite from an already configured CMake directory. #>
param(
    [string]$BuildDirectory = 'build',
    [ValidateSet('Release', 'Debug', 'RelWithDebInfo', 'MinSizeRel')]
    [string]$Configuration = 'Release',
    [ValidateRange(1, 256)][int]$Jobs = 4,
    [switch]$Install
)
$ErrorActionPreference = 'Stop'
$buildPath = if ([IO.Path]::IsPathRooted($BuildDirectory)) { $BuildDirectory }
             else { Join-Path $PSScriptRoot $BuildDirectory }
if (-not (Test-Path -LiteralPath (Join-Path $buildPath 'CMakeCache.txt'))) {
    throw 'Configure CMake first; see docs/kigad/BUILD.md. This script builds the FULL KiCad suite.'
}
& cmake --build $buildPath --config $Configuration --parallel $Jobs
if ($LASTEXITCODE -ne 0) { throw 'Full KiCad build failed.' }
if ($Install) {
    & cmake --install $buildPath --config $Configuration
    if ($LASTEXITCODE -ne 0) { throw 'KiCad install failed.' }
}
Write-Host 'Full KiCad executables built. Use the matching DLLs and resources; see docs/kigad/BUILD.md.'
