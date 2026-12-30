# Textures

Drop any picture or model into a project. AQUA makes smaller sizes of each picture, compresses them for the graphics card (BC7, a quarter of the memory) and keeps the result. This also works for pictures with transparent parts and for pictures inside a model file.

## The folder Cache

The prepared pictures are in the folder `Cache` beside `AQUA.exe`. You can delete it at any time: AQUA makes the files again. It never becomes larger than 2 GB. Then the files that nobody used for the longest time go. AQUA also leaves 1 GB of the disk free.

It also has what AQUA made of your models, and a list of which files use others. A file that changed, moved or is damaged is read again. The files of the last program are not used after AQUA itself changed.

An export puts the prepared pictures into the game, so a player never waits for them.

Four pictures of 2048 x 2048 take 21 MB and not 85 MB. They load in 0.3 to 0.4 s the first time, and in about 0.03 s after that (i5-13400F).

## Memory

The pictures of materials together stay below a limit. When they do not fit, the picture that is the largest for what the camera sees of it gets smaller first. A larger size waits until there is room.

- The normal limit is half of the memory of the graphics card.
- To try another limit, press F4 and move **Texture memory**. The command `texture_memory 256` does the same, in MB.
- **Timeline → Memory** lists each picture with the size that is in use.

## Quality

The quality sets the largest size that the engine uses.

| Quality | Largest size | Graphics memory for textures, Forest level near a stone |
|---|---|---|
| Low | 512 | 12 MB |
| Medium | 1024 | 11 MB |
| High (normal) | 2048 | 28 MB |
| Ultra | 4096 | 100 MB |

Pictures of 512 pixels and more are compressed. Smaller ones save little, so they stay as they are.

**Rendering > True distance** makes the smaller sizes from the real light of a color and not from its stored numbers. Fine patterns then keep their brightness far away. See [Surfaces](Surfaces/README.md).

- In a game: open **Settings** and select **Graphics**. Each of its levels has a size of the textures. The game saves the choice in `Settings.txt`.
- In AQUA: press F4 and move **Texture quality**. The command `textures 0` to `textures 3` does the same. AQUA does not save this choice, and it does not change the exported game.

## Distance

Below that limit, the engine selects the size by itself. It uses the nearest object with the texture, its size on the screen, and how the texture lies on the mesh. For ground, it uses the distance to the camera. A larger size loads a little early. A smaller size loads only when it is a quarter of the current size or less, so that small steps do not cause many loads.

From 300 m above the Forest level, the textures use 5 MB and not 28 MB. A color changes by at most about two steps of 255.

Particles, screens and sprites always use the largest size. **Full textures** in the Performance panel does the same for all.

With **True distance** and **Living plants**, the smaller sizes of a leaf picture keep the area that is solid, so far crowns do not get thin.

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

## Your own picture for a size

You do not need this. The four sample textures have it: files with sizes of 64 to 4096 pixels in the folder `.sizes`, with invented detail above the original size.

1. Install Python with Pillow and numpy.
2. Run the script with a square picture of 64 to 4096 pixels, where the size is a power of two, or with a `.glb` that has such pictures in it:

```powershell
python Scripts/MakeTextureSizes.py "C:/My game/Assets/Textures/wall.png"
```

The script writes `.sizes/wall.64.png` to `.sizes/wall.4096.jpg` next to the picture. You can replace one of these files with your own picture. AQUA does not show the folder `.sizes`, as its name starts with a dot. Export and new projects copy it.

## Limits

- For a picture with files in `.sizes`: if you rename or move it, move its files too. If they are not found, the engine uses the picture itself.
- The script for `.sizes` refuses a picture with transparent parts.
- Each model file loads its own copy, also when two models have the same picture.
- On Ultra, a new size can stop the game for about 8 ms on Direct3D 11 and 20 ms on Vulkan (RTX 3050).
- A picture that compression would spoil visibly stays uncompressed. A width or height that is not a multiple of 4 becomes up to 3 pixels larger.
- A file that a mod replaces is prepared in the game at each start, not before.
- The export has the original pictures and the prepared ones, so it is larger on the disk.
