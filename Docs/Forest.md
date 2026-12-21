# Forest performance test

Open **Forest.cmd** to start Studio and play the wind animation. Press F4 to see performance. Use F2 and enter `detail 0` for full meshes or `detail 1` for automatic detail. Stop playback to edit the level.

The scene contains 390 scaled trees, 215 extra branches, 165 stones and a flat floor. Scale a tree to resize all its children. Duplicate a Branch child, rotate it around local Y and change its scale to vary the canopy. The origin of branch.glb is the attachment point. For a new branch, set the tree as its parent and start at local position (-0.045, 1.29, 0.05).

Wind rotates the mesh around its origin. Branches inherit trunk motion and sway independently. Adjust degrees, seconds and phase in the Inspector. Individual leaves are rigid. The scene tests rendering and animation and has no collision bodies.

## Repeat the benchmark

From the repository root, run these commands in PowerShell. Use Scripts/BuildEngine.cmd if DetailTests.exe is missing and Scripts/BuildStudio.cmd to rebuild the editor.

```powershell
New-Item -ItemType Directory -Force build/forest
build/engine/Runtime/DetailTests.exe d3d11 Runtime build/forest Runtime/assets/Forest.level
```

The benchmark uses a fixed overview camera at 1280 × 720, default post-processing and 40 warm-up frames followed by 40 measured frames per mode. It saves PPM images. The first three modes use identical poses. Wind advances four 120 Hz steps per rendered frame. The CPU measurement includes simulation and matrix updates in this mode. Compare GPU time separately from editor FPS.

| Mode | Draws | Triangles in final frame | Median GPU ms |
|---|---:|---:|---:|
| Full | 2296 | 28,955,432 | 65.90 |
| Mesh LOD | 2296 | 6,626,458 | 16.86 |
| LOD and impostors | 1108 | 3,991,228 | 13.73 |
| LOD, impostors and wind | 1111 | 4,008,648 | 12.91 |

Local D3D11 run on 2026-12-22. GPU time varies between runs. The animated view changes visibility and detail selection. The result does not establish that wind improves performance.
