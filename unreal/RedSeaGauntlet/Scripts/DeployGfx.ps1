param([switch]$SkipPrep, [switch]$SkipImport, [switch]$SkipBuild, [switch]$SkipShots, [switch]$Deck, [switch]$Career, [switch]$Prize)
$ErrorActionPreference = "Continue"
$UE = "C:\Program Files\Epic Games\UE_5.8"
$Root = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$Project = Join-Path $Root "RedSeaGauntlet.uproject"
$Out = Join-Path $Root "Saved\GfxBuild"
New-Item -ItemType Directory -Force -Path $Out | Out-Null

if (-not $SkipBuild) {
    Write-Host "== Build"
    & "$UE\Engine\Build\BatchFiles\Build.bat" RedSeaGauntletEditor Win64 Development -Project="$Project" -WaitMutex 2>&1 | Tee-Object "$Out\build.log"
    if ($LASTEXITCODE -ne 0) { Write-Host "BUILD FAILED"; exit 1 }
}
if ($Career -or $Prize) { $SkipPrep = $true; $SkipImport = $true }
if (-not $SkipPrep) {
    Write-Host "== Prep"
    $PrepArgs = @("$Root\Tools\gfx\prep.py"); if ($Deck) { $PrepArgs += "--deck" }
    & "C:\Users\rich\AppData\Local\Programs\Python\Python313\python.exe" @PrepArgs
    if ($LASTEXITCODE -ne 0) { Write-Host "PREP FAILED"; exit 2 }
}
if (-not $SkipImport) {
    Write-Host "== Import"
    Remove-Item "$Out\import_log.txt" -ErrorAction SilentlyContinue
    $Py = ("$Root\Tools\gfx\ue_import.py") -replace '\\', '/'
    & "$UE\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$Project" -unattended -nop4 -nosplash -stdout -FullStdOutLogOutput "-ExecutePythonScript=$Py" *> "$Out\import_ue.log"
    if (-not (Test-Path "$Out\import_log.txt")) { Write-Host "IMPORT DID NOT RUN"; exit 3 }
    Get-Content "$Out\import_log.txt"
    Select-String -Path "$Out\import_ue.log" -Pattern "Failed to compile Material|\[SM6\].*err|error X|Shader compiler errors" | Select-Object -First 30 | ForEach-Object { $_.Line }
    if (-not (Select-String -Path "$Out\import_log.txt" -Pattern "RESULT OK" -Quiet)) { Write-Host "IMPORT FAILED"; exit 3 }
}
if (-not $SkipShots) {
    Write-Host "== Screenshots"
    $Shots = Join-Path $Root "Screenshots"
    $Mode = if ($Prize) { "-RSGPrizeTest" } elseif ($Career) { "-RSGCareerTest" } elseif ($Deck) { "-RSGDeckTest" } else { "-RSGShot" }
    Get-ChildItem $Shots -Filter $(if ($Prize) { "3*.png" } elseif ($Career) { "2*.png" } elseif ($Deck) { "1*.png" } else { "0*.png" }) -ErrorAction SilentlyContinue | Remove-Item -Force
    $Log = if ($Prize) { "$Out\prize.log" } elseif ($Career) { "$Out\career.log" } elseif ($Deck) { "$Out\deck.log" } else { "$Out\game.log" }
    Remove-Item $Log -ErrorAction SilentlyContinue
    $A = @("`"$Project`"", "-game", "-windowed", "-ResX=1920", "-ResY=1080", "-ForceRes", $Mode, "-nosplash", "-abslog=`"$Log`"")
    $P = Start-Process "$UE\Engine\Binaries\Win64\UnrealEditor.exe" -ArgumentList $A -PassThru
    if (-not $P.WaitForExit(1200000)) { Stop-Process -Id $P.Id -Force; Write-Host "SHOTS TIMED OUT" }
    Select-String -Path $Log -Pattern "RSG-GFX|RSGShot|RSGDeck|Failed to compile Material|\[SM[56]\].*(err|Custom)|Fatal error|Assertion failed" | Select-Object -First 80 | ForEach-Object { $_.Line }
    Get-ChildItem $Shots -Filter "*.png" | Format-Table Name, Length
}
Write-Host "DEPLOY DONE"
