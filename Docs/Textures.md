# Texture sizes

The four sample textures have seven sizes: 64, 128, 256, 512, 1024, 2048 and 4096 pixels. They are the grass ground, the bark, the granite and the grass blades.

## Quality

The quality sets the largest size that the engine uses.

| Quality | Largest size | Graphics memory for textures, Forest level near a stone |
|---|---|---|
| Low | 512 | 11 MB |
| Medium (normal) | 1024 | 32 MB |
| High | 2048 | 32 MB |
| Ultra | 4096 | 116 MB |

Textures of 2048 and 4096 pixels are compressed when they load (BC7, a quarter of the memory). Without that, High uses 116 MB and Ultra 451 MB. Smaller ones save little, so they stay as they are.

- In a game: open **Settings** and select **Textures**. The game saves the choice in `Settings.txt`.
- In AQUA: press F4 and move **Texture quality**. The command `textures 0` to `textures 3` does the same. AQUA does not save this choice, and it does not change the exported game.

## Distance

Below that limit, the engine selects the size by itself. It uses the nearest object with the texture, its size on the screen, and how the texture lies on the mesh. For ground, it uses the distance to the camera. A larger size loads a little early. A smaller size loads only when it is a quarter of the current size or less, so that small steps do not cause many loads.

From 300 m above the Forest level, the textures use 4 MB and not 32 MB, and the picture is the same.

Particles, screens and sprites always use the largest size. **Full textures** in the Performance panel does the same for all.

## Speed

The size changes the memory, not the speed. Canopy benchmark, 10,000 trees, Direct3D 11, RTX 3050 OEM, 2026-12-23. Each number is the median FPS of three runs. The size stays the same for the whole run.

| Window | 64 | 128 | 256 | 512 | 1024 | 2048 | 4096 |
|---|---|---|---|---|---|---|---|
| 1280 x 720 | 283 | 283 | 283 | 285 | 283 | 280 | 284 |
| 1920 x 1080 | 161 | 162 | 161 | 161 | 162 | 161 | 161 |
| 2560 x 1440 | 102 | 101 | 101 | 101 | 101 | 101 | 102 |
| Texture memory, MB | 1 | 1 | 2 | 8 | 29 | 113 | 448 |

A later check at 1920 x 1080, six runs each, gave 181 FPS for both 64 and 4096. So compare numbers only when they come from the same session. The first scene (Grove) gave 224 and 228 FPS, and the ranges overlap.

Repeat one run with `Canopy.exe --d3d11 --auto-exit --size 2560 1440 --textures 4096`.

## Add sizes to your own texture

1. Install Python with Pillow and numpy.
2. Run the script with a square picture of 64 to 4096 pixels, where the size is a power of two, or with a `.glb` that has such pictures in it:

```powershell
python Scripts/MakeTextureSizes.py "C:/My game/Assets/Textures/wall.png"
```

The script writes `.sizes/wall.64.png` to `.sizes/wall.4096.jpg` next to the picture. You can replace one of these files with your own picture. AQUA does not show the folder `.sizes`, as its name starts with a dot. Export and new projects copy it.

## Limits

- Sizes larger than the original have invented detail. The script makes it from the fine grain of the picture itself.
- The script refuses a picture with transparent parts.
- If you rename or move a picture, move its files in `.sizes` too. If they are not found, the engine uses the picture itself.
- Each model file loads its own copy, also when two models have the same picture.
- On Ultra, a new size can stop the game for about 8 ms on Direct3D 11 and 20 ms on Vulkan (RTX 3050).
- Compression takes time, not in the frame but on the other processor cores. The four textures need 1.2 s on Ultra and 0.35 s on High. Until then the size before it stays on the screen.
- Only textures with sizes are compressed.
