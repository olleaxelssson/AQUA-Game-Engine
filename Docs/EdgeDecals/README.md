# Edge decals

[Compare the screenshots](index.html) · [Open the sample level](../../Projects/Surfaces/Levels/Edge%20wear.level)

## Studio

1. Select a rigid mesh in the Inspector.
2. Open the **…** menu in the Material header and choose **Edge decals**.
3. Set **Width per face**, **Crease angle** and **Minimum length**. Start at 0.035 m, 45 degrees and 0.1 m for a cabinet.
4. Choose the exposed material color, opacity and breakup. Click **Create edge decals**.
5. Expand the object in the hierarchy. Each **Edge wear** child is a regular Decal. Delete unwanted strips or edit their materials individually. Undo removes the entire batch.

The console command `edgedecals 0.035 45 0.1` runs the same operation on the current selection. Save the level to keep the projectors. If the underlying mesh changes, its edges are not regenerated automatically. Remove the generated children before creating another batch.

## Manual placement and textures

Add a Decal component to a box and choose **Edge** in the edge field. Put the center line of its red X axis on the crease. Rotate around X so the two faces are on opposite sides of local Y. The X scale gives the length. The smaller transverse half-extent sets the reach on each face. Use positive scale and disable shadow casting on the projector. The generated children already do this.

A strip texture runs along U. The image folds at V = 0.5. Use an RGBA texture with transparent edges for custom chips, trim, a weld or a painted stripe. White material tint preserves the texture's color. Set repeat to the tile length in meters, or leave it at zero to map the full image once. Breakup at zero gives unbroken trim. Feather controls the outer fade. Seed shifts the wear pattern. All existing decals default to Flat.

## Implementation and limits

The generator matches identical mesh positions across UV and normal seams, tests the dihedral angle in world space, and sizes the projectors for the current parent transform. It ignores open boundaries, nonmanifold edges and coplanar diagonals. It does not merge consecutive segments. The generator stops above 256 strips or 500,000 candidate edges. Raise the minimum length for dense meshes.

The shader reconstructs the surface from depth and unfolds the two sides by signed radial distance. A plane-distance and normal test reduces spill onto nearby geometry. This is a volume projection, so intersecting surfaces can still pick up the mark. The effect changes shaded color and roughness without changing silhouettes or colliders. Compatible consecutive edge projectors share a [batched draw](../DecalBatch/index.html). As with ordinary decals, orthographic, raw and water reflection views do not resolve the effect.

## Repeat the checks

Build EdgeBench in build/engine and Studio with Scripts/BuildStudio.cmd. Run Scripts/TestEdgeDecals.ps1 from the engine root for the editor and rendering checks. The benchmark takes an API name, shader folder and output directory, for example `build/engine/Runtime/EdgeBench.exe d3d11 Runtime/shaders build/edges/images`. It generates a nonuniformly scaled rigid box with and without twelve edge strips, checks the projected image, and writes both levels and PNGs.


## Original results before batching

AQUA Studio created twelve strips using the Material menu and separately exercised the command, undo, redo, save and reload. The D3D11 flat decal test detected 890 green pixels and zero other changed pixels. The edge fixture passed on D3D11, D3D12, Vulkan and OpenGL.

On the RTX 3050 OEM at 1280 × 720, the fixture increased the draw count from 7 to 19. The two Direct3D 12 median frame times averaged 1.010 ms before and 1.123 ms after. GPU load varied heavily during the session, so treat this as an illustration only. The other APIs had large timing spikes. [Raw runs](runs.txt) include the D3D11 retry.
