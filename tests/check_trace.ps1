# Semantic trace check: replays every replays/*.rec with --state-trace and compares every sampled state value (path + value, enums by name)
# with tests/trace/<name>.trace.gz. Unlike the hash replay (check_replays.ps1) it survives a change of memory layout: only values and field names count.
# A difference names the first fields and ticks that moved. Re-record on purpose with -Record.
#   pwsh -NoProfile -File tests/check_trace.ps1 [-Config Release] [-Exe <FuseTag_headless>] [-Record] [-Every 30]
param(
    [string]$Config = "Release",
    [string]$Exe = "",
    [switch]$Record,
    [int]$Every = 30
)
$ErrorActionPreference = "Continue"
$game = Split-Path -Parent $PSScriptRoot
$os = if ($IsWindows -or $env:OS -eq "Windows_NT") { "windows" } else { "linux" }
$suffix = if ($os -eq "windows") { ".exe" } else { "" }
if ($Exe -eq "") { $Exe = Join-Path $game "build/$os/$Config/bin/FuseTag_headless$suffix" }
if (-not (Test-Path $Exe)) { Write-Host "Build first: $Exe not found" -ForegroundColor Red; exit 1 }
$Exe = (Resolve-Path $Exe).Path
$work = Join-Path $game "build/trace"
New-Item -ItemType Directory -Force $work, (Join-Path $game "tests/trace") | Out-Null

function Read-Gz([string]$path) {
    $in = [IO.File]::OpenRead($path); $gz = [IO.Compression.GZipStream]::new($in, [IO.Compression.CompressionMode]::Decompress)
    $reader = [IO.StreamReader]::new($gz); $text = $reader.ReadToEnd(); $reader.Dispose(); $gz.Dispose(); $in.Dispose(); return $text
}
function Write-Gz([string]$from, [string]$to) {
    $in = [IO.File]::OpenRead($from); $out = [IO.File]::Create($to); $gz = [IO.Compression.GZipStream]::new($out, [IO.Compression.CompressionLevel]::SmallestSize)
    $in.CopyTo($gz); $gz.Dispose(); $out.Dispose(); $in.Dispose()
}

$failed = 0
Push-Location $game
foreach ($rec in Get-ChildItem "replays/*.rec" | Sort-Object Name) {
    $name = $rec.BaseName
    $scene = "assets/scenes/" + ($name -split "_")[0] + ".scene"
    $trace = Join-Path $work "$name.trace"
    $out = & $Exe --scene $scene --replay-inputs $rec.FullName --state-trace $trace --state-trace-every $Every 2>&1 | ForEach-Object { "$_" }
    if (-not (Test-Path $trace)) { Write-Host "${name}: no trace written (does this build have --state-trace?)" -ForegroundColor Red; $failed++; continue }
    $golden = Join-Path $game "tests/trace/$name.trace.gz"
    if ($Record) { Write-Gz $trace $golden; Write-Host "${name}: recorded $golden"; continue }
    if (-not (Test-Path $golden)) { Write-Host "${name}: no golden trace (run with -Record)" -ForegroundColor Red; $failed++; continue }
    $want = (Read-Gz $golden) -split "\r?\n"
    $have = [IO.File]::ReadAllText($trace) -split "\r?\n"
    $tick = -1; $diffs = New-Object System.Collections.Generic.List[string]
    $n = [Math]::Max($want.Count, $have.Count)
    for ($i = 0; $i -lt $n; $i++) {
        $w = if ($i -lt $want.Count) { $want[$i] } else { "<missing>" }
        $h = if ($i -lt $have.Count) { $have[$i] } else { "<missing>" }
        if ($h -match "^T (\d+)$") { $tick = [int]$Matches[1] }
        if ($w -ne $h) { $diffs.Add("tick ${tick}: want '$w' have '$h'"); if ($diffs.Count -ge 8) { break } }
    }
    if ($diffs.Count -eq 0) { Write-Host "${name}: TRACE ok" }
    else { Write-Host "${name}: TRACE differs (first $($diffs.Count))" -ForegroundColor Red; $diffs | ForEach-Object { Write-Host "  $_" }; $failed++ }
}
Pop-Location
if ($failed) { Write-Host "TRACE FAILED ($failed)" -ForegroundColor Red; exit 1 }
if (-not $Record) { Write-Host "TRACE ok" }
