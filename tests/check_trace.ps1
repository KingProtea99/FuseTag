# Semantic trace check: replays every replays/*.rec with --state-trace and compares every sampled state value (path + value, enums by name)
# with tests/trace/<name>.trace.gz. Unlike the hash replay (check_replays.ps1) it survives a change of memory layout: only values and field names count.
# A difference names the first fields and ticks that moved. Re-record on purpose with -Record.
# Lines are compared as a set per tick, so a field that moved in memory or in the file order does not matter.
# -Map <file>: while a migration moves state (slot fields into components), lines "<regex> => <replacement>" rewrite the golden paths
# before comparing, and "ignore <regex>" drops lines from both sides (fields the migration added) (tests/trace/migration.map). Delete the map and re-record with -Record once the new layout is the baseline.
#   pwsh -NoProfile -File tests/check_trace.ps1 [-Config Release] [-Exe <FuseTag_headless>] [-Record] [-Every 30] [-Map tests/trace/migration.map]
param(
    [string]$Config = "Release",
    [string]$Exe = "",
    [switch]$Record,
    [int]$Every = 30,
    [string]$Map = ""
)
$ErrorActionPreference = "Continue"
$game = Split-Path -Parent $PSScriptRoot
if ($Map -eq "" -and (Test-Path (Join-Path $game "tests/trace/migration.map"))) { $Map = "tests/trace/migration.map" }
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
    $rules = @()
    if ($Map -ne "") { foreach ($line in Get-Content (Join-Path $game $Map)) { if ($line -match "^\s*(#|$)") { continue }; if ($line -match "^\s*ignore\s+(.+)$") { $rules += ,@("ignore", $Matches[1].Trim()); continue }; $p = $line -split "\s=>\s", 2; $rules += ,@($p[0].Trim(), $p[1].Trim()) } }
    $ignore = @($rules | Where-Object { $_[0] -eq "ignore" } | ForEach-Object { $_[1] }); $rules = @($rules | Where-Object { $_[0] -ne "ignore" })
    function Split-Ticks($lines, $rewrite) {
        $ticks = [System.Collections.Generic.SortedDictionary[int, System.Collections.Generic.List[string]]]::new(); $cur = $null
        foreach ($l in $lines) {
            if ($l -match "^T (\d+)$") { $cur = [int]$Matches[1]; $ticks[$cur] = New-Object System.Collections.Generic.List[string]; continue }
            if ($null -eq $cur -or $l -eq "") { continue }
            $skip = $false; foreach ($pattern in $ignore) { if ($l -match $pattern) { $skip = $true; break } }
            if ($skip) { continue }
            if ($rewrite) { foreach ($r in $rules) { $l = [regex]::Replace($l, $r[0], $r[1]) } }
            $ticks[$cur].Add($l)
        }
        return $ticks
    }
    $want = Split-Ticks ((Read-Gz $golden) -split "\r?\n") $true
    $have = Split-Ticks ([IO.File]::ReadAllText($trace) -split "\r?\n") $false
    $diffs = New-Object System.Collections.Generic.List[string]
    foreach ($tick in $want.Keys) {
        if (-not $have.ContainsKey($tick)) { $diffs.Add("tick ${tick}: missing from the new trace"); continue }
        $w = [System.Collections.Generic.HashSet[string]]::new([string[]]$want[$tick]); $h = [System.Collections.Generic.HashSet[string]]::new([string[]]$have[$tick])
        $onlyW = [System.Collections.Generic.HashSet[string]]::new($w); $onlyW.ExceptWith($h); $onlyW = @($onlyW | Sort-Object); $onlyH = [System.Collections.Generic.HashSet[string]]::new($h); $onlyH.ExceptWith($w); $onlyH = @($onlyH | Sort-Object)
        for ($k = 0; $k -lt [Math]::Max($onlyW.Count, $onlyH.Count) -and $diffs.Count -lt 8; ++$k) {
            $a = if ($k -lt $onlyW.Count) { $onlyW[$k] } else { "<none>" }; $b = if ($k -lt $onlyH.Count) { $onlyH[$k] } else { "<none>" }
            $diffs.Add("tick ${tick}: want '$a' have '$b'")
        }
        if ($diffs.Count -ge 8) { break }
    }
    if ($diffs.Count -eq 0) { Write-Host "${name}: TRACE ok" }
    else { Write-Host "${name}: TRACE differs (first $($diffs.Count))" -ForegroundColor Red; $diffs | ForEach-Object { Write-Host "  $_" }; $failed++ }
}
Pop-Location
if ($failed) { Write-Host "TRACE FAILED ($failed)" -ForegroundColor Red; exit 1 }
if (-not $Record) { Write-Host "TRACE ok" }
