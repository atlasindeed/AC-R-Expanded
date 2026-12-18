param(
    [Parameter(Mandatory=$true)][string]$ImportDir,
    [string]$Exe,
    [string]$PlayerBuild,
    [string]$OpponentBuild,
    [uint32]$Seed = 1,
    [ValidateSet(120,300)][int]$Seconds = 120,
    [ValidateSet("both","none","p1","p2")][string]$Policy = "both",
    [ValidateSet("both","none","p1","p2")][string]$Trades = "both",
    [ValidateSet("both","none","p1","p2")][string]$Operations = "both",
    [ValidateRange(0,5)][int]$AIPlayer = 0,
    [ValidateRange(0,5)][int]$AIOpponent = 0,
    [switch]$Mirror,
    [switch]$Watch,
    [switch]$Run
)
$ErrorActionPreference = 'Stop'
if ($Mirror -and $OpponentBuild) { throw 'Choose Mirror or OpponentBuild, not both.' }
if (-not $Seed) { throw 'Seed must be nonzero.' }
if (-not $Exe) {
    $Exe = Join-Path $PSScriptRoot 'build-local\Debug\armored-corer.exe'
    if (-not (Test-Path -LiteralPath $Exe)) { $Exe = Join-Path $PSScriptRoot 'build-local\armored-corer.exe' }
}
if (-not (Test-Path -LiteralPath $Exe)) { throw 'Build the game using Build-Local.ps1, or pass -Exe with the full executable path.' }
$ImportDir = (Resolve-Path -LiteralPath $ImportDir).Path
$Exe = (Resolve-Path -LiteralPath $Exe).Path
$ScratchRoot = Join-Path $PSScriptRoot 'playtest-saves'
New-Item -ItemType Directory -Path $ScratchRoot -Force | Out-Null
$Scratch = Join-Path $ScratchRoot ('ACRGU-ProvingGround-' + [Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $Scratch | Out-Null
$OldPref = $env:ACR_PREF_DIR
$OldSave = $env:ACR_SAVE
try {
    $env:ACR_PREF_DIR = $Scratch
    Remove-Item Env:ACR_SAVE -ErrorAction SilentlyContinue
    $Launch = @($ImportDir, '--proving-ground', '--proving-seed', "$Seed", '--proving-seconds', "$Seconds", '--proving-policy', $Policy, '--proving-trades', $Trades, '--proving-operations', $Operations)
    $Launch += @('--proving-ai-p1', "$AIPlayer", '--proving-ai-p2', "$AIOpponent")
    if ($Mirror) { $Launch += '--mirror-build' }
    if ($PlayerBuild) { $Launch += @('--player-build', $PlayerBuild) }
    if ($OpponentBuild) { $Launch += @('--opponent-build', $OpponentBuild) }
    if ($Run) { $Launch += '--proving-run' } elseif ($Watch) { $Launch += '--ai-vs-ai' }
    Write-Host "Proving-ground scratch directory: $Scratch"
    & $Exe @Launch
    if ($LASTEXITCODE -ne 0) { throw "Game exited with code $LASTEXITCODE" }
} finally {
    $env:ACR_PREF_DIR = $OldPref
    $env:ACR_SAVE = $OldSave
}
