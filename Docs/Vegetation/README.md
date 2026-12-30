# Vegetation: trees, grass and ground that grows by rules

![Before and after](before-after.jpg)

Left: the engine and the plants from before. Right: now. The cameras, the sun and the weather are the same. [Results, costs and sources](RESULTS.md).

## Open the examples

See [Grass trials](Grass/README.md) for the playable comparison of current, geometry and hybrid grass with four or 15 types.

1. In AQUA, open `Projects/Vegetation/Vegetation.aqua-proj`.
2. Open `Levels/Woodland trail.level` or `Levels/Wetland road.level`.
3. Click **Play** and walk.

## Let grass cover the ground

1. Import the plant, for example `Assets/Models/meadow grass.glb`, and set its material.
2. Select the terrain. In the Terrain window, open **Add a plant...** and select the object.
3. Turn on **Covers the ground by rules**. AQUA then removes the copies of this plant that you planted by hand.
4. Set the rules below.
5. Click the eye of the object in the Scene panel to hide the object itself. Its plants stay.
6. In **Rendering**, turn on **Living plants**.

| Rule | Use | Command |
|---|---|---|
| **Plants** | How many grow on a square meter, 40 at most | `cover <plant> <density> [clump] [gather] [shade] [lowest] [highest] [layer 1-4]` |
| **Grows in groups**, **Size of a group** | Leaves bare places between groups | |
| **Sun or shade** | -1: only in the open. 1: only below trees | |
| **On layers** | How well it grows on each layer of the terrain. Paint a path with another layer, and the grass goes away | |
| **Heights** | For reeds: from a little below the water to a little above it | |
| **Shade of the crown** | On a tree: how far its crown reaches | `canopy <plant> <meters>` |

The plant also obeys **Steepest ground** and does not grow in trunks, in holes or in things that stand on the ground.

Hold the left mouse button to grow more, or Shift to grow less. The text **Under the brush** says why nothing grows there. **Forget the brush** removes all strokes. Commands: `grow <x> <z> <radius> <amount>` and `growth <plant> <x> <z>`.

The level contains only the rules, the seed and the strokes. The same level gives the same plants on each computer.

## Settings for plants

| Where | Setting | In old levels |
|---|---|---|
| **Rendering > Living plants**, command `lively 1` | One wind goes over the whole land. Plants keep their length when they bend, and lie for some seconds where somebody walked | Off |
| **Rendering > True distance**, command `exact 1` | With Living plants, far leaves keep the area that near ones have | Off |
| Material, **Surface effects > Thin leaf** | Light comes through leaves. Use 0.4 for needles and 0.65 for grass | 0 |
| A model with colors in its corners (glTF `COLOR_0`) | The engine multiplies them with the picture and the color of the material | They were ignored. **Such models change in old levels** |

![A walk through grass: before it, and after it](trodden.jpg)

## Make plants

`Scripts/MakePlants.py` makes all plants and textures of the example. It needs Python with numpy and Pillow. It downloads the sources once and checks them.

```powershell
python Scripts/MakePlants.py build/vegetation/plantsource Projects/Vegetation/Assets
```

To make only some of them, add their names with commas, or `textures`.

For your own models, add one of these to `extras` of the mesh in the glTF file:

| `"aqua_vegetation"` | Use |
|---|---|
| `"leaves"` | Loose leaves. Far levels keep fewer and larger leaves and do not collapse them |
| `"blades"` | Grass that uses the shaders for grass. The name of the file is then free |

## Limits

- Plants that cover the ground have no solid trunks.
- The wind always blows to -X, as in the rest of AQUA. Only its strength changes.
- 32 kinds of plants for each terrain.
- A walk stays visible only within 7.5 m of the camera.
- An older build of Studio cannot open a level with these rules.
