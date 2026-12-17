# Golden replay check: replays every replays/*.rec with the headless exe and requires "REPLAY ok" (every per-tick hash equals the recording).
# A failure means simulation results changed. If that was on purpose, re-record with -Record (see notes/REPLAY_GOLDEN_2026-12-17.md).
#   pwsh -NoProfile -File tests/check_replays.ps1 [-Config Release] [-Exe <FuseTag_headless>]
#   pwsh -NoProfile -File tests/check_replays.ps1 -Record -Name <name> [-Players 3] [-Seed 7] [-Ticks 900] (overwrites that recording)
# A recording does not store its scene: <scene>_<players>p_seed<n>.rec is replayed on assets/scenes/<scene>.scene (-Record takes the same from -Name).
param(
    [string]$Config = "Release",
    [string]$Exe = "",
    [switch]$Record,
    [string]$Name = "moonmire_3p_seed7",
    [int]$Players = 3,
    [int]$Seed = 7,
    [int]$Ticks = 900,
    [string]$Scene = "",
    [int]$Port = 27160
)
$ErrorActionPreference = "Continue"
$game = Split-Path -Parent $PSScriptRoot
$os = if ($IsWindows -or $env:OS -eq "Windows_NT") { "windows" } else { "linux" }
$suffix = if ($os -eq "windows") { ".exe" } else { "" }
if ($Exe -eq "") { $Exe = Join-Path $game "build/$os/$Config/bin/FuseTag_headless$suffix" }
if (-not (Test-Path $Exe)) { Write-Host "Build first: $Exe not found" -ForegroundColor Red; exit 1 }
$Exe = (Resolve-Path $Exe).Path

if ($Record) {
    # Host + (Players-1) clients with bot input; the host writes the confirmed inputs and per-tick hashes. Scene = path under the game folder.
    $out = Join-Path $game "replays/$Name.rec"
    $logDir = Join-Path $game "build/record_replay"
    New-Item -ItemType Directory -Force $logDir | Out-Null
    Get-ChildItem $logDir -File | Remove-Item -Force
    if ($Scene -eq "") { $Scene = "assets/scenes/" + ($Name -split "_")[0] + ".scene" }
    $sceneArg = "--scene $Scene"
    Push-Location $game
    $procs = @(Start-Process -FilePath $Exe -PassThru -NoNewWindow -ArgumentList "--host $Port --local --players $Players --auto-start $Players --seed $Seed $sceneArg --exit-tick $Ticks --record-inputs `"$out`"" `
        -RedirectStandardOutput "$logDir/host.txt" -RedirectStandardError "$logDir/host_err.txt")
    Start-Sleep -Milliseconds 500
    for ($i = 1; $i -lt $Players; $i++) {
        $procs += Start-Process -FilePath $Exe -PassThru -NoNewWindow -ArgumentList "--join 127.0.0.1:$Port --threads $i $sceneArg --exit-tick $Ticks" `
            -RedirectStandardOutput "$logDir/client$i.txt" -RedirectStandardError "$logDir/client${i}_err.txt"
    }
    foreach ($p in $procs) { if (-not $p.WaitForExit(300000)) { $p.Kill(); Write-Warning "Process $($p.Id) timed out" } }
    Pop-Location
    $finals = @(Get-ChildItem $logDir -Filter *.txt | Where-Object { $_.Name -notmatch "_err" } |
        ForEach-Object { (Select-String -Path $_.FullName -Pattern "^FINAL" | Select-Object -Last 1).Line } | Sort-Object -Unique)
    if ($finals.Count -ne 1 -or $finals[0] -notmatch "desync=0") { Write-Host "FAIL: peers differ or did not finish, see $logDir ($finals)" -ForegroundColor Red; exit 1 }
    Push-Location $game
    $replay = & $Exe --scene $Scene --replay-inputs $out 2>&1 | ForEach-Object { "$_" }
    Pop-Location
    if (-not ($replay -match "^REPLAY ok")) { Write-Host "FAIL: replay of $out" -ForegroundColor Red; exit 1 }
    Write-Host "Recorded $out ($Players players, seed $Seed, $Ticks ticks, scene '$Scene'): $($finals[0])" -ForegroundColor Green
    exit 0
}

$recs = @(Get-ChildItem (Join-Path $game "replays") -Filter *.rec -File | Sort-Object Name)
if ($recs.Count -eq 0) { Write-Host "REPLAYS FAIL: no replays/*.rec" -ForegroundColor Red; exit 1 }
$failed = @()
Push-Location $game # the exe finds assets/ and mealkit.project from the working folder
foreach ($rec in $recs) {
    $scene = "assets/scenes/" + ($rec.BaseName -split "_")[0] + ".scene" # a recording does not store its scene: the name starts with it
    $output = & $Exe --scene $scene --replay-inputs $rec.FullName 2>&1 | ForEach-Object { "$_" }
    $line = ($output | Where-Object { $_ -match "^REPLAY " } | Select-Object -Last 1)
    if (-not $line) { $line = "(no REPLAY line)" }
    Write-Host "$($rec.Name): $line"
    if ($LASTEXITCODE -ne 0 -or $line -notmatch "^REPLAY ok") { $failed += "$($rec.Name) ($line)" }
}
Pop-Location
if ($failed.Count -gt 0) {
    Write-Host "REPLAYS FAIL: $($failed -join '; ')" -ForegroundColor Red
    Write-Host "Simulation results changed. On purpose: tests/check_replays.ps1 -Record, then commit the .rec." -ForegroundColor Yellow
    exit 1
}
Write-Host "REPLAYS ok ($($recs.Count) recordings)" -ForegroundColor Green
exit 0
