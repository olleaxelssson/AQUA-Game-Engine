# Mesh bevels and weighted normals

[Drag the comparison slider](index.html) · [Benchmark output](runs.txt)

In Studio select a rigid mesh, open **Material → … → Edge decals**, and enable **Bake bevel and weighted normals**. Set a radius in metres and the number of segments, then choose **Create edge decals**. Start with a 12 mm radius, four segments and 35 mm wear width. The screenshot deliberately exaggerates the roundover to 80 mm with six segments on a 2.5 m cabinet.

The tool saves a new .vpaint mesh under Content/Bevels. Undo restores the previous object reference. The source asset stays untouched. Existing generated wear children are kept. Otherwise AQUA places editable strips along the original sharp creases. The angle and minimum length controls filter the strips. The bake rounds every convex crease on the solid. To change radius, undo and bake again.

## Geometry

AQUA welds positions across UV splits and offsets the three supporting planes at each corner inward in world units. The new mesh includes inset faces, segmented edge arcs and spherical triangular patches. Its normals blend the analytical roundover direction with triangle area and corner angle weighted normals. The bake recomputes MikkTSpace tangents. The regular mesh passes now see the rounded surface for depth, lighting and shadow casting. Decals still blend RGB without writing depth.

Use closed convex solids with three distinct planes per vertex, up to 4,000 input triangles. Extra vertices on a flat face or along an edge, open surfaces, concave forms and collapsed bevels are unsupported. UVs and vertex colours extend from source triangles, so inspect seams on textured assets. The tool does not generate custom collision shapes or replace separate LOD meshes.

## Verification

Run `build/engine/Runtime/EdgeBench.exe d3d11 Runtime/shaders build/bevel/test bevel` after building EdgeBench. The fixture checks edge incidence, vertex normal length, oversize radius rejection, mesh reload and the change in the diagonal support plane. With an 80 mm radius the midpoint recedes 33.137 mm along the 45° bisector. This is measured in mesh space converted to metres, not sampled from a depth buffer.

Each run uses the same material, lighting, camera and twelve strips throughout. The test warms up for 800 ms per pass, then measures 300 frames in sharp, rounded, rounded, sharp order. Triangle counts cover the cabinet and floor in the colour pass. The original cabinet and floor share the box mesh. Baking the cabinet separates those meshes and can add draws across passes. Counts vary with shadow coverage.
