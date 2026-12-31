# Vertex painting and terrain horizon culling

[Compare the images](index.html) · [Raw timings](timings.txt) · [Reproduction scene](bench.cpp)

## Paint a mesh

Select a static mesh in Studio and open **Tools → Terrain → Vertex paint**. Pick a color, enable the channels to change, and drag over the mesh. Shift smooths toward the weighted average of nearby colors. Ctrl restores white on the active channels. Escape cancels a stroke. Use Undo and Redo to move between snapshots.

The brush is spherical in world space. A large radius can reach the back of a thin object. The vertex density determines the finest paintable detail. RGB multiplies the material in the lit shader. Alpha affects supported cutout materials. There is no four-texture material mixer for ordinary meshes. Terrain still uses its separate four-layer tool.

A stroke writes a new rigid mesh under Content/Painted and changes the selected object's model reference. The source and other instances keep their old colors. Save the level to retain that reference. Keep the .vpaint files with the project. Each snapshot stores the full triangle list, so large meshes and long histories can use substantial disk space. Explicit LOD groups, skinned meshes, impostors and runtime-generated geometry are excluded.

## Terrain visibility

The renderer samples transverse terrain rows into 256 angular bins. It saves the lowest guaranteed obstructing height across each bin along with the distance to that ridge. Only a fully covered rigid bound behind the ridge loses camera visibility. Light and shadow visibility bits remain independent. Terrain LOD error is subtracted from the occluder. Studio exposes the session setting `horizonCull` and the renderer exposes `Lighting::horizon(bool)`. Both general occlusion and horizon culling are enabled by default.

The test uses the first eligible axis-aligned, unit-scale heightfield under a perspective camera. It skips fields with cut holes, near-ground views without clearance, reflection clips and very wide fields of view. Objects outside the selected 90-degree horizontal sector fall back to normal visibility checks. Dense grass batches and impostors use the existing paths.

## Measurement

D3D11, RTX 3050 OEM, 1920 × 1080, fixed cameras. Each setting ran twice for 360 frames after 1.5 seconds of warmup per run, in before / after / after / before order. Figures in milliseconds are the means of run medians, or of run p95 values for the last column. CPU submission and GPU execution overlap. These are offscreen rendering tests without gameplay or editor input.

| Scene | GPU | CPU submission | Frame | Frame p95 |
|---|---:|---:|---:|---:|
| Unpainted | 1.407 | 0.127 | 1.406 | 1.491 |
| Painted | 1.411 | 0.137 | 1.410 | 1.495 |
| Ridge off | 1.693 | 2.735 | 3.167 | 3.951 |
| Ridge on | 1.280 | 1.424 | 1.616 | 2.152 |

The stone test uses the Studio brush code programmatically, with the same vertex format for both controls. The 0.004 ms difference is smaller than the variation between runs. A separate 2,000-dab CPU test measured 0.00546 ms per dab on 1,080 triangle corners, excluding picking, preview uploads and saving.

The stress test places 12,000 boxes including tall markers beyond a ridge. Ordinary occlusion remains enabled in both runs. Color-pass triangles went from 161,160 to 17,664 and objects from 12,013 to 55. The PNG files match byte for byte. The 49% reduction in frame time applies to this high-occlusion layout. It does not predict gains for an open landscape.

## Repeat from the engine root

Run in a Visual Studio developer shell with the engine build configured. Use a fresh output folder when changing fixture geometry.

```powershell
cmake --build build/engine --target RidgeBench
build/engine/Runtime/RidgeBench.exe d3d11 Runtime/shaders build/ridge/repeat
Scripts/BuildStudio.cmd
Scripts/TestVertexPaint.ps1 -InputFolder build/ridge/repeat
```
