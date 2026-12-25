# Examples

Small levels that show one feature each. Open `Examples.aqua-proj` in AQUA, open a level from `Levels/` and click **Play**.

| Level | Shows | Try |
|---|---|---|
| Materials | Physics materials: friction and bounce shared by many objects | Change `Assets/Materials/*.physics` in the Inspector |
| Detail | Detail groups: a simpler mesh, an impostor or nothing when an object is small on the screen | Open **Detail group** and select a step to see it |
| Particles | Smoke, sparks and a fountain | Select one: it also runs while you edit |
| Joints | Configurable joints: a driven carousel, a platform on a spring, a cart that a motor pulls, a hanging arm | **Body and parent > Joints** |
| Ragdoll | Characters that go from animation to physics | The ball touches an invisible zone, and that turns channel 1 on |
| Navigation | Characters that find their way, a closed door and a jump | Step on the blue plate: the door opens, and the courier can take the short way. Select **Walkable floor** and turn on **Show the walkable floor** |
| Keys | Things that react to a key: a lever and a target | Press E at the lever: the door opens or closes. Hold the left mouse button: the target goes up. The lever makes a controller vibrate |
| Movement | Ready-made scripts: a bean that you move, a jump pad, two gates, a guard, fire that hurts, a crate that breaks, plates that fall and coins that fly to you | W, A, S and D, Shift, Space. Hit the crate with the left mouse button |
| Actions | More ready-made scripts: shooting, a turret, a guard, a barrel, a crate to carry, a belt, a ladder, a spawner, a drink that makes you fast and a score | Shoot both red targets: the bridge appears. E picks up the crate. Jump twice |
| Adventure | Enemies that hunt you, loot, levels, a shop, a workbench, a lock, water, a grapple hook, a rail, birds and a map | Shoot, press R to reload, Q to dash, hold the right mouse button to lock on, Tab for the bag |
| Playground | A car, a tank, a boat, a plane, a ship, a zipline, a swing, a glider, a boss, a chest that bites, a friend who fights, trees for wood, a mill with electricity, and building | E gets in and out, C crouches or slides, hold Space in the air to glide, Q slows the time, the right mouse button parries |
| Copies | A forest, balls and walls. The level has one of each, and the scripts make the others | The left mouse button builds a wall, R turns it |
| Crowd | Two groups that change places without walking through each other | Click **Play** and look |
| Prefabs | Three lamps from one prefab, of which two have changes of their own | Open `Lamp.prefab`, or change a lamp and use **Apply to prefab** |
| Settings | A settings menu made of components | Press Tab. Use the mouse, or the arrow keys and Enter |
| Platformer | A 2D game from the side: tiles, animated sprites, a lift, a checkpoint, coins and a gate | A and D, Space. Open **Tools > Tiles** and paint on **Ground** |
| Above | A 2D game from above: walls, crates to push, coins that open a house | W, A, S and D |
| Faces | A face that talks and one that smiles | Click **Play**, walk to the right face and hold E |
| Wave | Characters that wave while they walk | Click **Play**. The guard waves while you stand on the mat. Hold E to wave back |
| States | Characters that choose their clips with a state graph | Open **Tools > State graph** and select **Guard**, then **Play**: the state that plays has a yellow frame |
| Minds | Characters with brains: two teams fight with cover, a pack hunts a deer, and two people go from place to place | Open **Tools > Brain**, select **Wolf 1**, then **Play** |
| Rules | Rules without code: three coins open the gate to rooms from numbers. Cars that drive themselves, colored glass, a mirror, a screen with a camera, a round tower, and time that goes back | Walk to the coins. Hold Q for time. Press Tab. Open **Tools > Brain** and select **Rules** |
| Together | Two players at one screen | W, A, S and D for the one, the arrow keys or a controller for the other |
| Story | A story with dialogue, answers, two goals on the map, a gate and a number | Open **Tools > Story** and add a step, then **Play** |

`Scripts\TestFeatures.ps1` opens each level in AQUA, changes it with commands and with the mouse, exports it, and compares the game with AQUA on Direct3D 11, Vulkan and OpenGL. `-Only Joints,Settings` selects levels.
