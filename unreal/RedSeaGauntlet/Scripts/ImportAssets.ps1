$ErrorActionPreference = "Stop"
$UE = "C:\Program Files\Epic Games\UE_5.8"
$ProjectRoot = Resolve-Path (Join-Path $PSScriptRoot "..")
$Project = Join-Path $ProjectRoot "RedSeaGauntlet.uproject"
$Blender = "C:\Program Files\Blender Foundation\Blender 5.2\blender.exe"
$BlendScript = Join-Path $ProjectRoot "Tools\blender\build_ue_assets.py"
$Py = Join-Path $ProjectRoot "Tools\unreal\setup_project.py"

Write-Host "Building Blender hero assets..."
& $Blender --background --python $BlendScript
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host "Importing into Unreal Editor..."
& "$UE\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$Project" -unattended -nop4 -nosplash -ExecutePythonScript="$Py"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
Write-Host "Import complete."
