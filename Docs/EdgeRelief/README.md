# Edge relief

[Compare the six captures](index.html) · [Raw measurements](runs.txt)

## Studio

1. Select the rigid object and open **Material → … → Edge decals**.
2. Leave **Bake bevel and weighted normals** off to keep the original mesh.
3. Set **Damage** to choose how much of each strip is chipped. Zero keeps a clean highlight, 0.5 uses the original chip threshold and 1 fills most of the strip. **Opacity** controls the strength of the exposed material separately.
4. Adjust **Bevel normals** for the width of the curved highlight relative to the strip width. **Parallax depth** moves wear with viewing angle. Set both to zero to return to the original projection.
5. Choose **Create or update edge decals**. On existing generated strips this applies damage, parallax and rounding together without replacing their layout, colours or seeds. Undo restores the previous settings. Individual child Decal components also expose damage, rounding and parallax.

The mesh bake option disables virtual rounding when applied. Turning the bake checkbox off does not restore a previously baked mesh. Undo the bake or restore the original asset first.

## Rendering

Both batched and individual projectors reconstruct the receiver from depth. A quarter-circle profile rotates its shading normal toward the outside of the crease. A single bounded height-field offset shifts the unfolded strip coordinates using the eye direction, analytic recess and procedural pits. This simulates surface relief without moving vertices or writing depth. Expect sharp outlines, unchanged shadow geometry and no parallax self-occlusion. Clean highlights approximate the parent using its tint, metallic and roughness values. They cannot reproduce a fully textured receiver material.

## Measurement

Build EdgeBench and run `build/engine/Runtime/EdgeBench.exe d3d11 Runtime/shaders build/relief/test relief`. Each run renders original decals, shader relief, mesh bevel, then the reverse order. Each pass warms up for 800 ms and measures 300 frames. Three Direct3D 11 runs give 1,800 measured frames per configuration. The report uses the median of the six pass medians and the median of the six p95s. Other APIs were smoke tests only, some overlapping Studio tests.

The cabinet is 2.5 m wide, with 145 mm wear strips. Shader rounding is 55% of strip width, parallax 45% and damage 50%. The real mesh uses an 80 mm radius and six segments. The floor adds twelve colour-pass triangles to all reported totals. The original control uses the current shader with relief disabled.
