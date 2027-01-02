$ErrorActionPreference = "Stop"
$UE = "C:\Program Files\Epic Games\UE_5.8"
$Project = Join-Path $PSScriptRoot "..\RedSeaGauntlet.uproject" | Resolve-Path
& "$UE\Engine\Build\BatchFiles\Build.bat" RedSeaGauntletEditor Win64 Development -Project="$Project" -WaitMutex -FromMsBuild
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
Write-Host "Editor build succeeded."
