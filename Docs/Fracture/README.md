# Displaced concrete

[Compare the renders](index.html) · [Pier](PierAfter.level) · [Steps](StepsAfter.level) · [Timing samples](runs.txt)

## Studio

Select a closed convex rigid mesh and open Material → Edge decals. Enable Chipped stone / concrete and Bake missing chunks. Use Damage to choose coverage, Breakup for boundary variation, Cut depth for the maximum inward movement in metres and Fracture seed to change the pattern. Apply with Create or update edge decals. To restrict damage to specific creases, generate strips first and remove unwanted children before baking.

The bake uses the actual projector widths. Set Width per face before creating strips, or scale existing projectors to change their reach. Cut depth is limited by the strip radius and the distance to the interior point. Start with a depth of one third of the width. The bake option resets after use. Undo before changing the geometry again. Changing the shader sliders alone leaves baked cuts intact.

The source mesh is preserved. The replacement under Content/Fractures uses AQUA's vertex-painted mesh format. Shading, the silhouette and depth follow the displaced triangles. The operation does not generate detached rubble, rebuild separate LOD assets or author new physics colliders. Box colliders keep their original shape. Divide concave structures into convex pieces. Input is limited to 4,000 triangles, output to 300,000 triangles per object. Dense edges can increase render cost substantially.

## Reproduce

Run `build/engine/Runtime/EdgeBench.exe d3d11 Runtime/shaders build/fracture/check fracture` after building EdgeBench. The test verifies two incident triangles per welded edge, normalized normals, inward displacement, level reload and image changes. It measures the maximum distance inside the nearest original box plane across displaced vertices. This is different from the length of the displacement vector.

The pier uses 78% damage and a 340 mm depth limit. The five treads use 69% and 76 mm. Seed 7 is the main bake and 29 the alternate. Cameras, textures and lights are fixed for each scene. The benchmark warms up for 500 ms per pass and takes 180 GPU samples at 1280 × 720. The comparison uses the median of three pass medians per variant. Control repeats the original shader-only scene at the end of each run. Some runs overlapped Studio compilation. Bake timings exclude disk I/O. Scene triangle counts include the floor.
