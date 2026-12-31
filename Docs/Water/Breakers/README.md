# Wind waves and curved banks

[Open comparison sliders](index.html) · [Cove](Cove.mp4) · [Beach](Beach.mp4) · [Crest](Lip.mp4) · [Jetty](Ocean.mp4)

Open Projects/Water/Water.aqua-proj and play Cove for the curved shoreline, Beach for the sand or Ocean to try the skiff. The left side shows the earlier surf pass. The right adds all four controls below. The Beach and Ocean baseline captures used the saved build from 48a7784. The new cameras and timed comparisons use the same executable with the additions disabled for the control. Each pair uses the same geometry and clock. The movies advance water and camera motion with the rigid bodies held at their initial poses.

## Timings

RTX 3050 OEM · Direct3D 11 · 1920 × 1080. All numbers are milliseconds. The entries average two runs of 360 frames after 1.5 seconds of warm-up per camera. CPU submission includes the spectral calculation and mesh generation. CPU and GPU work overlap.

| Camera | GPU median | CPU submission | Frame median | Frame p95 | Frame change |
|---|---|---|---|---|---|
| Beach | 3.87 → 4.03 | 1.50 → 2.01 | 3.98 → 4.26 | 5.34 → 5.50 | +0.28 |
| Cove | 4.29 → 4.36 | 1.49 → 1.89 | 4.45 → 4.57 | 5.47 → 5.57 | +0.12 |
| Crest | 3.57 → 4.08 | 1.64 → 2.11 | 3.72 → 4.26 | 4.97 → 5.78 | +0.54 |
| Jetty | 3.81 → 4.34 | 1.58 → 2.15 | 3.99 → 4.52 | 5.25 → 6.01 | +0.53 |

Raw trials in order include [control 1](P1.txt), [updated 1](N1.txt), [updated 2](N2.txt) and [control 2](P2.txt). The cove and beach differences are within the variation between some runs. The benchmark excludes gameplay physics.

## Controls and limits

- **spectrum** adds a 64 × 64 wind sea. A deterministic directional spectrum evolves with deep-water dispersion. Two inverse FFT passes supply heights, slopes and curvature. Buoyancy samples the same periodic 48 m tile. The wind direction is fixed. This is a single band.
- **detect** reads bed depth from upright height fields and fixed oriented boxes at least two metres wide. Reopen the level after editing banks. With surf enabled, beach_x and beach_z locate the 48 × 64 m area. Depth controls breaking, contact foam and wetness. Waves and foam still travel mainly toward positive X. There is no automatic patch placement across the whole map, diffraction or general mesh detection.
- **curl** builds an overhanging ribbon along connected crest maxima. The underside is visible from low angles. This is a visual approximation. Physics uses the single-valued water surface. Disconnected peaks can cause abrupt ends or a visible seam.
- **spray** integrates moving droplet density through local ellipsoids. A fragment ray intersects each volume and samples moving 3D noise at eight points along the chord. The result uses exponential attenuation. There are no individual particle collisions.

The demo uses spectrum 0.85, detect 1, curl 1 and spray 0.85. Set them to zero for the previous behavior. Build WaterBench in build/engine and run Scripts/CompareWater.ps1 -Breakers to repeat the comparison.

Studio played all six levels for 60 steps. The waterAnswers test passed, including FFT periodicity, mean and time checks. [Exported Ocean](Backends.png) ran on D3D11 and D3D12 (top), Vulkan and OpenGL (bottom). These are startup checks. Boat handling through a curling wave remains unverified.
