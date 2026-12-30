# Components

A component gives an object behaviour while the scene plays. An object can have up to eight.

## Edit colliders in AQUA

1. Select a root model in the hierarchy. Open **Body and parent**. Set **Static** for a tree or **Dynamic** for a prop that can fall.
2. Select **Capsule** for the main shape of a tree. Click **Edit shape**. Set the center, rotation, radius and height to fit the trunk. Height includes both caps. Use **Restore automatic fit** to follow the model size again.
3. Click **Add collider**. Expand the new row. Select **Capsule** and adjust it to fit a branch. Both shapes move as one body. You can also search for **Box collider**, **Sphere collider** or **Capsule collider** under **Add component**.
4. Click **Add trigger**. Expand its row and increase the radius to cover the interaction area. Leave **Primary trigger** off so the trunk stays solid. Turn on **Show colliders** to see trigger volumes in pink.
5. Add **Switch** to respond to a touch. Save the level. Walk into the zone and check that the trunk blocks you.

### Use the viewport handles

Click **Edit shape** for a fitted box, sphere or capsule. For an existing shape, expand its row and click **Edit in viewport**. AQUA highlights the active shape in yellow. Use the list at the top left of the viewport to switch between overlapping shapes and triggers.

| Key | Action |
|---|---|
| W | Drag an arrow to move the center. Drag the middle handle to move across the view. |
| E | Drag a ring to rotate a box or capsule. A sphere looks the same at every angle. |
| R | Drag an axis to resize a box. For a capsule, X and Z set the radius and Y sets the total height. For a sphere, each axis sets the radius. Drag the center to scale uniformly. |
| Esc | Finish editing and return to the model. You can also click **Done**. |

Use **Local** or **World** for movement and rotation. Resize always uses the shape's local axes. Hold Ctrl to invert snapping during a drag. Ctrl+Z undoes one drag. Ctrl+Y restores it.

Each body can have one primary shape and 15 extra shapes. These use no behaviour slots. A manually edited shape uses meters relative to the object origin. Its size stays fixed when the visual model changes scale. The capsule axis is local Y before rotation. Each shape shares the body's collision layers. Terrain retains its own collision system.

An extra trigger follows the body without changing its mass or blocking raycasts. It detects the walking player and body pairs with at least one dynamic body. Each zone tracks overlap at the end of each physics step. A very fast object can cross a thin zone between steps.

In a C++ behaviour, override `void sensor(size_t slot, size_t other, bool begin)` to respond to a specific extra trigger. The slot is the row number in **Body and parent**, starting at 1. Removing a row renumbers later rows. The walking player uses `engine::player`. The default handler calls `touch(other, begin)`. A script can receive a separate solid contact while the trigger is active.

Existing levels keep automatic fitting until you edit a shape. Use an updated AQUA and Player to open levels with the new shape records.

## Make a lift with a switch

1. Add a box for the lift. In **Body and parent**, set its body to **Static**.
2. In the Inspector, click **Add component** and select **Move**. Set `y` to 3 and `channel` to 1.
3. Add a second box for the plate. Set its body to **Static**.
4. Give the plate a **Switch**. Set its `channel` to 1.
5. Select **Developer → Walk in scene** and step on the plate. The lift goes up. It comes down when you step off.

A dynamic object on the plate also holds the switch.

To use a key and not a plate, give an object **Press** in place of Switch, and turn on `stay`. Then **Play** begins at the Player start, and E near the object opens and closes. In a game, Use is E or X on the controller. Attack is the left mouse button or the right trigger. Write what the key does in `text`, such as `Open the door`. Near the object, the player then sees **E: Open the door**, with the key that the player chose. Only the nearest object shows its text. The example is the level `Keys` in `Projects/Examples`.

## Types

| Type | Use | Fields |
|---|---|---|
| Spin | Turns the object | `x` `y` `z` in degrees per second, `channel` |
| Move | Platforms, lifts, sliding doors | `x` `y` `z` in meters, `seconds` for one way, `wait` at each end, `channel` |
| Switch | Turns a channel on while something touches it | `channel`, `stay` to stay on after the first touch |
| Press | Turns a channel on when the player presses a key near the object | `key`: Use or Attack. `channel`. `near` in meters, 0: everywhere. `stay`: on until the next press. `text`: what the key does |
| Rumble | The controller vibrates when a channel goes on | `strong`: the heavy motor. `weak`: the light motor. `seconds`: it fades away in this time, 0: until the channel goes off. `near` in meters: weaker with distance, 0: the same everywhere. `channel`. In a script, call `world->rumble(strong, weak)` in each step. |
| Push | Throws dynamic objects | `x` `y` `z` in meters per second |
| Vanish | Goes away after a touch | `delay`, `back` to return after some seconds. 0: never |
| Animate | Plays a clip of an imported character | See **Animate a character** below |
| Walk | Makes an imported character stand, walk and run as fast as it moves | `stand`, `walk` and `run`: the numbers of the clips. `run` -1: none. `jump`: the clip in the air, for an Avatar. -1: none. `pace` and `sprint`: the speed in meters per second that fits the walk and the run clip. `fade`, `face`: turn to where it goes |
| Clip | Plays a clip over those of Walk or Animate, for the whole body or a part of it | `bone`: only this bone and those below it. `when`: While a channel is on, Rises, Falls or Lands. `loop`, `channel`, `fade`, `speed`. See **Animate a character** below |
| Animator | Moves, turns and scales the object, and objects below it, with keys from a file. See **Animate an object** in [Studio-tools.md](Studio-tools.md) | `anim`: the file. `loop`, `speed`, `channel` |
| Shape | Changes a shape of an imported character, such as a smile | The name of the shape. `value`: 1 is all of it. `channel` 0: always. `fade`: seconds. See **Move a face** below |
| StateGraph | Chooses the clip with a graph of states. Use it in place of Walk | The `.states` file. `face`: turn to where it goes, but not in a state that has clips for directions. See **Draw a state graph** below |
| Avatar | The player is this object, seen from behind | `distance` from the camera, `height` where the camera looks, in meters. `look`: it turns to where it goes, or always to where the player looks, as in a shooter |
| Cutscene | Plays a cutscene | `sequence`: the file. `channel` 0: when play starts. `once`: not again when the player comes back |
| Exit | Takes the player to another level | `level`, `start` for the place to arrive, `stay` |
| Remember | Keeps a channel on after it was on once, also in other levels | `channel` |
| Region | Loads another level around it while the player is near | `level`, `distance` in meters |
| Day | Moves the sun and the moon and changes the sky | `hour` at the start, `minutes` for 24 hours, `channel` that is on at night, `haze`: 2 to 10 for the colors of a real sky at each hour, 0 for those of the level, `lean`: how far to +Z the sun passes, below 0 for the south, `moon`: times the light of the night |
| Weather | Clouds, and rain or snow with a grey sky and fog | `rain`, `snow` and `clouds` from 0 to 1, `wind`: meters that the clouds move in a second, `channel`, `fade` in seconds |
| Storm | Lightning around the player. The flash lights the level, and the thunder comes later: the sound of this object, with **Same everywhere**. Make one with **Tools → Sound maker**. What it strikes is hurt, or burns when it has Fire. Use it together with Weather | `every` (0: none) in seconds, `reach` in meters, `harm`, `bright`, `channel` |
| Climate | Weather that changes by itself, from a `.weather` file: clouds, dark sky, rain, wind, fog, the height of the sea, lightning and sounds. See [Weather](Weather.md) | `pace`: times as fast, `push`: how much strong wind pushes the player, `seed`: 0 is by chance |
| Afloat | A ship at anchor. It rolls and heaves with the waves of its Water, and leans in strong wind | `roll` in degrees, `rise`: part of the height of the waves, `seconds` for one roll, `heel` in degrees |
| Fire | The object can burn: flames, light and harm. The heat goes over to others near it that have Fire. Rain puts it out under the open sky. Burned, it is black | `burning`: 1 burns as play begins. `channel`, `tell`: a channel that is on while it burns, `seconds`, `spread` in meters, `warm`: seconds until a neighbor burns, `harm`, `gone` |
| Rewind | Time goes back: all dynamic bodies and the player go the way that they came, while the key is down. After that they go on from there. Once in a level. With `all`, doors, switches, brains, health and kept numbers go back too, and stand still while the key is down. Menus, and an object that keeps the `channel` on, do not. A thing that was made goes away, and a thing that a script removed comes back | `seconds`, `speed`, `all`, `key`, `channel`, `tell` |
| Muffle | Walls make the sounds behind them quieter and dull, and a sound comes through the open door, not through the wall. One object does it for the whole level | `through`: the volume behind a wall |
| Lamp | A light that moves with the object. A Spot and a Sun shine along the blue axis of the object | `kind` (Point, Spot, Sun or Area), color, `intensity`, `range` in meters, `angle` and `soft` for a Spot, `shadows`, `channel`, `fade`: the seconds to go on or off with the channel, and `hides`: the object shows only while the channel is on. An **Area** is a bright rectangle of `wide` x `high` meters, such as a window or a screen: it makes soft light, and glossy things show its shape. `ies`: a file with the light of a real lamp, as its maker gives it. A Point and a Spot then shine with that pattern along the blue axis, and `intensity` is the strongest place. AQUA uses the first plane of the file for all sides. An object can have more than one |
| Camera | The view of the game, along the blue axis of the object. It comes before the view of the player, and after a cutscene. In a 2D level, **Camera2D** has the view | `angle` in degrees from top to bottom, `on`, and `channel`: only while this channel is on. A Camera with a channel that is on takes the view from one without. `blend`: seconds to go over from the view before. With the name of an object (or `player`) the camera follows it: `follow` selects if it looks at it, goes along, or both, and `soft` is the seconds that it stays behind. `flat`: a view without perspective, as in an isometric game: the meters from its lower to its upper edge. The color behind the level is then that of the horizon. For a true isometric view, look down 35.264 degrees and turn 45 degrees. `far`: meters that it sees, 1800 at the start. Use more for a large island. The walking player and the view in AQUA then see as far as the farthest Camera of the level, also when that Camera is off |
| Motor | Turns hinges and moves sliders | `turn` in degrees per second for a hinge, `slide` in meters per second for a slider, `force`, `channel`, `back` to run back while the channel is off |
| Spring | Pulls hinges and sliders back to the start, and makes ropes stretch | `bounces` each second, `damping`: 1 stops without swinging |
| Break | Lets go of the joints when the pull is too strong | `force` in newton. A thing that hangs still pulls with about 10 for each kilogram |
| Particles | Smoke, sparks, water | See **Make particles** below |
| Effect | An explosion, a fire and others, of many parts with a light and a sound | See [Effects.md](Effects.md) |
| JointDrive | Moves a Configurable joint to a place or keeps it at a speed | `axis` and `how`. `target` while `channel` is on, and `other` while it is off, in meters or degrees. `force`. See **Joints** in [Studio-developer.md](Studio-developer.md) |
| Cord | Draws the Rope joints of its object. A rope that is longer than the way hangs down | `width` in meters, `red`, `green`, `blue`. `bend`: **Straight**, **Swings** (a slack rope lies on what is below it, and a tight one goes straight through a corner), or **Around corners** (it pulls around Static objects with the length that the joint has. When such an object moves, such as a lift, the rope goes with its corners, and comes loose again. The object does not feel the rope. A rope goes through Dynamic objects). Around corners is for 3D levels, and Spring stops working on a rope at its first corner |
| Water | The box of the object is water with waves, foam at the shore and reflections. Dynamic bodies float in it. A player can swim in it with **WaterVolumeComponent** on the same object | `height` and `length` of the waves, `speed`, `clear`: meters that you can see into it, `foam`, `lift`: more than 1 lets things float, `drag`, `flow`: meters per second of a current that takes along things and the player, `turn`: where it goes, `rings`: how much things that fall, swim and walk in it make waves, `splash`: how many drops fly up at a hard hit. The rings turn back at walls and move what floats, up to 24 m around the player. **Flow around things** in the Inspector draws a flow map: the current then goes around the ground and the things that stand in the water. You can also choose a PNG of your own: red is the way along the x of the object, green along its z, 128 is still, and the top of the picture is at +z |
| Decal | Puts the material of the object on what is behind it, such as a stain or a sign. The object is the box that it reaches. It goes along the blue axis | `opacity` |
| Road | A road through the children of the object, in their order. It lies on the terrain. **Level the ground** in the Inspector brings the terrain to the height of the road. With a Static body the road is solid, which a bridge needs | `width`, `loop`. `bridges`: the road goes straight over a valley, with sides and a deck, and **Level the ground** leaves the valley as it is |
| River | A river through the children of the object, in their order. It flows from the first to the last and takes things and swimmers along. **Dig the bed** in the Inspector brings the terrain below the water | `width`, `depth`, `speed`, `clear`, `foam`, `lift`, `drag` |
| Cut | A door or a window: takes the shape of each child whose name begins with **Hole** out of this object, in the picture and in the physics. **Add a hole** in the Inspector makes a door. Move it and change its size as any object | The text is another name in place of **Hole** |
| Blend | Melts the shapes inside this object into one, for rocks, caves, snow or a statue. Boxes, cylinders and balls count as they are, and other shapes as a ball of their size. A shape whose name begins with **Hole** takes away. The material is that of this object. With a Static body it is solid | `smooth`: meters over which they flow into each other, `rough` and `size`: bumps as on rock, `detail`, `tile` |
| Stairs | Stairs in the box of the object. They go up along the blue axis, or wind around the middle. With a Static body one can walk on them | `step`: meters, `turn`: degrees, `full`: down to the ground, `rail`, `tile` |
| Lathe | A round shape in the box of the object, turned around the green axis: a vase, a column, a bowl, a barrel, a bottle, or your own. With a Static body it is solid, and a bowl is hollow | `kind`. `sides`: around it. `smooth`. `tile`. `turn`: degrees around, 180 for half a column. The text is the outline from below: pairs of how far out and how high, both 0 to 1, such as `0 0, 1 0, .5 .5, 1 1` |
| Building | Floors, windows and a door in the box of the object. The front looks against the blue axis. **Add roof, glass and floors** in the Inspector makes objects inside it for them, each with its own material. With a Static body one can walk in and climb the stairs | `floor`: meters from floor to floor, `window`: meters from window to window, `wall`, `pitch` of the roof, `door`, `stairs`, `rail`: how high a railing is beside the stairs and around a flat roof, `corner_x` and `corner_z`: the parts of the width and the depth that are missing at one corner, so that the plan is an L, `round`: a tower with a cone or a flat roof, `tile`, `part` |
| HandShape | The shape that you made with the mouse in place of the model. See **Shape an object by hand** in [Studio-tools.md](Studio-tools.md) | `part` 0: the shape itself. Other numbers: the faces of that material, on an object inside it. `tile`: meters of the picture |
| Rooms | A dungeon in the box of the object: rooms with corridors, other ones for each `seed`. One can reach each room. **Add floor and ceiling** in the Inspector makes objects inside it for them. With a Static body one can walk in | `seed`, `rooms`, `smallest`, `largest`, `corridor`: in squares, `door`, `loops`: ways around, `square`: meters, `tile`, `part` |
| Monitor | The front of the object shows what a camera sees, or is a mirror. Write the name of the object that looks | `kind`, `pixels`, `reach`, `channel` |
| Driver | A Vehicle follows a Road by itself. It is slower in bends and stops behind what is in its way. Where two ways cross, the first one to come goes first. Write the name of the Road | `overtake`: meters to the left when it passes a slower one on a straight and free road, 0 for never, `speed`, `side`, `loop`, `stops`, `channel` |
| SecondPlayer | A second player at the same screen. See **Let two to four people play** below | `split`, `distance`, `height`, `damage`, `reach` |
| SoundGroup | The sounds of this object and of those below it get quieter or duller together, also while a channel is on | `volume`, `dull`, `channel`, `seconds` |
| Glass | Light goes through the object, in its color. A rough one is frosted. It bends what is behind it. The light of the sun gets its color, so a red pane makes a red place on the floor. A window with a picture throws that picture on the floor. Lamps with shadows do the same. Glass shows other glass behind it, up to four panes deep | `clear`, `bend` |
| Mist | Mist or smoke in the box of the object, in the color of its material. Lamps and the sun shine into it. The box does not show | `thick`: .05 for a hazy hall, .5 to see hardly anything. `uneven`, `drift` |
| PhotoMode | The menu of the exported game gets **Photo mode**: a free camera while the game stands still. Once in a 3D level. See [Export.md](Export.md) | `distance`: meters that the camera can go away |
| Row | A fence, a rail or a row of posts along a line through the children of the object. The model and the scale of the object are one piece. With a Static body it is solid | `spacing` in meters, `pieces`: posts with this space between them, or panels that go from one place to the next, `loop`, `ground`: the pieces stand on the terrain |
| RoomLight | Light that bounces from wall to wall in the box of the object. Daylight comes in only through openings, and smooth things show the room and not the sky. Make the box as large as the room inside. The box does not show. The 4 nearest are in the picture. It follows doors and lamps after a moment. Light goes on from wall to wall until it hardly changes, so bright walls make a bright room | `spacing`: meters between the points that hold the light, `strength`, `reflections`, and `outdoors`: the box goes along with the camera, for streets and valleys. The size of the object is then how far the light reaches. Use about 90 x 30 x 90 with a spacing of 4. Plants of a terrain hold back a part of the light. For a whole level, **Natural light** in **Rendering** does this without an object |
| Scatter | Places copies of objects by rules, on any ground, see [below](#place-things-by-rules) | Which objects, and the rules |
| Echo | A room, a cave or a church sounds like one while the player is in the box of the object. The box does not show. The smallest box counts. Sounds with **Same everywhere** have no echo | `seconds` until the echo is gone: .4 for a living room, 2 for a hall, 6 for a cathedral. `strength` |
| Shatter | The object breaks into pieces that fall and roll. The object needs a body. A hit, damage (when it has no Health) or a channel breaks it. A model that is not convex breaks as if it was filled | `pieces`, `hit`: meters per second that a hit needs, `again`: how many times a piece breaks into four when it hits something as fast as `hit`, `channel`, `hollow`: meters that the walls of a pot or a barrel are thick, 0 for full, `burst`, `seconds` until the pieces go away |
| Cloth | A sheet that hangs, folds and lies over bodies. Use the shape **Square** for the object | `hangs`: the top side, the left side as a flag, or the top corners. `wind`, `turn`, `weight`, `stiff`, `detail` |
| Vehicle | Wheels with springs, a motor and gears. The object is a Dynamic body, and the objects below it without a body, with the name **Wheel**, are the wheels. Its text can give another name. **MountRiderComponent** on the same object lets the player drive. It keeps the numbers `speed` (km/h) and `gear` | `speed`, `torque`, `brake`, `steer`, `grip`, `spring`, `travel`, `radius`, `drives`: back, front or all, `channel`, `downforce`: how hard the air presses it on the road in fast bends, `drag`: how hard the air holds it back at 100 km/h, `slipstream`: how much of that is gone right behind another vehicle. The number `slipstream` says how much shelter there is |
| ExtraSound | One more sound of the object, beside its own. Add it again for more | The file, `start`, `loop`, `channel`, `volume`, `reach`, `vary`, `box` |
| SoundBus | Sets one channel of the mixer. **Tools > Mixer** makes these | `bus`, `volume`, `dull`, `echo`, `tail`, `most`, `channel`, `seconds` |
| Music | Music in layers that keep the same beat | `tempo`, `bar`, `channel` |
| MusicLayer | One file of the Music on the same object. It can have many | The file, `plays`, `channel`, `volume`, `change`, `seconds`, and the name of a kept number |
| Speech | While a sound of this object plays, the music is quieter. Music is a sound with **Loop** and **Same everywhere** | `music`: how much is left, `seconds` |
| Doppler | Sounds that come nearer are higher, such as a car that passes. Once in a level | `strength`: 1 is as in air |
| BoneLimit | Another limit for one bone of a Ragdoll. Use one for each bone | The bone, `bend` and `twist` in degrees |
| FootPlant | The feet of an imported character stand on stairs and slopes. It finds the bones with **foot** in their name | `reach`: meters up and down |
| HeadLook | The head of an imported character looks at the player. On the character of the player it looks where the player looks | The bone, or the first with **head** in its name. `distance`, `angle`, `speed` |
| RootMotion | A clip that goes forward moves the object, so the feet do not slide. With an **Avatar** it moves the player. An object without an Avatar goes through walls | The bone, or the first one that a clip moves. Try the clip `stride` (number 3) of `Runtime/assets/walker.glb` |
| HandReach | A hand goes to an object, such as a door handle or a cup | The name of the object, and after a comma the bone if it has another name than **hand** with its side. `hand`, `distance`, `channel`, `fade` |
| SpringBone | Hair, a tail or a cape swings after the moves of the character | The first bone, or more with commas. The bones below it swing too. `stiffness`, `drag`, `gravity`, `body`: it goes around the body and not through it, `limit`: the most degrees that a bone turns away |
| Lips | The mouth opens with the sounds of this object | The shape of the open mouth. Without it, one with **open** or **mouth** in its name. `strength`, `smooth` |
| BoneFollow | Follows a bone of the character that it is below, such as a sword in a hand or a Lamp on a helmet | The bone. Make the object a child of the character, and put it in its place while the character stands in its rest pose |
| Portrait | The picture of a person who speaks in a Story | A square picture file. Put it on the object that a **Say** or **Choose** step names |
| Ragdoll | An imported character falls with loose limbs | See **Let a character fall** below |
| Navigation, Agent, Obstacle, Link, Leaps | Characters find their way around walls and closed doors, over gaps and onto ledges | See **Let a character find its way** below |
| Team, Senses, Brain, Spot, Zone | Characters that see, remember, decide and work together | See **Give a character a brain** below |
| Canvas, Image, Text, Button, Slider, Toggle, Entry | Menus and scores over the picture. A Canvas can have a font of its own | See **Make a menu** below |
| Story | Dialogue, answers, goals on the map, and what they change | See **Write a story** below |
| Language | The words of the game in other languages | See **Translate a game** below |

- A channel is a number that connects components. With channel 0, Spin and Move always run.
- Spin and Move need an object that is not Dynamic. Switch, Push, Vanish and Exit need a body or a trigger.
- Motor, Spring and Break need a joint on the same object. They act on all joints that the object has. See **Joints** in [Studio-developer.md](Studio-developer.md).
- Use a Motor or a Spring on one object, not both. After a Break, the two bodies still pass through each other.
- A lift that goes fast and stops suddenly throws what stands on it.
- Move and Spin also work on groups. The children follow.
- An exact mesh shape that a component moves carries what stands on it. Terrain does not.
- A time trial runs components too, also on the ball, the cores and the fences. A component that sends the player back ends the run.
- An older build of Studio cannot open a level with components.

## Place things by rules

A **Scatter** places copies of some objects on whatever is below its box: terrain, floors, roofs and rocks.

1. Make the originals, for example a tree and a stone. Put them away from the scene, for example far below the ground. Set `floor` to the height that they stand on.
2. Add an empty object and give it the component **Scatter**.
3. Write the names of the originals, one on each line. `Tree x3` comes three times as often as `Stone`.
4. Set the box (`wide`, `high`, `deep`), and how many for 100 square meters (`density`).
5. Click **Place things**. The command `scatter` does the same.

- Other rules: `apart`, `slope`, `lowest` and `highest`, sizes from `small` to `large`, `turn`, `lean`, `sink`, and `clumps` for groups.
- The same `seed` gives the same places. Another number gives others.
- A Scatter with the kind **Keeps this place free** has no copies in its box. Use it for paths and houses.
- **Place things** first takes away all copies of the last time. Do not put your own objects in a Scatter: they go too.
- Copies with a body are beside the Scatter in the list, with its name in front. If you give the Scatter another name, delete those old copies yourself.

## Go to another level

1. In the second level, add an object with the name `Player start`. Turn it to set the direction (its +Z side). Save the level.
2. In the first level, add a box for the gate. Set its body to **Trigger**.
3. Add an **Exit**. Set `level` to the second level.
4. Save the scene. Select **Developer → Walk in scene** and walk into the gate. AQUA shows the second level. **Stop** brings back your scene.

- For more than one entrance, name the objects `Player start 2`, `Player start 3` and so on. Set `start` of the Exit to that number.
- A level starts anew each time the player enters it. To keep a level as it is, set `stay` to 1 on each **Exit** that leaves it. When the player comes back, objects are where they were, what vanished stays away, and scripts go on. Without `stay`, add **Remember** to keep a door open or a switch on: give it the channel of the Switch, in each level that uses the channel.
- A script can keep any number for the next level: `world->keep("coins", 5)` and `world->kept("coins")`. `world->leave(file, start)` goes to a level.
- An exported game saves these values with the player's progress, see [Export.md](Export.md). AQUA forgets them at **Stop**.

## See the player from behind

1. Import a character with bones. AQUA makes one object with the parts below it.
2. Select the object at the top. In **Body and parent**, set its body to **None**. It must have no parent.
3. Remove **Animate**. Add **Avatar** and **Walk**.
4. In Walk, set the numbers of the clips. `jump` plays while the player is in the air.
5. Select **Developer → Walk in scene**. An exported game does the same.

- The camera goes closer when something with a body is behind the player.
- Without an Avatar, the player sees through the eyes of the character that nobody sees.
- Set the parts of the character to no body too. Else they push the player away.

## Play a cutscene in the game

1. Make a cutscene, see [Studio-developer.md](Studio-developer.md). Save it in the project's folder.
2. Click **Group** and add a **Cutscene** to the group. Set `sequence` to the file.
3. To start it later, set `channel` to the channel of a **Switch**, for example on a trigger in a doorway.
4. Give the actors the names of objects. They play along during the cutscene. An actor must not be Dynamic and must have no parent.
5. To make something happen, add an event with a number from 1 to 64 as its name. It turns on the channel with that number. The channel stays on.

- The player stands still during the cutscene. The Jump key goes to the end. All events happen then too.
- Places in the file are places in the scene, also when the Cutscene is in a region.
- An object with an Avatar can be an actor. After the cutscene it is back with the player, who did not move.
- A saved game goes on in the middle of a cutscene. **New game** shows it again.

## Make a large world from regions

A level can have 32,768 objects. A large world is one level that loads others around the player.

1. Make a level for each part of the world. Build each part around the point 0, 0, 0. Save them.
2. Make the world level. Set its sun, sky and lights. Add the `Player start`.
3. For each part, click **Group** and move the group to the place of the part. Add a **Region** and set `level`.
4. Set `distance`. It must be more than half the size of the part plus the distance that the player can see.
5. Set `far` to show the part in low poly, up to that distance in meters, while it is not loaded. 0 shows nothing.
6. Save. Select **Developer → Walk in scene**. **Export game...** includes all the regions.

- To see what each region loads while you edit, select **Overlays → Regions**: boxes around the objects of its level, at most 500, and a circle at its `distance`.
- A region goes when the player is 1.25 times the distance away. When it comes back, objects are where they were, and what vanished or was switched on stays so. An exported game saves this too. When the player goes to another level, it forgets it, unless `stay` of that **Exit** is 1.
- While a region is away, its switches keep their channels on. Objects of the world level that stand in it wait.
- An object belongs to its region. If the player pushes it into the next region, it still goes with its own.
- Regions do not use their own lights, sky, turn or size, and cannot have regions of their own.
- All loaded parts together can have 32,768 objects. If a part does not fit or its file is missing, the console says so.
- A script remembers the variables that its `inspect` names, see [Name the variables of a script](#name-the-variables-of-a-script). Exported games use the same for their saved progress, in all levels. A script without them begins anew.

## Make a day, a night and rain

1. Click **Group** and add a **Day** to the group. Set `minutes` to the length of 24 hours and `channel` to 7.
2. In the Inspector, open **Lighting**. Click **+ Light** and move the light to a street lamp.
3. Select **Shadows**. Set the channel of the light to 7. Now it is on from 18 to 6 o'clock.
4. If the lamp has a model around the light, clear **Cast shadow** on that model.
5. For a sound of the night, set the sound of an object to start with channel 7, and select loop.
6. Add a **Weather** to the group. With `channel` 0 it always rains. For clouds without rain, set `rain` to 0 and `clouds` to 0.3.
7. Select **Developer → Walk in scene**. **Stop** brings back your own sun and sky.

- The sun rises at +X and goes down at -X. The sky, sun color and strength that you set are those of the day.
- With Day, the sky comes from the sky colors, not from an environment image.
- A Point light needs 6 shadow maps and a Spot light 1. There are 16, and rain or snow uses one. The nearest lights in view get them.
- A Directional light in the list has no shadows; only the sun has.
- Rain stops at objects that cast shadows, up to 20 m from the camera. It has no sound. Add the sound yourself.
- Rain makes what lies open wet: darker, smoother, and with pools on flat ground. Full rain does this in 10 seconds, and it dries in 60. Below a roof it stays dry. With reflections on in the look (`mirrors`), wet ground shows what is around it. Farther than 20 m from the camera, all is wet.
- Snow lies on what faces up, first in patches and after 60 seconds of full snow as a whole cover. It melts in 120 seconds, or in 30 when it rains. A level that begins with snow begins white. The rules for roofs are those of the rain. Objects that move get snow too.
- Clouds move with the `wind` of the Weather, .6 m per second if you do not change it. With 5, one sees them move. They hide the sun, the moon and the stars. They throw soft shadows that move over the ground: where the ground is dark, a cloud covers the sun. They have a bottom, sides and a top, from 160 to 250 m: bright at the edges to the sun, grey below. **Clouds** in the graphics settings changes that: **Flat** is a thin layer, as before, and **With depth, fine** is sharper but needs a fast graphics card. Mirrors and monitors show the flat ones. They do not show in reflections, and they do not make smoke and pictures darker.
- The player leaves footprints in the snow that lies. Dynamic objects and objects that components move leave marks where they touch the ground. New snow fills the marks. They are gone farther than 32 m from the player, and after a save.
- A soft layer of terrain, such as mud, keeps the same marks without snow. Water stands in them in rain, and full rain washes them flat in five minutes. See **Soft ground** in [Studio.md](Studio.md).
- For a mark of your own, such as the wheel of a car or a character without a body, call `world->track(from, to, radius)` in a script. The points are on the ground.
- Each level begins at its own `hour`.
- To see the start `hour` and the rain while you edit, select **Developer → Overlays → Time and weather**. Lamps with a channel stay on in this view. The command `air 1` does the same.

## Components in the Inspector

- **Add component** opens a list with search. Press Enter to take the first match. **Rigid body**, **Static collider** and **Trigger** set the body of the object.
- If more objects are selected, a component goes to each object that can have it. The physics entries change one object.
- The **...** button on a component has Reset, Copy, Paste, Move up, Move down, Edit script and Remove.

## Use a ready-made script

1. Select **Tools → Scripts**.
2. Drag a script to an object in the 3D view or in the hierarchy. Or double-click it to add it to the selection.
3. Change its fields in the Inspector. Point at a field to read what it does.
4. Click **Play**.

| Script | Use | Fields |
|---|---|---|
| CharacterMovementComponent | You move the object, and the camera follows it | `speed`, `run`, `jump`, `gravity`, `distance`, `height` |
| JumpPadComponent | Throws up the player and dynamic objects | `height` |
| TeleportComponent | Takes the player to the object with the name in `text` | `text` |
| PatrolComponent | Goes to all objects with the name in `text`, one after the other | `text`, `speed`, `wait`, `turn` |
| HealthComponent | The health of the player. At 0 the player goes back to the last Checkpoint | `most`, `heals` |
| DamageDealerComponent | Takes health from the player who touches it. An amount below 0 heals | `amount`, `every` |
| DestructibleComponent | Breaks after some hits with the left mouse button | `hits`, `reach`, `channel` |
| FallingPlatformComponent | Falls after the player stands on it, and comes back | `delay`, `away` |
| MagnetComponent | Flies to the player who is near. Use it together with CollectibleComponent | `reach`, `speed` |
| EnemyAIComponent | Walks around, sees the player, chases, attacks, searches and goes home. Uses Navigation when the level has it | `walk`, `run`, `sees`, `angle`, `radius`, `reach`, `damage`, `every`, `channel`, `leash`, `marks`, `text`: the clip of its attack |
| MeleeComboComponent | The player hits what is near and ahead. Every third hit counts twice | `damage`, `reach`, `angle`, `every`, `behind`, `combo` |
| LockOnCameraComponent | The right mouse button holds the view on an enemy | `reach`, `speed` |
| CameraZoomComponent | The view comes nearer with the right mouse button | `times`, `seconds` |
| WalkAlongCameraComponent | The player goes along the view of the **Camera** component, and the mouse does not turn: for a fixed camera, or one from above that follows the player | |
| ClickToWalkComponent | The player walks to the place on the ground that you click, around what is in the way, and after the pointer while the button stays down. A click on an object with **HighlightComponent** goes there and presses Use for it. The Q key, or LB on a controller, goes to the next such object within 12 m. The mouse pointer shows. The keys also walk, and stop it. For a **Camera** that is fixed or from above. The level needs **Navigation** | |
| SurveyComponent | The player holds up an old drawing with R, and marks where the place is different. A click within `reach` marks a place, and E marks the one beside the player. A click that is farther away walks there. See **An old drawing** below | the `.txt` file, `reach` |
| NotebookComponent | A book on the screen with people, places, papers and entries. Tab opens it, or a channel. The player reads papers, compares two, marks those that do not belong, and finds places on them. See **A notebook with papers** below | the `.book` file, `channel`, `during` |
| StatusEffectComponent | Poison, fire, ice or healing that stays for some time | `seconds`, `damage`, `speed`, `text` |
| KnockbackComponent | Hits push this object, or the player, away | `push`, `up`, `seconds` |
| HitFlashComponent | Lights up when something hurts it | `red`, `green`, `blue`, `seconds` |
| DamageNumberComponent | Shows the number of each hit in the level | `player` |
| LootDropComponent | Drops the objects with the name in `text` when it goes away: loot or pieces | `text`, `count`, `chance`, `speed`, `copies` |
| LifetimeComponent | Goes away after some time | `seconds` |
| PickupComponent | The player takes it and keeps the number with the name in `text` | `text`, `amount`, `most`, `reach` |
| InventoryComponent | The list of what the player carries. Tab opens it | `text`, `open` |
| TradeComponent | A shop, a workbench, a skill or a lock: `wood 2, stone 1 = axe 1` | `text`, `reach`, `times`, `channel` |
| ExperienceComponent | Levels from the number `xp`. Shows with `{xp}`, `{next}`, `{level}` and `{points}` | `first`, `grow`, `points`, `channel` |
| DashComponent | A quick jump to the side with Q. Nothing hurts the player during it | `speed`, `seconds`, `again`, `safe` |
| ClimbingComponent | The player climbs onto edges | `high` |
| WallRunComponent | The player runs along walls, and jumps off them | `seconds`, `height` |
| JumpAssistComponent | A jump a little too late or too early still works | `late`, `early` |
| GrappleComponent | A hook that pulls the player to it | `reach`, `speed` |
| WaterVolumeComponent | Things float in this trigger, and the player swims | `lift`, `speed` |
| GravityZoneComponent | Other gravity in this trigger | `times` |
| HoverComponent | A dynamic object floats over the ground | `height`, `force`, `channel` |
| SplineFollowerComponent | Moves along a smooth curve through the objects with the name in `text` | `text`, `speed`, `loop`, `turn`, `ahead`, `channel` |
| FleeComponent | Runs away from the player | `speed`, `sees` |
| FlockingComponent | Flies in a group: birds, fish and insects | `speed`, `sees`, `radius` |
| OpenForPlayerComponent | For a camera outside a building: the player is never lost behind this object. The shadow and the body stay, and clicks go through | Empty `text`: a `hole` around the player where the object is in front of the body. `text`: names of box objects, such as `Room 1, Stairs`. While the player is in one of the boxes, the object and all in it go away in `seconds` |
| HighlightComponent | Shines while the player looks at it. With **ClickToWalkComponent**: while the pointer is on it, and it shows `text` as its name | `text`, `reach`, `looks`, `glow`, `red`, `green`, `blue`. `wide` and `high`: the box for the pointer when the object has no body |
| TintComponent | Changes its color while a channel is on | `red`, `green`, `blue`, `part`, `glow`, `seconds`, `channel` |
| SurfaceNumberComponent | Changes a **Changing number** of the object's own surface | `number`, `from`, `to`, `seconds`, `back`, `channel` |
| WorldMarkerComponent | Words over an object, also through walls | `text`, `reach`, `over`, `meters`, `channel` |
| MinimapComponent | A small map. `text`: the names of the objects to show | `text`, `reach`, `turns` |
| FootstepAudioComponent | Plays its sound at each step of the player. For grounds that sound different, make one object for each ground, and an invisible box over each ground | `step`, and `text`: names of boxes. It plays only while the player is in one of them |
| MusicManagerComponent | Its music comes and goes softly with a channel | `channel`, `other`, `seconds` |
| CrouchComponent | The player gets low with C, and slides when that key goes down while running | `height`, `speed`, `slide`, `seconds`, `stays` |
| GlidingComponent | The player glides while the jump key is down in the air. Looking down goes faster | `fall`, `speed` |
| ZiplineComponent | A cable to the object with the name in the text. The player slides along it with E, and jumps off | `text`, `speed`, `reach` |
| ClimbLineComponent | A place to climb: with E, the player goes to the object with the name in the text, up or down a wall or over a gap. Objects with CompanionFollowComponent come after. With a price that is paid once, and what it gives: pitons 1 = Ledge, or pitons 1 = tally 1, Ledge | `text`, `speed`, `reach`, `line`, `during`, `done` |
| TetherSwingComponent | The player swings on a rope from this object. E takes it, and E or a jump lets go | `reach` |
| TeleportBlinkComponent | The player is somewhere else at once with Q, but not behind a wall | `reach`, `again` |
| JetpackComponent | Press the jump key again in the air and hold it: the player flies up. {jet} shows what is left, 0 to 100 | `power`, `seconds`, `back` |
| FallDamageComponent | A long fall hurts the player. Gliding, swimming and a jetpack are safe. Use it together with HealthComponent | `safe`, `damage` |
| IceFrictionComponent | The player slides on this object, or in this trigger | `grip` |
| MountRiderComponent | The player gets into this object with E: a car, a boat, a horse. Text: the words, such as Drive. Add WheeledVehicleComponent, BoatHullComponent, AircraftControlComponent or SpaceshipComponent to move it | `text`, `up`, `ahead`, `distance`, `reach`, `turns`, `channel` |
| WheeledVehicleComponent | A dynamic object drives on four springs, with W, A, S and D. Add MountRiderComponent. Space slides, Q goes faster. {speed} shows km/h. Its front is its blue axis. Text: the name of its wheels, objects inside it: the front ones turn | `text`, `speed`, `power`, `grip`, `steer`, `height`, `boost`, `tracks`, `channel` |
| BoatHullComponent | A dynamic object that drives in the trigger of a WaterVolumeComponent, with W, A, S and D. Add MountRiderComponent. Its front is its blue axis | `speed`, `power`, `turn`, `channel` |
| AircraftControlComponent | A dynamic object flies where the player looks. W and S change the gas, A and D roll. Add MountRiderComponent, with Turns off. {speed}, {height} and {gas} show how it flies. Its front is its blue axis | `speed`, `power`, `turn`, `stall`, `channel` |
| SpaceshipComponent | A dynamic object without weight: a spaceship, a drone or a helicopter. It turns to where the player looks. W, A, S and D move it, Space goes up, C goes down, Q goes faster. Add MountRiderComponent, with Turns off | `speed`, `power`, `turn`, `boost`, `channel`, `floats` |
| FuelConsumptionComponent | What the motor of this object uses while the player drives it. Give WheeledVehicleComponent, BoatHullComponent, AircraftControlComponent or SpaceshipComponent the same channel. Text: the name of the number, such as fuel. A PickupComponent with that name fills it | `text`, `most`, `seconds`, `channel` |
| TurretAimingComponent | Turns its blue axis to a target. For a gun, add WeaponComponent with Channel and the same channel. Inside a WheeledVehicleComponent it is the gun of a tank | `text`, `who`, `turn`, `sees`, `lead`, `channel` |
| ParryDeflectComponent | Press the right mouse button just before a hit: it does nothing, and the one who hit is hurt and stands still. Use it with HealthComponent | `window`, `reach`, `damage`, `stun`, `again` |
| StaggerPoiseComponent | Enough hits in a short time stop this object for some seconds: its other scripts stand still. For enemies with HealthComponent | `poise`, `seconds`, `back` |
| TimeDilationComponent | The whole game runs slowly for some seconds, while a channel is on or a key is down | `when`, `times`, `seconds`, `again`, `channel` |
| StealthVisibilityComponent | Enemies see the player from less far when the player stands still or crouches, and hear running steps. {seen} shows it, 0 to 100 | `still`, `low`, `steps`, `cloak`, `channel` |
| NoiseEmitterComponent | Enemies come to look when this dynamic object hits something, or when a channel goes on: a stone to throw, or an alarm | `reach`, `channel` |
| LaserBeamComponent | A beam along the blue axis. It hurts what it hits, and turns a channel on while the player or a dynamic object is in it | `reach`, `damage`, `channel`, `alarm`, `red`, `green`, `blue` |
| TrapTriggerComponent | Waits until somebody is near, blinks, and turns a channel on. Give ExplosionComponent the same channel | `delay`, `reach`, `seconds`, `all`, `channel` |
| AuraComponent | Hurts or heals everything with HealthComponent around it: a campfire, a poison cloud, a healer | `who`, `reach`, `damage`, `every`, `channel` |
| ChainLightningComponent | Each hit on something with HealthComponent jumps on to others near it. One object in the level is enough, and a second one stops with a message | `jumps`, `reach`, `part` |
| NeedsComponent | A number that gets less, such as food, water or air under water. At 0 it hurts. Text: its name. A PickupComponent with that name gives more | `text`, `most`, `seconds`, `back`, `damage`, `channel` |
| BossPhaseComponent | A big bar with the name in the text, and channels that go on as its health falls: new weapons, doors, music. Its HealthComponent is for This object | `text`, `reach`, `fight`, `first`, `channel_1`, `second`, `channel_2` |
| MimicDisguiseComponent | Looks like a thing until the player is near or hits it. Then its other scripts begin, such as EnemyAIComponent | `reach`, `channel` |
| DirectorAIDifficultyComponent | Makes a fight and a rest take turns. When the player is hurt, the fight ends sooner and the rest is longer. Give SpawnerComponent the same channel | `calm`, `fight`, `low`, `channel` |
| CompanionFollowComponent | Walks with the player and fights the objects with the names in the text, such as Enemy. They need HealthComponent. When it was hidden and shows again, or is more than 40 m away, it comes in beside the player. In a level with a Navigation it also comes to other floors | `text`, `speed`, `stop`, `sees`, `reach`, `damage`, `every` |
| DialogueBarkComponent | Says one of its lines over its head when the player is near. Text: Hello! \| Nice day \| Watch out | `text`, `reach`, `every`, `seconds`, `channel` |
| DayScheduleComponent | Walks to other places by the time of the Day. Text: 8 Shop, 18 Inn, 22 Home. These are hours and names of objects | `text`, `speed` |
| FormationSlotComponent | Objects with this keep their places around a leader. Text: the name of the leader. Without text it is the player | `text`, `shape`, `gap`, `speed` |
| GridPlacementComponent | The player builds with the hidden objects that have the name in the text, on a grid. The left mouse button places one where nothing solid is, and R turns it. Text: Wall, or with a price: wood 2 = Wall | `text`, `grid`, `reach`, `channel`, `copies` |
| ResourceNodeComponent | A tree or a rock: each hit of MeleeComboComponent or WeaponComponent gives some of what the text says, such as wood, until it is empty | `text`, `amount`, `holds`, `back` |
| ProductionQueueComponent | Makes something again and again by itself. Text: wood 2 = plank 1. For taxes or a well: = coins 5 | `text`, `every`, `most`, `channel`, `bar` |
| PowerGridComponent | Objects with this near each other are one net. The channel is on while the net makes as much as it uses | `makes`, `reach`, `channel` |
| CropGrowthComponent | A plant that grows in five steps. The player harvests it with E, and it grows again. Rain makes it faster. Text: what it gives, such as wheat | `text`, `seconds`, `amount`, `reach` |
| FoliageScatterComponent | When play starts, it puts the objects with the names in the text at random places on the ground below it. Text: Tree, Rock, Chest | `text`, `wide`, `deep`, `gap`, `slope`, `seed`, `copies` |
| TrailRendererComponent | A glowing line behind an object that moves: a sword, a bullet or a car | `seconds`, `size`, `glow`, `red`, `green`, `blue`, `channel` |
| GravityWellComponent | Pulls dynamic objects and the player to it, stronger when they are near: a magnet, a black hole or a vortex | `pull`, `reach`, `player`, `channel` |
| WindZoneComponent | Wind in this trigger: it pushes dynamic objects and the player. With Y above 0 it carries them up, like a fan | `x`, `y`, `z`, `gusts`, `channel` |
| PostProcessVolumeComponent | Gives a place its own look: brightness, fog, colors, contrast, warmth and dark corners. Near this object, or while a channel is on: a cave, a swamp or a dream. With `edge`, the look comes step by step as the player walks in. It changes the look of the level, which stays outside | `light`, `fog`, `color`, `contrast`, `warmth`, `corners`, `reach`, `edge`, `fade`, `channel` |
| CompassBarComponent | A band at the top with north, east, south and west. Text: the names of objects to show on it, such as Goal, Enemy | `text`, `reach` |
| CrosshairSpreadComponent | A cross in the middle of the picture. It opens while the player moves or fires, and is red over something with HealthComponent | `gap`, `size`, `reach` |
| TutorialPromptComponent | Shows a key and the words in the text until the player has pressed it | `text`, `key`, `times`, `reach`, `needs`, `channel` |
| AimAssistComponent | Helps to aim at something with Health that is almost in the middle, while the player fires or aims | `reach`, `angle`, `strength` |
| AchievementTrackerComponent | Shows a sign when a number is high enough, once in a game. Text: coins 100 = Rich | `text`, `channel` |
| GhostReplayComponent | Runs the best race of the player again, next to the player. {best} shows the seconds. Give it no body | `channel` |
| NoteComponent | A letter, a book or a sign that the player reads with E. Text: the title \| the first lines \| more | `text`, `reach`, `channel` |
| BountyWantedComponent | Stars for hurting the objects with the names in the text, such as Citizen, Guard. Each star turns one more channel on, for a SpawnerComponent of guards. {wanted} shows them | `text`, `more`, `cools`, `most`, `channel` |
| DoubleJumpComponent | The player jumps again in the air | `jumps`, `height` |
| StaminaComponent | The player gets tired from running. `{stamina}` in a Text shows it | `seconds`, `rest` |
| SpeedBoostComponent | The player runs faster and jumps higher for some time | `speed`, `jump`, `seconds`, `back` |
| LadderComponent | The player climbs in this trigger with W and S | `speed` |
| GrabbableComponent | The player picks it up with E, and throws it with the left mouse button | `reach`, `throw` |
| WeaponComponent | Fires the bullets with the name in `text`. For the player, an enemy or a channel | `text`, `who`, `speed`, `every`, `sees`, `ahead`, `channel`, `copies` |
| ProjectileComponent | What WeaponComponent fires | `seconds`, `drop`, `damage`, `bounces`, `homing` |
| SpawnerComponent | Brings the objects with the name in `text`, one after another | `text`, `every`, `wide`, `deep`, `channel`, `copies` |
| ExplosionComponent | Throws dynamic objects and hurts the player | `radius`, `push`, `damage`, `channel` |
| WanderComponent | Walks around near its start | `speed`, `radius`, `wait` |
| PerceptionComponent | Turns a channel on while it sees the player | `sees`, `angle`, `channel` |
| ConveyorBeltComponent | Moves the player and dynamic objects along | `x`, `z`, `channel` |
| CameraShakeComponent | Shakes the picture when a channel goes on | `strength`, `seconds`, `channel` |
| VisibilityComponent | Is only there while a channel is on, or off | `channel`, `hides` |
| CounterComponent | Counts in the number with the name in `text`, and turns a channel on at the goal | `text`, `channel`, `amount`, `goal`, `done` |
| CountdownTimerComponent | A time limit. `{time}` in a Text shows it | `seconds`, `channel`, `done` |
| SignComponent | Shows the words in `text` while the player is near | `text`, `reach` |
| RespawnComponent | A dynamic object that falls out of the level comes back | `fall` |
| BobbingComponent | Goes up and down | `height`, `seconds` |
| WindSwayComponent | Sways like a plant | `degrees`, `seconds`, `phase` |
| FollowComponent | Walks after the player | `speed`, `sees`, `stop` |
| LookAtComponent | Turns to the player, or to another object | `sees`, `speed`, `target` |
| OrbitComponent | Goes around its place | `radius`, `seconds`, `channel` |
| PulseComponent | Gets larger and smaller | `size`, `seconds`, `channel` |
| ShakeComponent | Shakes in its place | `strength`, `speed`, `channel` |
| BlinkComponent | Comes and goes | `shown`, `away`, `later` |
| CollectibleComponent | The player takes it. When enough are taken, it turns a channel on | `reach`, `channel`, `need` |
| DoorHingeComponent | Opens when the player is near | `near`, `turn`, `up`, `aside`, `seconds` |
| TimerComponent | Turns a channel on after some time | `seconds`, `lasts`, `again`, `channel` |

The level **Movement** in `Projects/Examples` shows the first nine. The level **Actions** shows the next eighteen, **Adventure** shows most of those for a fight, and **Playground** shows the vehicles, the building and most of the others. The level **Copies** makes a forest, balls and walls from one of each.

These scripts are in `GameScripts/`. Right-click one and select **Edit script** to change it, then build the scripts. A change applies to all objects that use the script.

### Move an object with the keys

1. Make a floor with a **Static** body.
2. Add an object, for example a bean, and put it on the floor.
3. Give it **CharacterMovementComponent**. AQUA sets its body to **None**, because the player has a body of its own.
4. Click **Play**. W, A, S and D move, Shift runs and Space jumps. Hold the right mouse button to look around.

- The game begins at the object. If the level has a `Player start`, the game begins there.
- The object must have no parent. Use it for one object in a level.
- The body of the player is always 1.75 m high and 0.6 m wide, also when the object is larger.
- For a character with clips, add **Walk**. For **Clip** with Rises, Falls or Lands, also add **Avatar**. Avatar then sets the camera.
- For a 2D level, use **Player2D**.
- To show the health, add a **Canvas**, and below it a **Text** with the words `Health {health}`.

### Shoot

1. Add a small sphere. Give it a **Dynamic** body and the name `Shot`, and add **ProjectileComponent**.
2. Add **WeaponComponent** to the player. Write `Shot` in its text, and set `copies` to 6. The weapon makes the other bullets when play starts, and uses them again and again.
3. Add **DestructibleComponent** to the things that a bullet can break. `hits` is their health.
4. Click **Play**. The left mouse button fires where the camera looks.

- Without text, WeaponComponent hits at once and needs no bullets. `sees` is then how far it goes.
- `magazine`, `reload` and `spare` limit the shots. A Text shows them with `{ammo}` and `{spare}`, and a **PickupComponent** with the text `spare` gives more.
- For an enemy, set `who` to **Enemy**, and give it bullets with another name. The player needs **HealthComponent**.
- **SpawnerComponent** works the same way: `copies` is how many there can be at the same time. A static object needs a component, so that it can move.
- For an enemy that walks, add **EnemyAIComponent** and **HealthComponent** with `who` on **This object**. Its body is **Static**, so that bullets hit it. With the text `xp`, its `points` go to **ExperienceComponent**.
- For a barrel, give one object **DestructibleComponent** and **ExplosionComponent** with the same channel.

### Drive a vehicle

1. Add a box for the car. Give it a **Dynamic** body and a mass, for example 900. Its blue axis is the front.
2. Add **MountRiderComponent** and **WheeledVehicleComponent**. For a tank, set `tracks` to 1. For the others, use **BoatHullComponent** in a **WaterVolumeComponent** trigger, **AircraftControlComponent** or **SpaceshipComponent**.
3. For wheels, add cylinders below the car in the hierarchy. Give them all the same name, and write it in the text of **WheeledVehicleComponent**. The ones in front turn.
4. Click **Play**, go to the car and press E. W, A, S and D drive, Q goes faster, Space is the hand brake, and E gets out.

- Clear `turns` of **MountRiderComponent** for an AircraftControlComponent and a SpaceshipComponent. They go where the player looks.
- **FuelConsumptionComponent** turns a channel off when it is empty. Give the vehicle the same channel.
- For a gun, add a box below the vehicle in the hierarchy, and add **TurretAimingComponent** with `who` on **Where the player looks**.
- `{speed}`, `{fuel}` and `{gas}` in a Text show the numbers.

### Build with pieces

1. Add a box for a wall. Give it a **Static** body, the name `Wall`, and **HealthComponent** with `who` on **This object**.
2. Add **GridPlacementComponent** to an object. Write `wood 2 = Wall` in its text, or only `Wall` when it is free.
3. Set `copies` to the number of walls that the player can build. The wall in the level hides when play starts.
4. Get wood from **ResourceNodeComponent**, **PickupComponent**, **CropGrowthComponent** or **ProductionQueueComponent**. The left mouse button places a wall, and R turns it.

### Make more objects while the game runs

1. Put one of the object in the level. It can have objects below it.
2. For a ready script, set its `copies`. SpawnerComponent, WeaponComponent, LootDropComponent, GridPlacementComponent and FoliageScatterComponent have it.
3. In a script of your own, call `world->copy(object)`. The copy comes before the next frame, and it is hidden.
4. Add `void made(size_t object) override` to the script. It gets the number of the copy. Call `world->bring(object, place)` there or later to show it.

- To use a copy again later, hide it with `world->show(object, false)` and bring it back. This is the fastest way for bullets.
- To remove a copy for good, call `world->discard(object)`. All below it goes too. A sound that does not repeat plays to its end. Then forget its number: the next copy can get it. An object of the level itself only hides.
- `world->resize(object, size)` changes the size of a Static object, of its body and of its triggers. A ball stays round.
- The object must not have a parent, or a joint to an object that is not below it.
- A level can have 32,768 objects at once. Above that, AQUA writes a warning and makes no more.
- The game saves the copies when the player stops, and they are there when the player goes on. Copies of an object that a **Region** loaded are not saved.

## Choose the code editor

1. Open **Editor settings** (the sliders at the upper right).
2. Under **Scripts**, select the **Code editor**. AQUA lists the ones that it finds: Visual Studio Code, Cursor, Windsurf, VSCodium, Zed, Visual Studio, CLion, Rider, Notepad++ and Sublime Text.
3. For one that is not in the list, select **Another program**.

To use another editor only once, right-click a script and select **Open with**. The choice is in the file `Studio.editor`. Without it, Windows chooses the program.

## Use the Script collector

The collector has 299 more scripts, and it keeps the ones that you want to use again. They are in `ScriptCollector/`, with one folder for each category. They are not in **Add component**, and they are not part of your game until you take one.

1. Select an object.
2. Open **Tools → Script collector**.
3. Open a category, or write a word in **Find script...**. The search also looks in the descriptions.
4. Click **+** at the script. You can also drag it to an object, or double-click it.

AQUA copies the file to `GameScripts/`, adds it to the object and builds the scripts. The object has its fields when the status line shows **Scripts loaded**. After that, the script is one of your own: you can change it, and the one in the collector stays the same. AQUA never writes over a script that your game has. A yellow picture shows that your game has the script.

| Category | Scripts | Examples |
|---|---|---|
| 2D games | 11 | Edge walker, brick, paddle, a view that scrolls |
| Camera | 13 | Shake, zoom, head bob, binoculars |
| Color and light | 13 | Rainbow, flicker, police lights, motion light |
| Combat | 17 | Critical hits, combos, bombs, shock wave |
| Effects | 16 | Fire, smoke, fireworks, snow, lightning |
| Enemies | 16 | Zombie, bull, thief, bat, guard |
| Items and money | 15 | Chests, a bank, upgrades, fishing, quests |
| Logic | 18 | And, or, not, delays, counters, dice |
| Movement | 21 | Zigzag, spiral, bounce, follow, elevator |
| Physics | 16 | Forces, gravity, bumpers, kicks |
| Platforms and traps | 15 | Spikes, saws, axes, sinking platforms, lifts |
| Player | 19 | Air dash, wall jump, invisibility, extra lives |
| Puzzles | 13 | Codes, light rays, Simon says, push blocks |
| Rotation | 21 | Windmill, metronome, compass, gears |
| Screen | 17 | Number bars, credits, countdown, hit marker |
| Size | 18 | Breathing, squash, grow in, bloom |
| Sound | 11 | Random sounds, alarm, motor, radio |
| Triggers | 17 | Plates, sensors, timed buttons, gaze |
| World and weather | 13 | Bed, storm, fog, tide, level door |

### Save a script in the collector

1. Click **Save a script...** in the collector. You can also right-click a script in **Tools → Scripts** and select **Save to collector...**. The menu of a component in the Inspector has it too.
2. Select the script and the category. Write a new name to make a new category. At the start it is **My scripts**.
3. Click **Save**.

When the collector has the script already, the button is **Replace**. The old file goes to the Recycle Bin. To take a script out, right-click it and select **Remove from collector**. Your game keeps its copy.

- A few scripts count something for others. `HealthComponent` adds 1 to the number `deaths` each time the health of the player is 0. `ExtraLivesComponent`, `DropOnDeathComponent` and `DeathScreenComponent` use it.
- A script that must have a name, a sound or a Lamp says so in the Console when you click **Play**.

## Make a script

A script is a C++ file in `GameScripts/` that makes one component type.

1. Select an object and click **Add component**.
2. Type a new name, for example `Bounce`, and select **New script Bounce**. Studio makes `GameScripts/Bounce.cpp`, adds it to the object and opens the file.
3. Write your code and save the file. The new file is a full example that moves the object up and down.
4. AQUA builds your scripts by itself when you save a file in `GameScripts`. It stays open, and you can continue to work. To do it yourself, clear **Build when a file is saved** in the Editor settings, and click **Build scripts** on the component or in **Tools → Scripts**. The status line shows **Scripts loaded** when the new code is there.
5. Click **Play**.

- If the build fails, the Console shows the file and the line. The last good scripts continue to work.
- If you build during play, the game goes on with the new scripts. Objects, bodies, the player and the kept values stay as they are. The variables that a script names in `inspect` keep their values, also when the new build has more of them. The others begin from the start.
- If you changed the engine too, AQUA asks to close, build and open again.
- `Scripts/BuildScripts.cmd` builds the scripts for AQUA (`build/GameScripts.dll`) and for exported games (`Player.exe`).
- An object keeps a script that is not built. It does nothing until the build is complete.
- To delete a script, remove it from the objects, delete the file and build again.

### Name the variables of a script

Override `inspect` and write one line for each variable. This is the only place with its name.

```cpp
struct Code : Behaviour {
    float speed = 2, fuel = 5;
    Color glow{0xff8000};
    std::string target;
    Vec3 home;
    void inspect(Values& v) override {
        v("speed", speed, 0, 10, "Meters per second");
        v("glow", glow, "The color of its light");
        v.object("target", target, "The object that it goes to");
        v("fuel", fuel);
        v("home", home);
    }
};
Script script(scriptOf<Code>("Rocket", "Flies to its target", ComponentType::Needs::Still));
```

A line with a help text is a **setting**. It becomes a field of the component, and the value in the code is its default. A line with only a name and a variable is a value that the script works with.

| Line | In the Inspector |
|---|---|
| `v("speed", speed, 0, 10, "Help")` | A number, `float` or `int`, with its limits |
| `v("way", way, 0, 2, "Help", "Left\0Right\0Up\0")` | A list, for an `int` |
| `v("loud", loud, "Help")` | A check box for a `bool`, a color for a `Color`, words for a `std::string` |
| `v.object("target", target, "Help")` | A list of the objects of the level |
| `v("fuel", fuel)` | Only during play, with a curve: `float`, `int`, `size_t`, `bool` or `Vec3` |

- Before play, the settings are fields of the component. During play, the Inspector shows all lines, and you can change them. **Stop** brings the level back as it was. The console command `values speed 3` does the same.
- The values without a help text go into saved games, regions and **Rewind**. To do more when they come back, such as to send a channel again, override `load`. To save other numbers, override `save` too.
- If you change the names, saved games from before do not fit. The script then begins anew, and the console says so.
- `inspect` runs before the script has a world. Do not use `world` in it, and always name the same variables.
- The scripts that have a list of fields and a constructor continue to work. Use that form for a type with a file or a text.

### Fields in a list

Fields hold numbers. A whole number from 0 to 1 is a check box. A field can also have another kind:

| In the list of fields | In the Inspector | Read it with |
|---|---|---|
| `ComponentType::Field::color("glow", 0xff8000, "Help")` | A color | `colorOf(c, "glow")` |
| `ComponentType::Field::object("target", "Help")` | A list of the objects of the level | `c.words.at("target")`, a name for `world->find`. Empty: none |
| `ComponentType::Field::text("title", "Hello", "Help")` | Words. The component Language translates them too | `c.words.at("title")` |

- A type can also use one file: set `ComponentType::file` to its extension and read `Component::file`.
- If you give an object another name, change it in the fields that use it too.
- The command `script Bounce` does step 2.
- The build needs the Visual Studio build tools, and one earlier run of `Scripts/BuildStudio.cmd`.

## Write a type in your own program

```cpp
#include <engine/component.hpp>
struct Alarm : engine::Behaviour {
    float seconds;
    explicit Alarm(const engine::Component& c) : seconds(c.values.at("seconds")) {}
    void start() override {}                         // Once, before the first step.
    void update(float dt) override {}                // Before each physics step.
    void touch(size_t other, bool begin) override {} // Something came or left. other can be engine::player.
};
engine::registerComponent({"Alarm", "Rings after a touch", {{"seconds", 3, 0, 60}}, engine::ComponentType::Needs::Solid,
                           [](const engine::Component& c) -> std::unique_ptr<engine::Behaviour> { return std::make_unique<Alarm>(c); }});
```

1. Register the type before you make `Components`.
2. Create `Physics physics(level);` and then `Components parts(physics);`. Keep physics alive until you destroy the components.
3. Call `Components::step` in place of `Physics::step`.
4. Do not draw the objects in `Components::hidden`.
5. For regions, make `Regions` (`engine/world.hpp`) and call its `update` once each frame, between steps.
6. Each frame, call `Components::light` with the level that you draw. Give its result to `Lighting::air`, and call `Lighting::sky`.
7. After a step, look at `Components::leaving`. `Player/main.cpp` shows how to load the next level.

### Object state during Play

Studio and Player keep an editable or loaded level separate from the running simulation. Physics owns the runtime copy. Components read and change the objects in this copy. Use `parts.object(i)` for the local transform. For the current world transforms, including dynamic bodies, pass a reusable `std::vector<Matrix>` to `physics.matrices(poses)`. Each call replaces the previous frame.

`Regions` manages the lifetime of streamed objects. If you unload them yourself, call `parts.remove(indices)` once. It detaches the bodies, sends the last contact events and saves script state before it clears the objects. Calling `physics.remove(indices)` first clears the data that the scripts need. To reload, call `physics.add` before `parts.add` and pass the saved memory to `parts.add`.

In a behaviour, `world` has `move`, `show`, `find` (objects by name), `leave`, `keep`, `kept`, `play` (the sound of an object, see [Sound.md](Sound.md)), `send`, `on`, `object` and `physics`. `self` is the object's index. For what many scripts do there are `sound()` (plays the sound of this object, if it has one), `away()` (meters to the player) and `any(low, high)` (a number by chance). An error stops that component only, and goes to the log. Studio does not have the types of your program: it shows a message and keeps them in the file. To have a type in both, put it in `GameScripts/` and add the file to your program too.

## Make particles

1. Add **Particles** to an object. Particles leave along the object's own Y direction. The preview runs while the object is selected.
2. Set `rate` and `life`. Together they give the number of particles. `most` is the limit.
3. Set the size, the color and the opacity at the start and at the end. Set a `.png` file for a soft shape.
4. To start them from a Switch, set `channel`.

For drops and sparks, turn on `solid`: while the game plays, they hit the ground and other bodies. `bounce` is the part of the speed that is left. The preview in AQUA shows this also, when you let go of what you move.

For sparks, rockets and falling stones, set `trail`: the seconds of a tail that stays where the particle was. It bends with the way, gets thinner and fades. A tail has the color of its particle, and it goes when the particle goes, so let `end_opacity` be 0. `stretch` is cheaper, but its streak is always straight. With a picture, the tail uses the middle row of the picture.

For many small ones, such as dust, snow or sparks, turn on `card`. The graphics card then moves them, up to 100,000. They have no tails, and they are not sorted by distance. With `solid` they hit what the picture shows. `wind`, `wind_turn` and `swirl` move them along; `wind` needs `drag`.

For smoke, magic and falling leaves, set `curl`: whirls in the air carry the particles about at about this many meters per second. `curl_size` is how many meters across a whirl is. It does not work with `card`. The parts of an effect have it too.

To draw particles to a point, as in a black hole or while magic charges up, set `pull`: meters per second squared to the object. Below 0 it pushes them away. `pull_reach` is how far it works. With `pull_fade` it gets weaker with the distance. Add some `drag`, so that they gather in the middle and do not fly past it. With `pull_line`, the pull goes to the green axis and not to its middle, so each particle keeps its height: with `swirl` a tornado or a whirlpool. It does not work with `card`. The parts of an effect have it too.

Without `card`, one picture has at most 16,384 particles and pieces of tails (up to 9 for each particle), and the nearest ones stay. Fog covers them. Particles have no shadow. They become softer where they meet a surface. This needs **Ambient occlusion**: without it, and in flat views such as 2D levels, they show a hard line there.

## Let a character fall

1. Add **Ragdoll** to the object that has the character below it, together with Animate or Walk.
2. Set `channel`. While that channel is on, the bodies move the bones. When it goes off, the character gets up: in `rise` seconds it goes from how it lies to its clips. With `rise` at 0, the clips continue at once.
3. For a fall after a hit, set `touch` and give the object a body.
4. Keep `stiffness` at 0 for loose limbs. With a few newton meters, a character that stands straight stays up.

AQUA makes one body for each bone that has enough skin. Small parts, such as fingers, follow the bone above them. All bones have the `bend` and `twist` limits of the Ragdoll settings. To give one bone other limits, add **BoneLimit** to the same object and choose the bone. A saved game does not keep the pose of a fallen character.

## Let a character find its way

1. Make an empty object in the middle of the level and add **Navigation**. Set `width`, `height` and `depth` so that the area contains all floors. Turn on **Show the walkable floor**. Characters can walk on the blue parts.
2. If a doorway has no blue floor, make `radius` or `cell` smaller. The area uses the static bodies that are there when play starts.
3. Add **Agent** to the object that moves. It must have no parent. Set `goal` to the name of an object, or to `player`. Add **Walk** for an imported character.
4. Add **Obstacle** to each door, lift or crate that moves. Agents take another way while it blocks theirs.
5. For a character that jumps and climbs, add **Leaps** to the character. `gap` is the widest gap, `up` is the highest ledge, and `down` is the deepest place that it jumps down to, in meters. `jump` and `climb` are its clips.
6. For a ladder or another special place, add **Link** to an object at one end. `x`, `y` and `z` go from there to the other end. The green line shows it.

- An agent that cannot reach its goal goes to the nearest place that it can reach. It continues when a way opens.
- A character with **Leaps** finds the places itself, at the edges of the blue floor. It walks around when that is almost as short. It does not jump through walls or closed doors. The component works with Agent, Brain and the scripts that walk, such as EnemyAIComponent.
- `arrived` turns a channel on at the goal. `channel` lets the agent walk only while that channel is on.
- During Play, the overlay shows each route: yellow goes to the goal, red ends before it.
- Agents go around each other. When many have the same goal, the ones behind wait, and their `arrived` is on too. They also go around the player, but not when they want to go to the player. Clear `avoid` for one that walks through the others. EnemyAIComponent, CompanionFollowComponent, DayScheduleComponent and FormationSlotComponent do the same.
- A script gets a route with `world->navigation()->route(from, to)`. With `leapOf(world->object(self))` as the third value, the route also has jumps and climbs. Include `<engine/navigation.hpp>`.

## Give a character a brain

A brain is a tree of choices in a `.brain` file. The example is the level `Minds` in `Projects/Examples`: two teams shoot at each other, a pack hunts a deer, and two people go from place to place.

1. Right-click below the list in the hierarchy. Select **Character with a brain** and one of the six: Guard, Soldier, Villager, Animal, Pack hunter or Companion. For an object that you have, select it, open **Tools > Brain** and click **Brain for the selected object**.
2. Add **Navigation** to an empty object, so that the characters find their way around walls. See **Let a character find its way** above.
3. Click **Play**. The parts that run have a yellow frame. Green parts worked, and red parts failed. On the right is what the character knows.
4. Click **Stop**. Select a part to change its numbers. Click **Part** to add one. Drag a part onto another one to move it there. **Earlier** and **Later** change the order.

The first part is **First that works**: it tries its children from the top in each step, so the most important one is on top.

| Part | What it does |
| --- | --- |
| First that works, One after the other, Best score, One by chance, All at once | Choose which children run |
| If | Runs its child only while something is true: it sees its foe, its health is low, a channel is on, a note has a value |
| Score | For Best score: how good a child is now, by distance, health, time or chance |
| Again and again, Not again before, For some seconds, Always works | Change when a child ends |
| Go to, Patrol, Wander, Flee, Search, Look at, Wait | Movement |
| Attack, Go around the foe, Take cover | Fights. `most` of Attack is how many of a team attack one foe at once |
| Use a place, Play a clip, Say, Channel, Note | Everything else |

**What characters know**

- **Team** gives the side. Characters hunt those of other teams, not only the player. Team 0 is nobody's foe. The player has team 1. A Team with `who` at **The player** changes that.
- **Senses** sees and hears. It needs `notice` seconds to be sure. It remembers a foe for `forget` seconds, and tells friends that are nearer than `tells`. Walls hide a foe. StealthVisibilityComponent makes the player harder to see.
- **Show in 3D** in the Brain window draws what each character sees and knows. Red goes to its foe, and orange to others that it knows. A thin line is a memory.
- **Spot** is a place to use, such as a bench. **Use a place** goes to a free one. The text of the Spot is a clip, and its `channel` is on while somebody uses it.
- **Zone** is a part of the floor that characters avoid, such as mud. With `cost` 5, one meter counts as five.

A brain takes the place of Agent and EnemyAIComponent on the same object. A script reads and writes the same knowledge with `world->minds()`. Include `<engine/brain.hpp>`.

## Make rules for a level

Rules say what happens in a level, without code. They are a `.brain` file, as for characters, but no character is needed. The example is the level `Rules` in `Projects/Examples`: three coins open a gate.

1. Make an empty object. Open **Tools > Brain** and make a new one from **Rules**. The object gets the component **Rules**.
2. Click **Part** and add **When**. Select what must become true: the player is nearer than some meters, a key is down, a kept number is at least a value, an object is gone, or some seconds of play are over.
3. Add parts below the When. It does them in order: **Kept number**, **Show or hide**, **Move an object**, **Make a copy**, **Play a sound**, **Hurt or heal**, **Bring the player**, **Say**, **Channel** or **Begin again or quit**.
4. Set `times` of the When to 1 for something that happens once. 0 is always.

- For **The player is nearer than**, write the name of the object. Without a name it is the object with the Rules.
- **Move an object** also moves a wall or a door with a Static body.
- **Another brain** does what another `.brain` file of the same folder does. So many brains share a part.
- A saved game keeps what was already done, and the notes of each character.

## Let two to four people play

1. Add an object for the second player, such as a **Bean** or a character. It needs no body.
2. Add the component **SecondPlayer**.
3. For a third and a fourth player, add more objects with **SecondPlayer**. Their order in the Hierarchy is their number.
4. Click **Play**. The picture is divided, for three or four players into quarters. `split` sets how for two.

With one controller, it is for the second player, and the first one has the keys and the mouse. Without a controller, the second player has the arrow keys, right Shift to jump, Enter to use and right Ctrl to attack. With three or four players, one of the others can have the arrow keys. The rest need a controller each. A 2D level has one picture for all: set `everyone` on **Camera2D** to keep all players in it. The example is the level `Together`.

## Make a 2D game

1. In the project library, click **New project** and select **2D game**. Begin with **Platformer**, **From above** or **Empty**. For an existing level, change **3D level** to a 2D level under **SCENE** in the Inspector.
2. In the view, drag with the right button to move and turn the wheel to zoom. The Move, Rotate and Scale handles stay in the plane.
3. Drop a picture on the view to make a sprite. You can also right-click below the list in the hierarchy and select **2D object > Sprite**, or use **Tools > Pixel art**.
4. If the picture is a sheet, set `columns` and `rows` of the **Sprite**, click **Size from the picture**, and click the part of the sheet that you want.
5. To animate, add **SpriteAnimation** and drag over its pictures on the sheet. Add one for each `when`: Stands, Moves, Rises, Falls.
6. To paint a level, open **Tools > Tiles**. Click **New tiles**. Click **Use the supplied tiles**, or choose a picture and cut it into tiles. The supplied picture has edges, corners and slopes that are ready to use, bricks and a plank. Select one or more tiles and paint in the view. Shift erases, Alt takes a tile from the map. **Solid** lets things stand on the tiles. Use a second Tiles object for plants and backgrounds.
7. For a slope, choose its tile in the **Tiles** panel and click **Slope up** or **Slope down**. This tile is then a slope everywhere on the map. A map has one tile for each way. For a slope that is half as steep, drag over its two tiles, side by side, and click **Gentle up** or **Gentle down**. Then paint with both tiles.
8. For ground that chooses its own edges, drag over 3 x 3 tiles on the sheet: corners, sides and the middle. Click **Edges**. Then paint with one of them. The map chooses the correct tile for each place, also when you erase next to it. A map has one such block. For the places where ground goes around a corner, drag over 2 x 2 tiles around a hole and click **Corners**.
9. For a platform to jump through from below, paint it on its own Tiles object, or use a Static object. Add the component **OneWay**. Down and Space together go down through it.
10. Right-click below the list in the hierarchy, select **2D object > Player**, and click **Play**. A and D, or W, A, S and D from above, move the player. Shift runs and Space jumps.

| Type | Use | Fields |
|---|---|---|
| Sprite | A flat picture with clear parts | `layer`: higher ones cover lower ones. `columns`, `rows` and `frame` for a sheet. `face` mirrors it when it moves left. `repeat_x`, `repeat_y` for a background |
| SpriteAnimation | Plays pictures of the sheet | `first`, `last`, `speed`, `loop` (once, again and again, or back and forth), `when`, `channel` |
| Tiles | A painted map | `layer`, `columns`, `rows`, `opacity`, `smooth`. `rises` and `falls`: the pictures that are slopes, or -1. `gentle_rises` and `gentle_falls`: the left one of two pictures that are one slope. `edges`: the upper left picture of the 3 x 3 with edges, or -1. `corners`: the upper left picture of the 2 x 2 around a hole |
| OneWay | A floor to jump through from below. Also in 3D, without the way down | None. For a Static object, also with Tiles |
| Player2D | The player | `speed`, `run`, `jump` in meters, `jumps` (2 for a double jump), `gravity`, `width`, `height` |
| Camera2D | The view follows this object | `size` in meters, `smooth`, `left`, `right`, `bottom` and `top` as edges, `everyone`: zooms out until all players are in the picture, `way`: all the time, when the object leaves a box, or screen by screen, `part_x` and `part_y`: the size of the box or of a screen, `light` (1 is day), and the color behind everything |
| Parallax | Moves with the view, like far hills | `x` and `y`: 0 stays, 1 goes along |
| Hurt, Checkpoint | Sends the player back, and sets the place to come back to. Also in 3D | Use them on a trigger |

- All other components work too: Move for a lift, Switch and channels, CollectibleComponent for coins, Canvas for a score. Dynamic bodies stay in the plane. From above, nothing falls.
- To use a map of the free editor [Tiled](https://www.mapeditor.org), drop its `.tmx` file on the view. Each layer becomes a **Tiles** object behind the player, each picture object a **Sprite**, and each rectangle a trigger. The names stay. A layer with the custom property `solid` (a bool that is on) is Static. The map must be orthogonal, with a fixed size. Its tile sets must have one picture each, without margin and spacing. AQUA does not turn tiles over, and says so when the map has such tiles.
- For a body with the shape of the picture, select the Sprite and set its shape in **Body and parent** to **Exact mesh** (Static only) or **Convex hull**. AQUA goes around the parts that are not clear. **Exact mesh** also follows dents, so one drawn picture can be the ground of a level. **Convex hull** fills dents, and works for bodies that move. Holes in the middle count as full. The body does not change with an animation.
- For night or a cave, set `light` of **Camera2D** below 1, and add a **Lamp** to each object that shines. Set `range` of the Lamp. The view in the editor shows it at once. At most 16 lamps shine in one picture. Turn on `shadows` of the Lamp to let bodies stop its light. You see these shadows only while the game plays.
- A slope goes over one tile, at 45 degrees when the tiles are square. A gentle slope goes over two tiles, at 27 degrees. The player cannot stand on a floor that is steeper than 50 degrees.
- Ground of only one tile wide or high has no picture of its own: it shows the middle one, or the upper one. A tile with two open corners shows one of them.
- Moving bodies also come up through a **OneWay** floor and stay on it when they fall. Only a floor that is level or a little tilted does this.
- `Scripts/Make2D.py` draws the pictures and makes the levels of the two starts. They are our own work.

## An old drawing

1. Make a model with the lines of the drawing for each floor. Put it where the floor is. Give it no body and no shadow.
2. Put a box, without a body and not visible, around each place that has an answer of its own.
3. Write a `.txt` file. Each line has a word, the name of an object, `=` and the words:

```
sheet Floor 1 = GROUND FLOOR / Under the stair: a cupboard
find Old door = A door. The drawing has a cupboard here.
look Lamp = Nobody draws a lamp.
first = I mark each place that is different.
agree = Here the drawing and the building agree.
```

4. Add **SurveyComponent** to an object and choose the file.

- `sheet`: a drawing. The one of the floor where the player is shows, and its words are in the corner. A `/` begins a new line.
- `find`: the drawing is wrong here. `look`: it is not, but the place has its own answer. If two places are as near, the first line counts.
- `first`: what the player reads the first time. `agree`: the answer for all other places.

## A notebook with papers

1. Write a text file with the end `.book`. Put it in the project, such as in `Stories`.
2. Add **NotebookComponent** to an object and choose the file.
3. Set `channel` to open the book from a **Press** or a story. Set `during` to a channel that is on while the book is open, so that a story can wait.

Each line begins with one word. A line that begins with `#` is a comment.

```
paper Foundations, 02 A
when has Sheets of D4
in Tube of D4
wrong
picture ../Assets/Textures/Papers/sheet_02a.png
shape 3 2
words SHEET 02 A. Revision 1994.
spot Core B = 25 40 10 20

group Tube of D4
ask Mark the sheets that somebody put in later.
miss One of these belongs here.
right Three sheets from 1994.

entry Ferryman's Row IX
words Ferryman's Row, IX
step Map of 1961 / Plot IX = Find plot IX on the map. | That is not it.
found Block D4, core B.
```

- `person`, `place`, `paper` and `entry` begin a new page, and `group` begins a group of papers. The rest of the line is the name. It must be different from the others of its kind.
- `when` names a kept number. The page is in the book when the number is more than 0. Without `when` it is always there.
- `picture` is a file, relative to the `.book` file. `shape` is its width and height, 3 to 2 if you do not write it.
- `words` is the text. Write it again for a new line. For a paper it is the plain version: write all that the picture shows. The book begins with it when the player chose large letters, and it can be translated.
- `in` puts a paper into a group, and `wrong` says that it does not belong there. The game answers when the player marked as many papers as there are wrong ones.
- `spot` is a part of the picture that a click finds: left, top, width and height in percent.
- `step` is a paper, a spot on it, what to ask, and the answer to a wrong spot. The player finds the steps of an entry one after the other. When both places lie on each other, as on two maps with the same edges, the player can lay the paper of the step before on top.
- An entry without `words` is only counted: "Lines that you cannot read yet".

## Write a story

A story is a graph of steps in a `.story` file. The example is the level `Story` in `Projects/Examples`.

1. Open **Tools > Story** and click **New story**. This makes the file in `Stories/` and an object with the component **Story**.
2. Click a button such as **+ Say** to add a step after the selected step. You can also pull the round pin at the right side of a step to a free place, and select the kind.
3. To connect two steps, pull the pin of the first step to the second step. To remove the connection, click the pin and select **No next step**.
4. Select a step and change it at the right side of the window.
5. For an object or a place, click **Click it on the map** and then click the object in the 3D view. For a goal, **New place on the map** makes an empty object where you click. Move it later with the usual handles.
6. Click **Play**. The yellow step is the one that waits now.

| Step | Use |
|---|---|
| Say | A person says something. `{coins}` shows the kept number coins |
| Choose | A question with one to six answers. Each answer has its own next step, and can have a condition: a kept number, or a channel |
| Goal | The player must go to a place. The screen shows the words and the distance. **Checkpoint**: the player comes back here after a fall |
| Wait | Some seconds, or until a channel is on or off: a Switch, a CollectibleComponent, a Button. With a text, the player sees it as the goal while the story waits |
| Check | Goes to **Yes** or **No**: a kept number, or a channel |
| Change | Sets a kept number or adds to it, or turns a channel on or off: Move, DoorHingeComponent, Cutscene, lights |
| Object | Shows or hides an object, plays its sound, plays a clip of a character, or goes to the level of the **Exit** that the object has. Make that the last step |
| Note | Words for yourself in the graph. The game does not use them, and no step goes to a note |
| Group | A frame with a name. Drag its head to move it with the steps inside. Drag its corner to change its size. The game does not use it |

- The story begins with the game. To begin it later, set `channel` of the component Story, and turn that channel on with a Switch.
- `once`: the story does not run again after its end. Turn it off and set a channel for a person who talks each time.
- The player answers with the mouse, or with the arrow keys and Enter, or with a gamepad. The player stands still during dialogue. The game does not pause.
- Each change saves the file at once. The window has its own **Undo** and **Redo**, also Ctrl+Z and Ctrl+Y while you work in it. A new place belongs to the level, so the usual Undo removes it.
- To show an answer only sometimes, select the **Choose** step and set **Is there** below the answer. Write a reason at **Else, why not** to show the answer in gray with that reason. Without a reason it is hidden. One answer must always be there.
- **NoteComponent** sets the kept number `read` and the name of its object to 1 when the player reads it. For the object `Letter`, use the number `read Letter`.
- **SurveyComponent** sets the kept number `mark` and the name of the object to 1 when the player marks a place where the drawing is wrong, such as `mark Old door`.
- **NotebookComponent** sets `read` and the name of a paper to 1 when the player opens it, `mark` and the name to 1 while it is marked, `sorted` and the name of a group to 1 when the right papers are marked, and `entry` and the name of an entry to the number of steps that the player found.
- An answer that the player gave before is gray-blue. The game keeps this in the number `story`, the name of the object, `said`, and the words of the answer. If you change the words, the answer is new again.
- **Earlier** shows the last lines of the talk again.
- `StoryWalk.exe` in `build/engine/Runtime` plays the story of a level without a window, and goes on to the next levels. It walks to the goals with clicks, uses things and climbs, and reports each goal that it cannot get to. Example: `StoryWalk "Levels/Landing.level" --answers 1,2 --visit "Dog"`. `--one` stops after the first level.
- The check of the project goes through all ways of each story. It warns about steps that nobody gets to and answers that nobody can give. It also finds two objects with the same name and different stories: they would keep their place under one name.
- A red step has a problem, such as an object that is not in this level. Steps find objects by name: if you rename an object, choose it again.
- Drag the background to move the graph, and turn the wheel to zoom.
- To show the face of a person beside the words, add **Portrait** to the object of that person and choose a picture. This works for each step that names the object at **Who speaks**.
- To give words a color, write `[color=red]the sword[/color]`. This works in stories, in the lines of a cutscene, and in each Text, Button and Toggle. A color is a name, such as `red`, `lime`, `cyan`, `orange`, `gold`, `pink` or `gray`, or a number, such as `#ff8800`. Other words in square brackets show as they are.
- When a saved game goes on in the middle of a line, its voice goes on from that place.
- To give a line a voice, select a **Say** or **Choose** step and open **Voice**. Choose a sound file below **New, from a sound file**. AQUA makes an object with that sound, below the person who speaks. You can also choose an object that has a sound. The sound starts with the words and stops when the player goes on.

## Translate a game

1. Add **Language** to one object of the level.
2. Click **Add the words of this level**. AQUA makes a table in `Languages/` with the words of texts, buttons, toggles, keys, stories and cutscenes. Click it again when the level has new words: rows that are there do not change.
3. Open the table with Excel or a text editor. In the first row, write the names of the languages, one for each column after the first. Below each name, write the words of that language.
4. Save it as **CSV UTF-8**, so that letters such as å, ä and ö stay correct.
5. For a menu, add a **Slider** and write `setting.language` in its text. Set `low` to 0 and `high` to the number of languages. 0 is the words of the level, 1 the second column.

- `first` is the language until the player chooses one. The game saves the choice.
- The table also has the words of the menu of an exported game, such as **Resume** and **Settings**.
- Do not change the first column: AQUA finds the words by it. A cell that is empty shows the words of the level.
- Keep the names in braces, such as `{coins}`, and the marks for colors, such as `[color=red]` and `[/color]`. You can put a color on other words of the translation.
- For words that change with a number, such as `{coins} {coins|coin|coins}`, write all forms of the language with `|` between them. Give the language its code in the first row: `Polski (pl)` or only `pl`. Then Polish has three forms, in this order: for 1, for 2 to 4 and for 5: `{coins} {coins|moneta|monety|monet}`. Russian and Ukrainian (`ru`, `uk`) also have three, for 1, 2 and 5. Czech and Slovak (`cs`, `sk`) and Croatian, Serbian and Bosnian (`hr`, `sr`, `bs`) too, as well as Romanian (`ro`, for 1, 2 and 20) and Lithuanian (`lt`, for 1, 2 and 10). Latvian (`lv`) has them for 0, 1 and 2. Japanese, Chinese and Korean have one form. In French and Portuguese (`fr`, `pt`) 0 is as 1. All others have two: for 1, and for the rest.
- For places, such as `{place}{place#|st|nd|rd|th}`, a language has other forms than for numbers: Swedish has two (`{place}{place#|:a|:e}`), French two, and German and Polish one.
- Words that a script makes itself are not in the table. In a script, `world->say("words")` gives the translation. Hints and labels do this already, so add their words to the table by hand.
- Use the same table in each level: choose the file in the component Language. Letters that the font of the game does not have come from the fonts of Windows: Greek, Cyrillic, Japanese, Korean and Chinese. A computer without these fonts shows a sign in their place. Arabic, Hebrew, Hindi and Thai do not work.

## Make a menu

The quick way: right-click below the list in the hierarchy and select **Game screen**. There is a main menu, a pause menu (Tab), settings, health and score, and a screen for the end. They are made of the parts below, so you can change all of it. The status bar says which channel opens a screen. **Health and score** shows the kept numbers `health` and `score`, which HealthComponent keeps.

To make one yourself:

1. Make an empty object and add **Canvas**. Its `width` and `height` are the units for all that is in it. The picture grows and shrinks with the window.
2. Make objects below it, and add Image, Text, Button, Slider or Toggle. Each one is placed in its parent: `anchor_x` 0 is the left side, 0.5 the middle, 1 the right side. `x` and `y` move it from there. `fill_x` and `fill_y` make it as large as the parent.
3. For a menu, turn on `menu`. The mouse is free and the player stands still. Turn on `key` to open and close it with Tab, or set `channel` to open it from a Switch.
4. Connect it to the game. A Button and a Toggle turn a channel on. A Slider changes the kept number with its name, and scripts read it with `world->kept("name")`. An **Entry** is a line that the player writes, such as a name. If its name is `hero`, write `{hero}` in a Text to show the words. The number `hero` is how many letters it has. The player moves the cursor with Left, Right, Home and End, and Ctrl+V pastes.
5. To show a number, write its name in braces in a text: `{coins}`, or `{setting.sound%}` for percent. `{coins|coin|coins}` writes the first word for 1, and the second for all other numbers. For a place in a race, write `{place}{place#|st|nd|rd|th}`: 1st, 2nd, 3rd, 4th.

- To make a list that scrolls, add an **Image** and set `scroll` to 1. Put the buttons and texts of the list below it, one under the other with `anchor_y` 0. What does not fit is cut at its edges. The mouse wheel, the arrow keys and the bar at its right side move the list. While you edit, all of the list shows.
- For a frame, a panel or a speech bubble of any size, give the **Image** a picture and set `border` to the width of its edge in pixels of the picture. The corners keep their size, the sides stretch along, and only the middle stretches both ways.
- For a bar of health, a tank or a heart that fills, write the name of a kept number in `filled_by` of an **Image**. `full` is the number at which all of the picture shows, and `filled` says if it begins at a side or in the middle, or goes around as a clock, for the time until an attack is ready. For a speedometer, choose **Around** and set `dial_from` to -135 and `dial_wide` to 270. Below 0, `dial_wide` goes against the clock. For a round one, use a round picture. Put a dark copy behind it for the empty part. While you edit, a bit more than half shows.
- For letters from a picture, such as those of a pixel art game, choose a `.fnt` file in the **Canvas**. All words below it use them. Programs that make fonts save such a file, for example BMFont and Hiero: choose **text** as its form, Unicode, and a PNG with a clear background. Keep the picture in the folder of the file. White letters take the color of the Text. The letters stay sharp at each size, and best when `size` is the height of a line in the picture, or two or three times that. Letters that the font does not have come from the normal font. The space between two letters is always the same (no kerning). If the file or its picture is damaged, the console says why, and the normal letters show.
- To put things in order, set `arrange` of the **Image** around them: 1 is one below the other, 2 is side by side, 3 is in columns. `gap` is the space between them. Things with `fill_x` or `fill_y` share the space that is left. `x` and `y` still move each one a little. Set `opacity` to 0 if you do not want to see the Image.
- Set `does` of a Button to begin the level again, to begin a new game or to quit. A Button with a `.level` file goes to that level.
- For a title screen, make a level with a menu in it and set it as the first level of the project. Set `title` of the Canvas to 1. The exported game then always begins there, and its menu has **Main menu**, which saves the game and goes back. An **Exit** to the title screen is the end of the game: its saved game goes away, and the next time it begins anew. Give the Button that begins the game the `.level` file, and set `game` to 1. It goes on with saved game 1, or begins it when there is none. For more games in one program, use `game` 2 and 3. A Text with `{saved 1|Continue|Begin}` says which of the two the Button does.
- Turn on `loading` of a Canvas for the screen that a game shows while a level loads. `{loading%}` in a text is how far it is. The quick way is **Game screen > Loading screen**. While you edit, it shows only when it is selected. Without one, the game shows "Powered by AQUA", see [Export](Export.md).
- Set `fade` of the Canvas to the seconds that the screen needs to come and to go.
- Set `stays` of the Canvas if a Button opens it. The Button turns the channel on for a moment, and the screen stays until something closes it.
- The names `setting.sound`, `setting.mouse`, `setting.view`, `setting.vibration` and `setting.language` are the player's own settings. The game saves them.
- The arrow keys or the left stick move the selection and change sliders. Enter or A clicks. Esc or B closes a menu that has a key or a channel.
- Without `menu`, a Canvas only shows things. Only the menu in front takes input. The game does not pause.
- While you edit, a menu shows only when it or a part of it is selected. Then the other screens do not show. To move a part, drag it in the picture, or change `x` and `y` in the Inspector. Its sides and its middle snap to those of the other parts, and a pink line shows where. Hold Ctrl to move it freely. A side that `fill_x` or `fill_y` fills does not move. A part that fills both sides, such as a background, cannot be dragged.

## Move a face

A glTF file can have shapes (morph targets, in Blender: shape keys), such as a smile or closed eyes. The example is the level `Faces` in `Projects/Examples`.

1. In Blender, make the shape keys and export the model as glTF with **Shape Keys** on. Bones are not necessary.
2. Import the file. Animate, Walk and StateGraph also play the shapes of a clip.
3. To set a shape without a clip, add **Shape** to the object at the top and choose the shape. Use one Shape for each.
4. To change it during the game, choose a `channel`, for example from a Press or a Switch.
5. In a script, call `world->shape(self, "smile", 1)` in each step. When the calls stop, the clip has the shape again.

- A Shape goes over the clip that plays, also in a cutscene. You see it during **Play**, not while you edit.
- If you imported a model with shapes before this version, import it again.

## Draw a state graph

A state graph chooses the clip of a character: stand, walk, run, jump, land. The example is the level `States` in `Projects/Examples`.

1. Select a character with clips. Open **Tools > State graph** and click **New state graph**. If the character has Walk, the graph begins with the same states.
2. Pull the dot of a state to a free place to make a new state, or to another state to make a way.
3. Select a state to choose its name, clip and speed. **As fast as it moves** keeps the feet on the ground. **Again and again** off: the clip plays one time.
   To mix clips by speed, click **Clip for another speed**, and give each clip the speed that fits its steps. 0 m/s is for standing. The state then goes from stand to walk to run without other states. The guard in the example does this.
   To mix clips by direction, give each clip a direction too: **For** is ahead and below 0 is back, and **To the right** is below 0 for left. For example, 2 and 0 for walk, -2 and 0 for walk back, 0 and 2 for a step to the right. The character then does not turn by itself in this state. For the player, set **look** of Avatar to **Where the player looks**.
4. Select the arrow of a way to choose when the character takes it. All conditions of one way must be true. For one or the other, make two ways.
5. Click **Play**. The state that plays has a yellow frame.

- Conditions: faster or slower than a speed, in the air, on the ground, goes up, falls, a channel is on or off, a kept number is at least or less than a value. In the air, goes up and falls are for the player's character.
- **Only at the end of the clip** starts the blend so that it ends with the clip. For a clip that repeats, it is the end of each round.
- **Any state** is for things that can always happen, such as a hit or a jump. Its ways come before the others.
- The first way in the list that can go wins. **Try this way first** moves it up.
- While a channel stays on, a way from **Any state** can go again after the state ends. Use a channel that goes off again.
- StateGraph does not run together with Walk or Animate. A Clip still plays over it, and a cutscene takes over.
- More characters can use the same file. Each finished change is saved at once.

## Animate a character

1. Import a glTF file with bones and clips. The object at the top gets the Animate component.
2. For a character that moves, remove Animate and add **Walk** to the object that moves, such as one with a Move component. If the feet slide, change `pace`. Walk does not turn a dynamic body. The `jump` clip only plays for an Avatar.
3. To blend between two clips without code, set `other` and `channel`. The other clip plays while a Switch has that channel on.
4. To add more states, such as a wave, a fall or a landing, add one **Clip** for each. Choose its `clip` and `when`.
   - The lowest active Clip in the list wins. When it ends, the clip of Walk or Animate continues.
   - **While a channel is on** needs a `channel`, for example from a Press or a Switch. Without `loop`, the channel only starts the clip, and the clip plays one time to its end.
   - To move only a part of the body, such as an arm that waves during a walk, choose its `bone`. Only the bones with keys in the clip move. Such a Clip also goes over one for the whole body. The example is the level `Wave` in `Projects/Examples`.
   - **Rises**, **Falls** and **Lands** need an Avatar on the same object. Lands plays one time, after more than 0.3 seconds in the air.
5. To choose clips in a script, remove Animate and call `world->animate(self, "walk")`. The engine blends from the clip that plays now. `world->clips(self)` gives the names. `world->cover(self, "wave")` in each step plays a clip over the others. `world->cover(self, "wave", .25f, 1, true, "r_arm")` does it for one arm, and `world->bones(self)` gives the names.
6. In your own program, draw the level that `Animations::shown` returns. It also hides the objects in `Components::hidden`.
