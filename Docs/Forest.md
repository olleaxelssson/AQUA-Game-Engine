# Forest performance test

Open **Forest.aqua**. Studio starts playback with 390 trees and opens **Performance**. Press **F4** to toggle the panel.

1. Under **Vegetation**, drag the **Trees** slider from 0 to 10,000. Ctrl-click to enter an exact number.
2. Keep the camera and **LOD error** fixed. Wait for the GPU graph to settle after each change.
3. Compare the GPU time, frame time, triangles and impostors. To compare detail settings, keep the tree count fixed. Full detail can be slow at high counts.

The slider limits the number of placements before camera and distance culling. It includes the branches and shadows of each tree. The 165 stones stay in place. The first 390 placements use the original tree positions. Higher counts extend the forest across a 512 m square. Returning to a count restores the same trees. Opening the level directly shows all 10,000 placements.

The limit applies to each terrain in the current tab. It does not change the saved level or remove plants. The command `plant_limit 390` restores the launcher setting.

## Surface, campfire and stream

The level uses these values. You can change each of them in the Inspector.

- **Many shades** and **Dark roots** on the trees, the branches and the grass, and **Moss** on the stones.
- **tiles** is on for the grass ground of the terrain, so you do not see that its texture repeats.
- **Campfire**, at x -2 and z 5: seven stones, four logs, a **Fire** that does not go out, a **Lamp**, and **Sparks**, which pull a tail (`trail`). It burns while the level plays. Delete the object Campfire to measure without it.

- **Stream**, **Stream west** and **Stream east**: water with a current, in a bed of the terrain. After you move a stone in the water, select the Stream and click **Flow around things**.

Measurements from before 2026-12-26 do not have these. Together they add about 0.2 ms on the graphics card and 0.2 ms to submit, with 390 trees and with 10,000 (RTX 3050 OEM, Direct3D 11, 1280 x 720). The flames and the light of the campfire are not in these numbers.

## Texture distance

In **F4 → Level of detail**, drag **Full textures** to choose a camera radius from 0 to 200 m. Ctrl-click to enter meters. Choose **Auto textures** or 0 m to restore automatic mip selection. The setting lasts for this editor session.

Within the radius, material maps and terrain layers use their highest resolution. Filtering returns gradually to automatic over the next 25% of the radius (at least 1 m). Long distances can cause shimmer. This control does not change texture memory, mesh LOD or the resolution of baked impostors.

## Grass

The terrain uses the seamless texture `Runtime/assets/grass-ground.png`. Around the starting camera, 195 copies of `grass.glb` add curved blades. Each patch covers about 4 × 4 m. The mesh contains 2,304 blades and an embedded texture. Edit the source in `Runtime/assets/grass.blend`.

During playback, wind bends the tips while the roots stay in place. Pause stops the wind. Step advances it with the trees. The patches use mesh LOD, receive shadows and stay in place when you change the tree count. They do not follow terrain edits.

Open **Performance** with **F4** and find **Grass**. Ctrl-click any slider to enter a value.

| Control | Effect |
|---|---|
| Density | 0–100% of the blades in each patch. At 0%, the ground texture remains visible. |
| Height | 0.25–3 times the original blade height. |
| Width | 0.25–3 times the original blade width. Patch spacing stays fixed. |
| Reset grass | Restores 100% density, 1× height and 1× width. |

These settings apply to the current tab and do not change the level file. The renderer recognizes the supplied `grass.glb` mesh by its file name and blade layout of two, three or five triangles. A different layout uses ordinary mesh rendering.

## Rebuild the runtime meshes

The original Blender files retain the full geometry. From the repository root, run Blender 5.1 with the export script. The last argument is the output folder. The command replaces the four runtime GLBs.

```powershell
& "C:/Program Files/Blender Foundation/Blender 5.1/blender.exe" -b --factory-startup --python-exit-code 1 -P Scripts/OptimizeNature.py -- Runtime/assets
```

| Mesh | Source triangles | Runtime triangles |
|---|---:|---:|
| Tree | 69,708 | 27,148 |
| Branch | 4,300 | 1,640 |
| Stone | 5,120 | 1,024 |
| Grass patch | 11,520 | 4,608 |

The script retains every leaf and blade. It uses two triangles per leaf and blade, tapers the smallest twigs and reduces stone faces. Individual outlines are more angular at close range. It expects the original mesh topology and face order. Keep the four asset names and their metadata files.

## Edit the trees

Stop playback. The terrain uses 12 hidden tree templates with different heights, colors and branch layouts. Select a template to change all its copies. Duplicate a Branch child, rotate it around local Y and change its scale to vary the canopy. The origin of branch.glb is the attachment point.

Each template has its own Wind settings. Copies of the same template share the motion. Branches inherit trunk motion and sway independently. Adjust degrees, seconds and phase in the Inspector. Individual leaves are rigid. The scene tests rendering and animation and has no collision bodies.

## Repeat the benchmark

From the repository root, run these commands in PowerShell. Use Scripts/BuildEngine.cmd if DetailTests.exe is missing and Scripts/BuildStudio.cmd to rebuild the editor.

```powershell
New-Item -ItemType Directory -Force build/forest
build/engine/Runtime/DetailTests.exe d3d11 Runtime build/forest Runtime/assets/Forest.level
```

The benchmark uses a fixed overview camera at 1280 × 720, default post-processing and 40 warm-up frames followed by 40 measured frames per mode. It saves PPM images. It compares detail modes at 390 trees, changes the tree count with LOD and impostors active, then checks that the original image returns at 390. A separate wind test advances four 120 Hz steps per rendered frame.

At 390 trees, the optimized meshes reduced the full-detail frame from 30,466,588 to 11,714,976 triangles. With 1 px LOD and impostors, the count fell from 4,281,444 to 3,066,892. In one local D3D11 test, automatic filtering took 8.66 ms GPU and a 50 m texture radius took 9.83 ms. Both used the same triangle count.

### Baseline before mesh optimization

Local D3D11 results with the original meshes, LOD error 1 px and impostors enabled. Each value is the median of three runs. Wind is off for the tree count comparison.

| Trees before culling | Draws | Triangles | Median GPU ms |
|---:|---:|---:|---:|
| 0 | 38 | 330,290 | 1.20 |
| 390 | 87 | 4,281,444 | 12.38 |
| 5,000 | 92 | 4,912,470 | 21.36 |
| 10,000 | 92 | 5,877,042 | 25.88 |

The grass comparison holds 390 trees still. Each animated run advances the grass clock at 30 simulation frames per second. The GPU measurements include the entire scene.

| Grass | Grass triangles | Median GPU ms | Range across runs in ms |
|---|---:|---:|---:|
| Off | 0 | 13.66 | 12.10–14.14 |
| 50% density, moving | 161,458 | 12.05 | 11.75–12.42 |
| Full density, still | 318,960 | 12.38 | 11.29–12.60 |
| Full density, moving | 318,960 | 12.37 | 12.06–12.59 |
| Double height, moving | 318,960 | 12.64 | 11.59–13.38 |
| Double width, moving | 318,960 | 12.38 | 11.59–12.62 |

The timings overlap. Reducing density reliably reduced triangle count. The tests did not establish a GPU speedup from removing the blades. With both trees and grass moving at the default settings, median GPU time was 14.24 ms.
