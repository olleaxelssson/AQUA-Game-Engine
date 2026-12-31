# Edge decal batching

[Compare the two captures](index.html) · [Raw timings](runs.txt)

Both captures use the same twelve visible strips. The benchmark labels decal-enabled frames "After" in both versions. Compare those rows across versions. "Before" rows in the log are a separate seven-draw control without any wear.

## Reproduce

Build EdgeBench in Release at 3617827 and keep that executable and its Runtime/shaders directory together. Build EdgeBench again with this change. Run the two versions in old, new, new, old order using each version's shaders and a separate output directory. For example, run `build/engine/Runtime/EdgeBench.exe d3d11 Runtime/shaders build/batches/new`. Each invocation warms up for 800 ms per pass and samples 300 frames per pass. Compare the After.png files.

Each compatible run of edge projectors uses one instanced box draw, up to 1,024 strips or the remaining transient buffer capacity. Material, winding, sampler wrapping and flat decals break runs. Opacity, feather, breakup, repeat distance and seed can vary within a run. A single strip or insufficient buffer space uses the original draw path. Sequential submission preserves alpha ordering.

Projectors read the visible surface from depth and blend shaded RGB. The underlying geometry, depth, normals, shadow silhouette and collision stay unchanged. The two 1280 × 720 captures differ at 40 pixels, with a maximum absolute channel difference of 2/255. The instanced shader computes its reciprocal basis on the GPU.

## Studio channel packer

Choose **Tools → Channel packer**. Browse for a file per output and select its red, green, blue or alpha channel. Invert converts a gloss mask to roughness. Clear returns to an adjustable constant. The first nonempty input in RGBA order determines output size. Other maps use bilinear filtering. All constants produce a 1 × 1 image. The output is an 8-bit RGBA PNG with no mask gamma conversion.

For ORM, put occlusion in R, roughness in G and metallic in B. Use 255 in A. Assign the PNG to both Surface and Occlusion and set the material roughness and metallic factors to 1 for full map strength.
