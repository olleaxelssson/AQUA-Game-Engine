# AQUA low-poly meshes

Open [AQUA-LowPoly.blend](../Runtime/assets/AQUA-LowPoly.blend) in Blender 5.1. The file contains 14 marked assets with packed textures. Use the Asset Browser with **Current File**, or select a mesh from **Basic shapes** or **Forest** in the Outliner. Hide **Display only** to remove the labels, stands, camera and lights.

![Blender render of the AQUA mesh library](LowPoly.jpg)

## Full-detail triangle counts

The table counts triangles before distance simplification, one instance of each mesh. The previous primitive counts include the zero-area triangles generated at poles and cap centers.

| Mesh | Previous | Current |
|---|---:|---:|
| Box | 12 | 12 |
| Sphere | 2,304 | 360 |
| Bean (capsule) | 2,400 | 256 |
| Cylinder | 288 | 80 |
| Cone | 192 | 40 |
| Pyramid | 6 | 6 |
| Ramp | 8 | 8 |
| Ring | 2,304 | 384 |
| Circle | 288 | 80 |
| Square | 12 | 12 |
| Tree | 27,148 | 12,188 |
| Branch | 1,640 | 714 |
| Grass patch | 4,608 | 2,304 |
| Stone | 1,024 | 306 |
| Total | 42,234 | 16,750 |

AQUA builds the ten primitives in `Runtime/src/assets.cpp` so standalone games can use them without model files. The Blender versions match their dimensions and triangle budgets. The display colors and poses are for the Blender scene. Circle and Square retain their thin, closed backs and edges.

The forest uses the four GLB files in `Runtime/assets`. The branch pivot stays at the stem. Each twig uses 12 triangles for leaves. Two broad leaves use four triangles each. Two narrow leaves use two each. A fold along the center vein changes the highlights. Each grass patch keeps 192 clumps of six bent blades. Each blade has two triangles in the order required by the wind and width controls. The stone keeps its original bounds. Expect more angular silhouettes and larger individual leaves in close views.

## Rebuild

Save any manual changes to a separate file first. These commands overwrite generated assets. Run them in PowerShell from the repository root.

```powershell
$blender = 'C:/Program Files/Blender Foundation/Blender 5.1/blender.exe'
& $blender -b --factory-startup --python-exit-code 1 -P Scripts/OptimizeNature.py -- Runtime/assets
& $blender -b --factory-startup --python-exit-code 1 -P Scripts/MakeLowPoly.py
```

The first command reads the original nature, branch and grass Blender files. The second builds the library and renders this preview. Changes to the library do not automatically update AQUA. Keep the primitive generator and its Blender counterpart in sync. Run the core and detail tests and `Scripts/TestCreate.ps1` after geometry changes.
