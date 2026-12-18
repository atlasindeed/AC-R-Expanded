param(
    [string]$SDLSource = (Join-Path $PSScriptRoot '..\SDL-release-3.2.30'),
    [string]$BuildDir = (Join-Path $PSScriptRoot 'build-local'),
    [switch]$RunTests,
    [switch]$Headless
)
$ErrorActionPreference = 'Stop'
function Invoke-Checked { param([string]$Program, [string[]]$Arguments) & $Program @Arguments; if ($LASTEXITCODE -ne 0) { throw "$Program exited with code $LASTEXITCODE" } }
if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) { throw 'Install CMake and a Windows C/C++ build toolchain (Visual Studio Build Tools, Desktop development with C++).' }
$BuildDir = [IO.Path]::GetFullPath($BuildDir)
$GameFlag = if ($Headless) { 'OFF' } else { 'ON' }
$Configure = @('-S', $PSScriptRoot, '-B', $BuildDir, '-DCMAKE_BUILD_TYPE=Debug', "-DACR_BUILD_GAME=$GameFlag", '-DACR_RELAY_URL=')
if (-not $Headless) {
    $SDLSource = (Resolve-Path -LiteralPath $SDLSource).Path
    if (-not (Test-Path (Join-Path $SDLSource 'CMakeLists.txt'))) { throw 'SDLSource must be the extracted SDL 3.2.30 source directory.' }
    $Configure += "-DFETCHCONTENT_SOURCE_DIR_SDL3=$SDLSource"
}
Invoke-Checked cmake $Configure
Invoke-Checked cmake @('--build', $BuildDir, '--config', 'Debug', '--parallel')
if ($RunTests) { Invoke-Checked ctest @('--test-dir', $BuildDir, '-C', 'Debug', '--output-on-failure') }
Write-Host "Build complete: $BuildDir"
if (-not $Headless) {
    $ExeDir = if (Test-Path (Join-Path $BuildDir 'Debug\armored-corer.exe')) { Join-Path $BuildDir 'Debug' } else { $BuildDir }
    Write-Host "Game: $(Join-Path $ExeDir 'armored-corer.exe')"
    Write-Host 'Expanded uses its own save directory and has no automatic updater. Install each release in a separate folder.'
}
