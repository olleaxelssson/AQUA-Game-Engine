param([string]$Run)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
if (!$Run) {
    $bin = Join-Path $root 'build/cmake/bgfx'
    $results = Join-Path $root 'Projects/Canopy/Results'
    # This call held some runs at 33 fps, but only when a start went wrong (log entry 68). So look for the call itself.
    if ([Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes("$bin/Canopy.exe")).Contains('WaitForInputIdle')) { throw 'Canopy.exe waits in WaitForInputIdle' }
    $before = @(Get-ChildItem $results -Directory -ErrorAction SilentlyContinue).Name
    $process = Start-Process "$bin/Canopy.exe" -WorkingDirectory $bin -WindowStyle Hidden -PassThru -ArgumentList '--d3d11 --auto-exit'
    if (!$process.WaitForExit(300000)) { throw 'Canopy timed out' }
    if ($process.ExitCode) { throw "Canopy exited with code $($process.ExitCode)" }
    $new = @(Get-ChildItem $results -Directory | Where-Object { $_.Name -notin $before })
    if ($new.Count -ne 1) { throw 'Expected one new result folder' }
    $Run = $new[0].FullName
}
$summary = Import-Csv "$Run/summary.csv"
$frames = Import-Csv "$Run/frames.csv"
if ($summary.Count -ne 4 -or $frames.Count -ne 960) { throw 'Incomplete run' }
foreach ($name in 'Grove','Woodland','Canopy','Full mesh') {
    $score = @($summary | Where-Object stage -eq $name)
    $rows = @($frames | Where-Object stage -eq $name)
    if ($score.Count -ne 1 -or $rows.Count -ne 240) { throw "Incomplete stage $name" }
    $ms = 0.0
    $gpu = 0
    foreach ($row in $rows) {
        if ([double]$row.frame_ms -le 0 -or [double]$row.triangles -le 0 -or [int]$row.dropped -or [int]$row.loading) {
            throw "Invalid timing or incomplete draw at $name frame $($row.frame)"
        }
        if ([Math]::Abs([double]$row.fps * [double]$row.frame_ms - 1000) -gt 0.02) {
            throw "FPS mismatch in $name frame $($row.frame)"
        }
        $ms += [double]$row.frame_ms
        if ($row.gpu_ms) { $gpu++ }
    }
    if ([Math]::Abs(240000 / $ms - [double]$score[0].avg_fps) -gt 0.01 -or $gpu -ne [int]$score[0].gpu_samples) {
        throw "Summary mismatch in $name"
    }
}
# Full mesh has many times the triangles of Grove, and Canopy has 10,000 trees instead of 390. A frame limit or other GPU work hides that.
# 1.05: limited runs reached 1.04, sound ones start at 1.06.
$fps = @{}
foreach ($row in $summary) { $fps[$row.stage] = [double]$row.avg_fps }
if ($fps['Grove'] -lt 1.3 * $fps['Full mesh'] -or $fps['Grove'] -lt 1.05 * $fps['Canopy']) {
    throw "Something held this run back, so do not compare it: Grove $($fps['Grove']) fps, Canopy $($fps['Canopy']) fps, Full mesh $($fps['Full mesh']) fps"
}
$summary | Format-Table stage, tree_limit, avg_fps, p95_ms, p99_ms, mean_triangles
Write-Output "Verified $Run"
