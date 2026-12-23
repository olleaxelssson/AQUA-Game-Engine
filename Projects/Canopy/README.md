# Canopy

Double-click `Canopy.aqua` in the engine root to run the benchmark. Build it first with `Scripts\BuildCanopy.cmd` if needed. The full world build includes Canopy. Open `Projects\Canopy\Canopy.aqua-proj` in Studio to edit the level. The runner loads that level at startup and uses the models and textures in `Runtime/assets`.

Each pass starts with 45 warm-up frames, then measures 240 frames along the same path. The wind advances by a fixed 1/60 second per frame. Grove, Woodland and Canopy limit terrain trees to 390, 5,000 and 10,000 respectively with automatic detail. Full mesh disables LOD at 390 trees. Visibility varies along the path.

Resizing restarts measurement. Wait for the results screen before exiting. **R** repeats the run and **Esc** exits. A **!** flags objects dropped or still loading. Each completed run writes a UTC timestamped folder under `Projects/Canopy/Results`.

- `summary.csv` records renderer, viewport, workload, average FPS, frame time percentiles, maximum frame time, GPU sample count and averages.
- `frames.csv` records instantaneous FPS (1000 divided by frame time in milliseconds), individual wall-clock intervals between frame submissions, matched GPU times where available, and scene counters. Blank GPU timings are excluded from the GPU mean. Triangle counts cover the color pass.
- `passes.csv` records the mean GPU time of each render pass. A wait inside a pass counts as time.

Compare runs at the same resolution and renderer with other GPU workloads closed. Average FPS uses the total elapsed time. The p99 time shows how slow the slowest 1% of frames were at the threshold. Lower is better.

Run `powershell -File Scripts\TestCanopy.ps1` from the engine root for an automated Direct3D 11 run and log checks. Pass `-Run Projects/Canopy/Results/<folder>` to verify an existing run. The test fails when Grove is less than 1.3 times as fast as Full mesh or 1.05 times as fast as Canopy: then a frame limit or another program held the run back. Close other programs that use the GPU and run it again. It also fails when Canopy.exe contains `WaitForInputIdle`, the call that held some runs at 33 FPS.

For comparisons, run `Canopy.exe --d3d11 --auto-exit` with `--detail-groups` (trees become impostors below 20 % of the picture's height) or `--particles` (ten clouds of 500 particles).
