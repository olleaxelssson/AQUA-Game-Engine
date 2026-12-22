# Forest performance test

Open **Forest.cmd**. Studio starts playback with 390 trees and opens **Performance**. Press **F4** to toggle the panel.

1. Under **Vegetation**, drag the **Trees** slider from 0 to 10,000. Ctrl-click to enter an exact number.
2. Keep the camera and **LOD error** fixed. Wait for the GPU graph to settle after each change.
3. Compare the GPU time, frame time, triangles and impostors. To compare detail settings, keep the tree count fixed. Full detail can be slow at high counts.

The slider limits the number of placements before camera and distance culling. It includes the branches and shadows of each tree. The 165 stones stay in place. The first 390 placements use the original tree positions. Higher counts extend the forest across a 512 m square. Returning to a count restores the same trees. Opening the level directly shows all 10,000 placements.

The limit applies to each terrain in the current tab. It does not change the saved level or remove plants. The command `plant_limit 390` restores the launcher setting.

## Grass

The terrain uses the seamless texture `Runtime/assets/grass-ground.png`. Around the starting camera, 195 copies of `grass.glb` add curved blades. Each patch covers about 4 × 4 m. The mesh contains 2,304 blades and an embedded texture. Edit the source in `Runtime/assets/grass.blend`.

Hide **Grass patches** in the hierarchy to compare the ground with and without blades. The patches use mesh LOD and receive shadows. They stay in place when you change the tree count. They do not follow terrain edits or sway in the wind.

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

Local D3D11 results with LOD error 1 px, impostors enabled and wind paused. GPU time varies with the camera and machine load.

| Trees before culling | Draws | Triangles | Median GPU ms |
|---:|---:|---:|---:|
| 0 | 38 | 330,290 | 1.27 |
| 390 | 87 | 4,281,444 | 16.90 |
| 5,000 | 92 | 4,912,470 | 30.25 |
| 10,000 | 92 | 5,877,042 | 34.63 |
