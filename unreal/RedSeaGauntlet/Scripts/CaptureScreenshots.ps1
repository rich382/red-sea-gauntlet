$ErrorActionPreference = "Stop"
$UE = "C:\Program Files\Epic Games\UE_5.8"
$ProjectRoot = Resolve-Path (Join-Path $PSScriptRoot "..")
$Project = Join-Path $ProjectRoot "RedSeaGauntlet.uproject"
$ShotDir = Join-Path $ProjectRoot "Screenshots"
New-Item -ItemType Directory -Force -Path $ShotDir | Out-Null
Get-ChildItem $ShotDir -Filter "*.png" -ErrorAction SilentlyContinue | Remove-Item -Force

$Editor = "$UE\Engine\Binaries\Win64\UnrealEditor.exe"
$Args = @(
    "`"$Project`"",
    "-game",
    "-windowed",
    "-ResX=1920",
    "-ResY=1080",
    "-RSGShot",
    "-nosplash",
    "-log"
)
$Proc = Start-Process -FilePath $Editor -ArgumentList $Args -PassThru
$Deadline = (Get-Date).AddMinutes(8)
do {
    Start-Sleep -Seconds 2
    $Alive = Get-Process -Name "UnrealEditor" -ErrorAction SilentlyContinue
    $Shots = @(Get-ChildItem $ShotDir -Filter "*.png" -ErrorAction SilentlyContinue)
    if (-not $Alive -and $Shots.Count -ge 3) { break }
    if (-not $Alive -and $Proc.HasExited -and ((Get-Date) -gt $Proc.StartTime.AddSeconds(20))) { break }
} while ((Get-Date) -lt $Deadline)

if (Get-Process -Name "UnrealEditor" -ErrorAction SilentlyContinue) {
    Write-Host "Screenshot run still active after timeout."
}

Write-Host "Screenshot run finished. Files in $ShotDir"
Get-ChildItem $ShotDir -ErrorAction SilentlyContinue | Format-Table Name, Length
