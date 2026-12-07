# Decode the game's cutscenes into a format the port can play back without an
# H.264 decoder.  Output: one raw RGB565 little-endian file per clip, 240x160 at
# 15 fps (507 frames for the 33.8 s lab clip -> 38 MB).
#
# Runtime side: media.c uploads frame N as a GL texture and draws it over the
# cutscene view, then posts MPMoviePlayerPlaybackDidFinishNotification.
param(
    [string]$AppDir = "work\app\Payload\ZombieInfectioniPadUS.app",
    [string]$OutDir = "work\frames_cut",
    [int]$Width = 240,
    [int]$Height = 160,
    [int]$Fps = 15
)
$ErrorActionPreference = "Stop"
$ff = "C:\Users\Administrator\AppData\Roaming\qianfan-desktop-app\lightsandbox\native\bin\ffmpeg.exe"
if (-not (Test-Path $ff)) { throw "ffmpeg not found at $ff" }
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null

Get-ChildItem $AppDir -Filter *.m4v | ForEach-Object {
    $dst = Join-Path $OutDir ($_.BaseName + ".rgb565")
    Write-Host "[cut] $($_.Name) -> $dst"
    & $ff -y -loglevel error -i $_.FullName -vf "scale=${Width}:${Height}" -r $Fps `
        -pix_fmt rgb565le -f rawvideo $dst
    $len = (Get-Item $dst).Length
    $frameBytes = $Width * $Height * 2
    Write-Host ("[cut] {0}: {1:N1} MB, {2} frames" -f $_.BaseName, ($len / 1MB), ($len / $frameBytes))
}
