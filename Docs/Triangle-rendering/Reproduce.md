# AQUA isolated Forest study

Use Windows x64, Visual Studio 2026 Build Tools, CMake, Ninja, Git and Python with NumPy and Pillow. Use an interactive graphics session with a compatible GPU. Run each group alone. Pause unrelated GPU jobs if possible. No network or proprietary tool is required for the tests.

## Start a new experiment

Extract the archive. Keep the original data under raw and tables. Copy the contents of the reproduce folder into a **new empty scratch directory outside the repository**. Use PowerShell from that directory. The patch changes four files in a disposable snapshot and adds diagnostics. Never apply it to a working repository. It includes forced cache hits and intentionally broken shadow behavior for a negative control.

~~~powershell
$ErrorActionPreference = 'Stop'
if (Test-Path src) {throw 'Use a new empty scratch folder with only the supplied reproduction files'}
$repo = 'D:/Github/Engine'
$tarFile = Join-Path (Get-Location) 'source.tar'
git -C $repo archive -o $tarFile e9e99a97f6db03c0d0809074b6f02c418c2f5ce2
if ($LASTEXITCODE) {throw 'Cannot export pinned commit'}
New-Item -ItemType Directory src,stock
tar -xf $tarFile -C src
if ($LASTEXITCODE) {throw 'Cannot extract snapshot'}
Push-Location src
try { & ../make.cmd
    if ($LASTEXITCODE) {throw 'Stock build failed'}
} finally {Pop-Location}
./release/Runtime/DetailTests.exe d3d11 src/Runtime stock src/Runtime/assets/Forest.level
if ($LASTEXITCODE) {throw 'Stock test failed'}
Push-Location src
try {
    git apply --check ../isolated.patch
    if ($LASTEXITCODE) {throw 'Snapshot does not match'}
    git apply ../isolated.patch
    if ($LASTEXITCODE) {throw 'Cannot apply the experiment'}
    & ../make.cmd
    if ($LASTEXITCODE) {throw 'Probe build failed'}
} finally {Pop-Location}
~~~

## Repeat the groups

Each line runs independently. To reproduce the main result only, use the last line followed by `python pairstats.py`. For the full study run all lines. A zero next to each directory indicates success.

~~~powershell
python run.py p:d3d11:SCAN:PROFILE a1:d3d11:SCAN c1:d3d11:CLAMPLOD:SCAN c2:d3d11:CLAMPLOD a2:d3d11:SCAN a3:d3d11:SCAN c3:d3d11:CLAMPLOD vk:vk:SCAN dx:d3d12 gl:gl
python run.py q:d3d11:SCAN:COUNTERS e1:d3d11:SCAN e2:d3d11:SCAN e3:d3d11:SCAN large:d3d11:SCAN:LARGE lv:vk:SCAN:LARGE
python run.py qr:d3d11:REORDER:COUNTERS qk:d3d11:BYKIND:COUNTERS f1:d3d11 r1:d3d11:REORDER k1:d3d11:BYKIND k2:d3d11:BYKIND r2:d3d11:REORDER f2:d3d11 r3:d3d11:REORDER f3:d3d11 k3:d3d11:BYKIND
python run.py mref:d3d11:WIND:SHOTS magain:d3d11:WIND:SHOTS mcpu:d3d11:WIND:SHOTS:PICKCPU mstale:d3d11:WIND:SHOTS:STALE mkind:d3d11:WIND:SHOTS:BYKIND mreorder:d3d11:WIND:SHOTS:REORDER mwide:d3d11:WIND:SHOTS:DENSE msplit:d3d11:WIND:SHOTS:DENSE:BYKIND mcpuwide:d3d11:WIND:SHOTS:DENSE:PICKCPU mref0:d3d11:WIND mkind0:d3d11:WIND:BYKIND mcpu0:d3d11:WIND:PICKCPU mcpu1:d3d11:WIND:PICKCPU mkind1:d3d11:WIND:BYKIND mref1:d3d11:WIND mref2:d3d11:WIND mkind2:d3d11:WIND:BYKIND mcpu2:d3d11:WIND:PICKCPU
python run.py tm:d3d11:WIND:TAIL ts:d3d11:WIND:TAIL:STILL tv:vk:WIND:TAIL
python run.py paired:d3d11:PAIR pairedhd:d3d11:PAIR:LARGE
~~~

The supplied patch combines the successive probes into one build. The experiment ran in stages. The earliest groups did not include both/list-only shots, later query and per-kind options, or motion tests. The consolidated harness adds the same missing controls on rerun. Additional controls can shift timing. Earlier motion logs used literal backslash-n record separators. These separators have been normalized to newlines in the archive and consolidated harness. No time samples have been edited. The consolidated build passed a moving-view and a per-kind counter smoke check. The initial broken reorder runs b1–3 and qb have been discarded. Only the corrected R and QR runs measure reorder. Tests use the archived checked-in shaders.

~~~powershell
python summary.py e1,e2,e3 f1,f2,f3 r1,r2,r3 k1,k2,k3 a1,a2,a3 c1,c2,c3 img
python motionstats.py
python pairstats.py
python audit.py
~~~

## Read the data

- **E1–3** are the primary static timings. **Q** is the separate Direct3D 11 pipeline query. **P** is the profiler. **A1–3** are earlier standard sweeps and the control for **C1–3**, which use clamped attribute error. **F1–3** are same-build controls for **R1–3** (cache then fetch optimization) and **K1–3** (per-kind GPU buffers). **QR** and **QK** are their counter runs. **VK, DX, GL, LARGE and LV** are one-off backend or 1080p probes. Lowercase directory names match the commands.
- **Base** is GPU selection at 1 px, **repeat** its repeat, **cpu** the counter-friendly CPU selection, **full** CPU full-detail, **lod** CPU LOD only, **half** and **two** the CPU error sweeps. **noZ** disables the impostor occlusion optimization only. **reuse** retains the sun atlas, **lists** retains just the indirect output, **both** retains both. **10k** raises the limit to 10,000. Other still modes use 390. **paired** and **pairedhd** alternate hits and misses at 720p and 1080p. Each numbered pair has two images. See pairs.csv.
- **Mref** uses wind and the camera path, **magain** is the repeat, **mcpu** changes selection, **mkind** uses grouped GPU buffers, **mreorder** changes indices, and **mstale** reuses stale shadows on purpose. **Mwide, msplit and mcpuwide** test 10,000 trees. Numbered motion groups record timing without image readback. **Tm, ts, tv** are longer profiler traces for motion, still and Vulkan motion.
- In the raw logs **COUNT** lists mode, IA primitives, vertex shader, pixel shader and compute shader invocations, then clipper output primitives. **VIEW** is mode, median ms, view label. **MESH** is model, first corner, triangles, unique records across the chain, cumulative error, simulated ACMR for a 16-entry cache and simulated fetch bytes. **EXTRA** reports mode, Stats.plants, hidden, dropped, loading and partial CPU-only sun batch counts. These partial counts omit terrain, individual draws and GPU-selected plants. Do not treat them as all-pass totals.
- Use runs.csv or the raw frame CSVs for timings. Log-line times are simple sample medians. The report uses deduplicated GPU frame IDs. P95 uses linear interpolation. Pass IDs can lag the global frame. The raw P view samples aggregate identically named entries. The longer T logs retain pass frame IDs. Do not sum duplicate labels. The counter query stalls intentionally and must stay outside performance runs.
- Image metrics ignore alpha. RGB mean absolute error is on the 0–255 scale. Pixel thresholds test the maximum absolute channel difference. The tile metric excludes incomplete edge tiles. PSNR uses the mean squared error over RGB and a peak of 255. The quality.csv row with candidate a1 or a110k compares the run's active base to the matching A1 control. The captures folder beside the archive includes representative original images. The HTML has four interactive comparisons. Run the scripts to regenerate the complete capture set.

The source is local to the project. This archive is for project review. It contains no production assets, compiled engine, third-party library or vendor SDK.
