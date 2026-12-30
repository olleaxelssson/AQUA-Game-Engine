# Terrain

A terrain is a square field of heights with four painted layers. Objects collide with it, and characters walk on it.

## Make a terrain

1. Select **Tools → Terrain**.
2. Set the number of cells and the size. Click **Add terrain**.
3. Click **Make hills**. Change the seed, height or width and click it again until you like the shape.
4. Click **Paint by slope**.
5. Select **Raise**, **Lower**, **Smooth** or **Flatten**. Hold the left mouse button and move over the terrain.
6. Select a layer number and paint with it.

To use heights from a picture, open **From a picture**, set how high white is, and click **Choose a picture...**. Black is 0. Use a PNG with 16 bits: with 8 bits the ground has steps.

To make hills look natural, click **Let it rain**. Water cuts valleys and fills the flat ground below them. Click it again for more. The method is that of Hans Theobald Beyer (2015). To make cliffs into heaps, set **Steepest** and click **Let it slide**: soil on steeper slopes slides down.

- Hold Shift to swap Raise and Lower. Flatten uses the height where you press the button.
- One stroke is one undo step.
- A layer has a color and an optional texture. The meters show how much ground one copy of the texture covers.
- To give a layer bumps and its own roughness, click the layer, then **Bumps...** and **Roughness and shade...** below the layers. See [what is in these pictures](Surfaces/README.md).
- To make stones stick out of the grass where two layers meet, set **Meet by height** below the layers. Start with 0.5. The height is the alpha of the texture. Without alpha, bright parts are high.
- To hide that a texture repeats, click the button with the tiles in the row of the layer. Use it for grass, earth and sand. Do not use it for bricks or for stones with clear edges: they get blurry in some places.
- To select and move objects, clear **Brush in the 3D view**, or show another tab in front of Terrain.
- **Make hills** and **Make mountains** replace all heights. Mountains have sharp ridges, with lower land between them. **Paint by slope** replaces all paint.

- **Hole** opens the ground, for a cave or a cellar. Put a model with an exact mesh shape below it. Things fall through a hole, and its plants go away. **Fill** closes it. Shift swaps the two. The edge of a hole follows the cells.

## Plants

A terrain can have up to 200,000 plants: copies of a few objects that stand on the ground. They follow the heights when you change them. They do not count against the limit of 32,768 objects in a level.

1. Add an object, for example a tree. Set its material. Turn on **Impostor when far** in the Inspector if it is large.
2. Select the terrain. In the Terrain window, open **Add a plant...** and select the object. A terrain has at most 32 different plants.
3. Set the spacing, the sizes and the steepest ground.
4. To make the plants stop players and objects, set **Solid trunk** to the radius of the trunk in meters. 0: everything goes through.
5. To make the plants move in the wind, set **Sways in the wind**: how far the top moves, as a part of the height. Use 0.03 for a tree and 0.15 for a bush.
6. Hold the left mouse button and move over the terrain. Hold Shift to remove plants. Or click **Fill terrain**.
7. To hide the object itself, click its eye in the Scene panel. Its plants stay.

- The children of the object are part of the plant.
- A solid trunk is an upright cylinder, as high as the plant. It grows with the size of each plant. Branches and leaves are not solid.
- A change to the object changes all its plants.
- **Drawn to** is the distance where the plants stop. They shrink in the last 15% of it. Use a short distance for grass.
- Plants sway while the game plays. Impostors and solid trunks stand still.
- Plants that sway, and grass, bend away from the player, from characters and from things that move. The 8 nearest within 40 m count.
- For more shades of green, set **Many shades** in the material, under **Surface effects**. Start with 0.7.
- To make the foot of the plants and the ground under them darker, set **Dark roots**: about 0.2 for grass and 1.2 for a tree. Set it on each part of the plant.
- To use a picture of leaves with see-through parts, put it on the shape **Sheet** and set **Cut out** to 0.5 in the material. Two sheets that cross look full from all sides.
- To put moss on stones, set **Moss** in the material of the stone. Start with 0.5.
- If you delete the object, its plants also go away. Undo brings them back.
- To save time, clear **Cast shadow** on small plants.

### Plants that cover the ground

For grass, ferns and reeds, turn on **Covers the ground by rules**. They then grow around the camera where layer, height, slope and shade permit, and the level keeps only the rules. The brush gives more or less of them. See [Vegetation](Vegetation/README.md).

## Commands

| Command | Use |
|---|---|
| `terrain 128 200` | Add a terrain with 128 x 128 cells, 200 m on each side |
| `hills 3 20 60` | Make hills with seed 3, 20 m high and 60 m wide |
| `mountains 3 120 200` | Make mountains with seed 3, about 120 m high and 200 m wide |
| `slopes` | Paint by slope |
| `layer_maps 1 bumps.png surface.jpg` | Set the bumps of layer 1, and its roughness and shade. `none` removes one |
| `heightmap island.png 80` | Heights from a gray picture. White is 80 m high |
| `erode 100000 1` | Let 100,000 drops of rain fall, with seed 1 |
| `slump 50 35` | Let soil slide down slopes steeper than 35 degrees, in 50 passes |
| `level_ground` | Bring the ground to the height of the selected Road |
| `sculpt raise 10 -5 8 3` | Raise at x 10, z -5, with a radius of 8 m, by 3 m |
| `sculpt flatten 0 0 12 1 4` | Flatten fully to a height of 4 m |
| `sculpt paint 0 0 12 1 2` | Paint fully with layer 2 |
| `sculpt hole 0 0 5 1` | Open the ground in a circle of 5 m. `sculpt fill 0 0 5 1` closes it |
| `plants Tree 4 0.7 1.4 0.5 600 0.3 0.03` | Use the object Tree as a plant: 4 m apart, 0.7 to 1.4 times its size, on slopes to 0.5, drawn to 600 m, with a solid trunk of 0.3 m, and a sway of 0.03 |
| `plant 1 0 0 50 2 7` | Plant number 1 in a circle of 50 m, with density 2 and seed 7 |
| `unplant all 0 0 10` | Remove all plants in a circle of 10 m |
| `cover 1 6 3 0.5 -1` | Plant 1 covers the ground: 6 on a square meter, in groups of 3 m, half gathered, only in the open. Density 0: it is planted again |
| `canopy 2 5` | The crown of plant 2 shades 5 m around it |
| `grow 0 0 4 -1` | Less cover in a circle of 4 m. 1: more |
| `growth 1 0 0` | How much of plant 1 grows at a place, and why |
| `layer 1 grass.png 4` | Set the texture of layer 1. `none` removes it |
| `vary 1 1` | Hide that the texture of layer 1 repeats. `vary 1 0` shows it as it is |
| `meet 0.5` | Let the layers meet by height, 0 to 1 |

## Limits

- A side has 32, 64, 128, 256, 512, 1024 or 2048 cells, and 8 to 4096 m. A large field with few cells has coarse ground.
- Terrain cannot have caves or overhangs. Make a hole, and use a model with an exact mesh shape for these.
- Terrain cannot be dynamic or a trigger.
- Far parts of the field have fewer triangles.
- The heights are in the level file. A field with 256 cells adds about 1.2 MB, and one with 2,048 cells about 12 MB.
- An older build of Studio cannot open a level with terrain or plants.
- A solid trunk always stands straight up. **Overlays → Colliders** shows the trunks that are less than 40 m from the eye.
- An older build of Studio cannot open a level with solid plants.
- An older build of Studio cannot open a level that uses **Meet by height** or hides repeats.
- All plants of one kind move together when a script turns their object.
- The size of a plant does not change its spacing.
- 100,000 plants add about 4 MB to the level file.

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

To add plants, give the terrain a kind that names an object by its index, then plant:

```cpp
land->kinds.push_back({.object = 1, .spacing = 4});
land->plant(0, 0, 0, 100, 2, 1); // Kind 0, in a circle of 100 m, density 2, seed 1.
```

To change a terrain, copy it, change the copy, and store the copy in the object. The renderer uploads only the parts that differ. `Physics` keeps the shape from when it was made.
