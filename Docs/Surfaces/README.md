# Surfaces: realistic materials, near and far, dry and wet

Two levels show six scanned materials and what the renderer does with them. [Results, pictures and costs](RESULTS.md).

## Open the examples

1. In AQUA, open `Projects/Surfaces/Surfaces.aqua-proj`.
2. Open a level from `Levels/` and click **Play**.
3. Press **E** to start or stop the rain. The ground gets wet in some seconds, and dries after the rain.

| Level | Shows |
|---|---|
| Forest path | Leaves on earth, a rock, bark and roots, a way of boards, and a shelter that stays dry |
| Wet street | Plaster, asphalt, a covered door, and a sign that the road mirrors |
| Forest path - before, Wet street - before | The same shapes, light and rain with the materials and the drawing from before |

## What you can set

| Where | Setting | Command | In old levels |
|---|---|---|---|
| **Terrain > Layers**, click a layer, then **Bumps...** and **Roughness and shade...** | Bumps, and roughness with shade | `layer_maps 1 bumps.png surface.jpg` | None |
| **Rendering > True distance** | Colors keep their light far away, leaves have no dark edges, and far bumps look rough | `exact 1` | Off |
| **Rendering > Shade in the fog** | Fog under trees and roofs gets less light. It needs **Natural light** and **Volumetric fog** | `fog_shade 1` | No effect without Natural light |
| Material, **Surface effects > Takes up water** | How the material looks in rain | | 0: one look for all materials |

Use these values for **Takes up water**: asphalt 0.1 to 0.2, rock 0.3, earth 0.45, plaster 0.65, bark 0.7, old boards 0.8.

**True distance** changes the colors of far things. If you turn it on in a level that you made before, look at the colors again.

## The pictures of a material

| File | Red, green, blue | Alpha | Use it as |
|---|---|---|---|
| `-color` | Color, sRGB | Height, only for terrain | **Color** of a material, or the picture of a layer |
| `-normal` | Bumps, OpenGL: green points up in the picture | Height, 1 is high | **Normal**, or **Bumps** of a layer |
| `-surface` | Red: shade. Green: roughness. Blue: metal, 0 here | | **Surface** and **Occlusion**, or **Roughness and shade** of a layer |

The height tells where the layers meet, where water stands, and how deep **Depth** looks. A picture with another size than those of the other layers is scaled. The maps of all layers have the size of the largest one, 2048 at most.

A normal map for DirectX has its bumps upside down in AQUA. Turn its green over: `green = 255 - green`.

## Get another material

1. Add the name of the material at Poly Haven, the meters that its picture covers and the depth of its relief to `SETS` in `Scripts/MakeSurfaces.py`.
2. Run the script. The first folder is for the sources. Put it outside of the project:

```powershell
python Scripts/MakeSurfaces.py "D:/Textures/PolyHaven"
```

3. For pictures of 2048, write `2048` after the folder.
4. In the material, set **From three sides** to the meters. On a terrain, set the meters of the layer. All pictures of one material must have the same meters.

The script checks each file against the MD5 of Poly Haven. It writes the author, page, license, files and changes to `Assets/Textures/SOURCES.json`. All six sets are CC0.

| Set | Author | Meters |
|---|---|---|
| [forest_floor](https://polyhaven.com/a/forest_floor) | eye-candy.xyz | 2.14 |
| [rock_face](https://polyhaven.com/a/rock_face) | Greg Zaal, Dario Barresi | 2.38 |
| [tree_bark_03](https://polyhaven.com/a/tree_bark_03) | Rob Tuytel | 1.00 |
| [weathered_planks](https://polyhaven.com/a/weathered_planks) | Dario Barresi, Dimitrios Savva | 2.00 |
| [asphalt_02](https://polyhaven.com/a/asphalt_02) | Rob Tuytel | 3.00 |
| [damaged_plaster](https://polyhaven.com/a/damaged_plaster) | Amal Kumar | 1.85 |

The rock is gray in place of rust. That is the only change of a color. The script also makes the models of the trunk, the roots, the boards and the rocks.

## Files

| Part | Place |
|---|---|
| Smaller sizes, and the maps of layers | `Runtime/src/pictures.cpp` |
| Ground, wetness and far bumps | `Runtime/shaders/lit.sh`: `ground()`, `lostBumps()` and the part with `soak` |
| Shade in the fog | `Runtime/shaders/cs_air.sc` |
| Tests | `smallerSizes` and `terrain` in `Runtime/tests/core.cpp`. `layerBumps`, `trueDistance`, `soaking`, `fogShade` and `exposureCut` in `Runtime/tests/gpu.cpp`. `Scripts/TestSurfaces.ps1` |
| The levels and pictures of these pages | `tools/scenes.cpp` and `tools/shots.cpp`. Compile them as `DetailTests` in `Runtime/CMakeLists.txt` |

## Limits

- The normal map in the material of a terrain never showed, as a terrain has no tangents. Use the bumps of its layers.
- The pictures of impostors still get their smaller sizes from the mean of the bytes.
- **Takes up water** does nothing on impostors and on things that are see-through.
- An older AQUA cannot open a level that uses the settings above.
