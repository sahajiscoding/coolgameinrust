# Build + package NEON VELOCITY for Windows (Shipping) and zip it for the launcher updater.
# Usage:  powershell -ExecutionPolicy Bypass -File Scripts\BuildGame.ps1
# Optional env: UE_ROOT (default C:\Program Files\Epic Games\UE_5.4), PLATFORM_TAG (default windows-x86_64)
$ErrorActionPreference = 'Stop'

$ProjectRoot = Split-Path -Parent $PSScriptRoot
$ProjectFile = Join-Path $ProjectRoot 'NeonVelocity.uproject'
$UeRoot = if ($env:UE_ROOT) { $env:UE_ROOT } else { 'C:\Program Files\Epic Games\UE_5.4' }
$RunUAT = Join-Path $UeRoot 'Engine\Build\BatchFiles\RunUAT.bat'
$PlatformTag = if ($env:PLATFORM_TAG) { $env:PLATFORM_TAG } else { 'windows-x86_64' }

if (-not (Test-Path $RunUAT)) {
  throw "RunUAT.bat not found at $RunUAT. Install UE 5.4 or set UE_ROOT."
}

$ArchiveDir = Join-Path $ProjectRoot "Build\Package\$PlatformTag"
$ZipDir = Join-Path $ProjectRoot 'dist-game'
New-Item -ItemType Directory -Force -Path $ZipDir | Out-Null
$ZipPath = Join-Path $ZipDir "NeonVelocity-$PlatformTag.zip"
if (Test-Path $ZipPath) { Remove-Item $ZipPath }

Write-Host "Building Win64 Shipping -> $ArchiveDir"
& $RunUAT BuildCookRun `
  -project="$ProjectFile" `
  -noP4 -platform=Win64 -clientconfig=Shipping `
  -build -cook -stage -pak -archive `
  -archivedirectory="$ArchiveDir"

if ($LASTEXITCODE -ne 0) { throw "RunUAT failed with exit code $LASTEXITCODE" }

Write-Host "Zipping -> $ZipPath"
Compress-Archive -Path "$ArchiveDir\*" -DestinationPath $ZipPath -CompressionLevel Optimal
Write-Host "Done: $ZipPath"
