# Terrain

A terrain is a square field of heights with four painted layers. Objects collide with it, and characters walk on it.

## Make a terrain

1. Select **Tools → Terrain**.
2. Set the number of cells and the size. Click **Add terrain**.
3. Click **Make hills**. Change the seed, height or width and click it again until you like the shape.
4. Click **Paint by slope**.
5. Select **Raise**, **Lower**, **Smooth** or **Flatten**. Hold the left mouse button and move over the terrain.
6. Select a layer number and paint with it.

- Hold Shift to swap Raise and Lower. Flatten uses the height where you press the button.
- One stroke is one undo step.
- A layer has a color and an optional texture. The meters show how much ground one copy of the texture covers.
- To select and move objects, clear **Brush in the 3D view**, or show another tab in front of Terrain.
- **Make hills** replaces all heights. **Paint by slope** replaces all paint.

## Commands

| Command | Use |
|---|---|
| `terrain 128 200` | Add a terrain with 128 x 128 cells, 200 m on each side |
| `hills 3 20 60` | Make hills with seed 3, 20 m high and 60 m wide |
| `slopes` | Paint by slope |
| `sculpt raise 10 -5 8 3` | Raise at x 10, z -5, with a radius of 8 m, by 3 m |
| `sculpt flatten 0 0 12 1 4` | Flatten fully to a height of 4 m |
| `sculpt paint 0 0 12 1 2` | Paint fully with layer 2 |
| `layer 1 grass.png 4` | Set the texture of layer 1. `none` removes it |

## Limits

- A side has 32, 64, 128 or 256 cells, and 8 to 4096 m. A large field with few cells has coarse ground.
- Terrain cannot have caves or overhangs. Use a model with an exact mesh shape for these.
- Terrain cannot be dynamic or a trigger.
- The whole field is drawn with full detail at each distance.
- The heights are in the level file. A field with 256 cells adds about 1.2 MB.
- An older build of Studio cannot open a level with terrain.

## Use it in a program

```cpp
auto land = std::make_shared<engine::Terrain>(128, 200.f);
land->hills(3, 20, 60);
land->paintBySlope();
engine::Object o;
o.model = "@terrain", o.body = engine::Body::Fixed, o.terrain = land;
level.objects.push_back(o);
float y = land->height(x, z); // In the terrain's own meters.
```

To change a terrain, copy it, change the copy, and store the copy in the object. The renderer uploads only the parts that differ. `Physics` keeps the shape from when it was made.
