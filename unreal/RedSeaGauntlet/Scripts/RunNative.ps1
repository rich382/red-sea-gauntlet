$ErrorActionPreference = "Stop"
$UE = "C:\Program Files\Epic Games\UE_5.8"
$Project = Resolve-Path (Join-Path $PSScriptRoot "..\RedSeaGauntlet.uproject")
& "$UE\Engine\Binaries\Win64\UnrealEditor.exe" "$Project" -game -windowed -ResX=1920 -ResY=1080 -log
