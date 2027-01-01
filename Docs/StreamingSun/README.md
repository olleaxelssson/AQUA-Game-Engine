# Saint-Barthélemy • incremental streaming and static sun shadows

[Interactive comparisons](index.html) · [Raw frames](frames.csv) · [Pass logs](passes.txt) · [Pixel counts](pixels.txt)

A is the renderer at 4767580. B uses the new cache and streaming changes. The same extended ForestGpuBench drove both versions on an RTX 3050 OEM using D3D11 and native targets. Each row reads before → after. Negative GPU changes mean less time.

Stationary 1440p improved in both runs. Stationary 4K drew about 40% fewer batches, but its frame time varied by run. Camera motion removed the draw savings.

## Stationary harbor

| Size | Median GPU ms | Change | P95 ms | Draws | Samples |
|---|---|---|---|---|---|
| 1080p | 18.33 → 19.00 | +3.7% | 21.84 → 28.94 | 3330 → 3331 | 120 → 114 |
| 1440p | 19.12 → 18.50 | -3.2% | 20.42 → 21.34 | 3342 → 2033 | 104 → 105 |
| 4K | 22.06 → 24.44 | +10.8% | 22.94 → 32.39 | 3340 → 1993 | 119 → 104 |

## Stationary harbor, reversed order

| Size | Median GPU ms | Change | P95 ms | Draws | Samples |
|---|---|---|---|---|---|
| 1080p | 18.27 → 18.57 | +1.6% | 23.21 → 21.89 | 3329 → 3329 | 168 → 171 |
| 1440p | 19.28 → 18.14 | -5.9% | 24.81 → 20.50 | 3342 → 2033 | 155 → 169 |
| 4K | 23.59 → 19.96 | -15.4% | 24.84 → 22.79 | 3340 → 1993 | 178 → 180 |

## Moving camera

| Size | Median GPU ms | Change | P95 ms | Draws | Samples |
|---|---|---|---|---|---|
| 1080p | 18.01 → 18.29 | +1.6% | 20.54 → 27.57 | 3317 → 3317 | 120 → 118 |
| 1440p | 19.98 → 19.21 | -3.8% | 29.38 → 20.15 | 3333 → 3333 | 112 → 103 |
| 4K | 21.89 → 24.52 | +12.0% | 24.07 → 25.41 | 3333 → 3333 | 117 → 118 |

## Pixel checks

| Size | Mean RGB error / 255 | Pixels over 2 | Pixels over 8 | Max delta |
|---|---|---|---|---|
| 1080p | 0.00011 | 41 | 8 | 18 |
| 1440p | 0.00275 | 89 | 26 | 27 |
| 4K | 0.00685 | 357 | 90 | 73 |

The displayed PNGs use sample 32 with opaque output alpha. The maximum difference per pixel determines the two threshold counts. Five held views per resolution were also compared in RGBA after six stationary frames. The pixel log gives width and camera step, changed pixel count, maximum channel difference, submitted draws and triangles. The wider culling volume and GPU plant order can change edge pixels. Frames are not bit-identical.

## Streaming replay

| Build | Transitions | Median transition | Worst poll | Worst tick | Over 16.67 ms | Late waits | Pending at end |
|---|---|---|---|---|---|---|---|
| A | 11 | 7.71 | 5.14 | 14.29 | 0 | 0 | 0 |
| B | 11 | 8.77 | 4.18 | 13.67 | 0 | 0 | 0 |

[Before ticks](Atravel.csv) · [After ticks](Btravel.csv)

The separate CPU replay traverses about 346 m out and back from (178, 60) along the waterfront. It exercises Regions, physics, components, sound setup, asset requests and GPU uploads at 60 simulated ticks per second. A tick sums update, request and poll. It excludes drawing, presentation, sleeping and worker execution outside the timed section. This is a resolution-independent streaming test. Maxima describe this run and vary with asset residency and scheduling.

An early baseline poll took 55.52 ms. That spike did not repeat, so the table uses the isolated repeat baseline. An intermediate build with slicing alone measured 10.43 ms per median transition and 17.91 ms at worst. The final build also collects dependencies in parallel on large updates. Rendering measurements use the identical draw code and initial loading path, recorded before this last change to subsequent asset requests.

## How to interpret the rendering test

The camera faces the harbor at (178, 3.2, 60) with seven real sectors and 4,153 objects preloaded. The moving test shifts the eye laterally by up to 0.6 m. Time, weather and actor poses are held fixed. This is a renderer replay with the level's post settings and the default Lighting path. The full Player runs scripts, animates the world and enables alternate far-cascade reuse outside filming. Those changes can prevent cache hits. These timings do not predict live gameplay FPS.

The initial A then B runs submit 120 frames per size. The reverse-order stationary run submits 180. Warm-up takes 240 frames for the first size and 48 thereafter. GPU timers are asynchronous. Repeated frame IDs and invalid timestamps are discarded. The tables use the upper median and 95th percentile of each set. Draw counts describe CPU submissions and can be offset from their corresponding GPU timestamp. GPU time includes stalls. Avoid adding individual pass medians.

## Implementation and limits

- Regions schedule worker preparation up to 16 m ahead, capped at 20% of the load radius. Workers build the save-state matching rows. The live world publishes a sector atomically at the existing boundary. Collision and component attachment can still cause spikes.
- For updates of 2,048 or more objects, validation, texture discovery and mesh discovery run concurrently and finish before changing renderer state.
- After startup, asset polling yields after 12 uploads or a 1.5 ms soft target. A single upload can exceed it. Synchronous preparation drains all work. Loading the final textures can take additional frames.
- Each sun cascade checks its projection, geometry and instance selection, cutouts, terrain ranges, skin poses and plant inputs before retaining depth. Changes trigger a redraw. TAA uses a conservative frustum for shadow receivers and plant selection. Exact plant commands can be retained. No change to native resolution, shadow resolution, texture quality, view distance or shadow count.
- A changing wind clock or a moving caster can invalidate an entire tile. Static and moving geometry share each cascade. The renderer does not reuse an old shadow at a new projection.

## Reproduction

Use the same Runtime/tests/forest_gpu.cpp for both Release builds. From the repository root, replace ROUTE with still or moving and VERSION with A or B. For the travel test use 2100 and stream. For image readbacks use 0 and hold, writing A and then B to the same folder.

    build/engine/Runtime/ForestGpuBench.exe d3d11 Runtime/shaders Runtime/shaders OUTPUT 120 VERSION profile ../Engine-My-Games/Saint-Barthelemy/Levels/Saint-Barthelemy.level ROUTE
