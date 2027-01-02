$ErrorActionPreference = "Stop"
$UE = "C:\Program Files\Epic Games\UE_5.8"
$ProjectRoot = Resolve-Path (Join-Path $PSScriptRoot "..")
$Project = Join-Path $ProjectRoot "RedSeaGauntlet.uproject"
$Infra = Join-Path $ProjectRoot "Saved\PixelStreamingInfrastructure"
$GetServers = "$UE\Engine\Plugins\Media\PixelStreaming2\Resources\WebServers\get_ps_servers.bat"

if (-not (Test-Path (Join-Path $Infra "SignallingWebServer"))) {
    New-Item -ItemType Directory -Force -Path $Infra | Out-Null
    Push-Location $Infra
    cmd /c "`"$GetServers`" /v 5.8"
    Pop-Location
}

$Signalling = Get-ChildItem $Infra -Recurse -Filter "Start_SignallingServer.ps1" -ErrorAction SilentlyContinue | Select-Object -First 1
if (-not $Signalling) {
    $Signalling = Get-ChildItem $Infra -Recurse -Filter "SignallingWebServer*" -ErrorAction SilentlyContinue | Select-Object -First 1
}

Write-Host "Starting Pixel Streaming 2 signalling on http://127.0.0.1:80 (or the port printed by the infra scripts)."
if ($Signalling) {
    Start-Process powershell -ArgumentList "-NoExit", "-File", $Signalling.FullName
} else {
    Write-Host "Could not find signalling scripts automatically. See README.md Pixel Streaming section."
}

Start-Process "$UE\Engine\Binaries\Win64\UnrealEditor.exe" -ArgumentList @(
    "`"$Project`"",
    "-game",
    "-windowed",
    "-ResX=1920",
    "-ResY=1080",
    "-PixelStreamingURL=ws://127.0.0.1:8888",
    "-AllowPixelStreamingCommands",
    "-log"
)
Write-Host "Open the signalling player page in Chrome/Edge after the streamer connects."
