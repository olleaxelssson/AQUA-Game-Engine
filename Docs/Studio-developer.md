# Studio developer tools and cutscenes

Start AQUA.exe and open a project. The **Developer** button is in the top bar. The cutscene editor is in **Tools**.

## Developer menu

| Task | Control |
| --- | --- |
| Run commands | Press **F2**. Type **help** and press Enter. While you type, a list shows the commands that fit, with their values and what they do, and then the words that a command takes. Tab completes, or click a row. Up and Down show earlier commands. |
| Measure the frame | Press **F4**. The panel shows frame and GPU time, the waits of the main and render threads, the GPU time of each pass and the CPU sections. Turn VSync off to find the limit. If the main thread waits and GPU time is near the frame time, the graphics card is the limit. If the render thread waits and GPU time is far below the frame time, the CPU is the limit. **Record 600 frames** writes Studio.performance.csv in the engine folder. |
| Find problems in a scene | Select **Scene report**. Click a problem to select its object. The report lists missing files, assets that did not load, duplicates in one place, empty groups and the triangles of each model. |
| See one input of the lighting | Select **Render view**: base color, normals, roughness, metallic, occlusion, clay, shadow cascades, depth or wireframe. A label in the view shows the active mode. |
| See hidden things | Select **Overlays**: floor grid, colliders, bounding boxes, regions, lights and names. Overlays draw on top of the scene. |
| Slow the simulation down | Select **Simulation speed**. |
| Walk through the scene | Select **Walk in scene**. Use W, A, S and D. Hold the right button to look. Shift runs and Space jumps. E uses and the left button attacks, for objects with a Press. Q, R and C do what Dash, Reload and Crouch do in a game. Esc stops. Set the floor's body to Static first. |
| Take a picture | Select **Take screenshot**. The file goes to the Screenshots folder in the engine folder. |

Type a setting name to read it, or a name and a value to change it, for example `fog 0.02`. Changes to the scene support Undo. To run the same commands again, write them in a text file and type `run file.txt`. Studio also runs a file at start: `AQUA.exe --run file.txt`. A file stops at its first error.

## Move and arrange

| Task | Control |
| --- | --- |
| Fly | Hold the right mouse button in the view. Use W, A, S and D, and Q and E for down and up. Shift is faster. |
| Copy between scenes | Press Ctrl+C. Change to another tab. Press Ctrl+V. |
| Put objects on the floor | Select them and press End. |
| Line objects up | Select them and select **Arrange**. **Align** moves them to the last one you clicked. **Align low sides** and **Align high sides** use the edges of the objects: with **Y**, small and large objects stand on one floor. **Equal gaps** leaves the same empty space between objects of different sizes. **Space evenly** makes equal steps. The commands `align x`, `align y low`, `spread x gaps` and `spread x` do the same. |
| Make a row | Select **Arrange**. Set Copies and Step. Click Repeat. |

## Collision shapes

Select an object with a body. In **Body and parent**, select its shape below the body type.

| Shape | Use |
| --- | --- |
| Automatic shape | A ball for a sphere, a box around all other models. |
| Box, Sphere, Capsule | Simple shapes around the model. The capsule follows the longest side. |
| Convex hull | Wraps the model tightly but closes hollows. Use it for moving objects with an irregular form. |
| Exact mesh | Follows each triangle. Use it for arches, rooms and caves. The body must be Static and not a trigger. |

To see the shapes, select **Developer → Overlays → Colliders**. To set the shape of many objects, select them and run `collider hull` in the command line. An older build of Studio cannot open a level that uses these shapes.

## Joints

A joint holds a Dynamic object to another body or to the world. Doors, bridges, drawers and hanging lamps need them.

1. Select the object. In **Body and parent**, set its body to **Dynamic**.
2. Expand **Joints** and click **Add joint**.
3. Select the type and the other body. Without another body, the joint holds the object in the world.
4. Set the anchor. It is a point in the model: a box reaches from -0.5 to 0.5, so -0.5, 0, 0 is its left edge.
5. Press Play.

| Type | Movement |
| --- | --- |
| Weld | None. |
| Ball | Turns freely around the anchor. |
| Hinge | Turns around the axis. Limits are in degrees from the start pose. |
| Slider | Moves along the axis. Limits are in meters from the start pose. |
| Rope | Stays within the length of the rope. The three numbers go from the anchor to the other end. |

Joints of the selected object show in yellow. **Developer → Overlays → Joints** shows all of them. An arc shows the limits of a hinge.

- Two joined bodies pass through each other.
- For a motor, a spring or a joint that breaks, add the component **Motor**, **Spring** or **Break** to the same object. See [Components.md](Components.md).
- To change a **Configurable** joint during play, add the component **JointDrive**. In a script: `world->physics().jointDrive(self, 1, JointAxis::Drive::Position, 1.5f, 1000)`. The number of the axis is 0 to 2 for x, y and z, and 3 to 5 for around them. A heavy object hangs a little below its place, because the drive is a spring: more `bounces` makes it stiffer.
- A bridge needs a joint from each plank to the one before it. The last plank needs a second joint to the far post.
- If you delete the other body or remove its body setting, the joint is removed. Undo restores it.
- A prefab keeps only its joints to the world.

Commands: `joint hinge "Far post" -0.5 0 0`, `joint rope world`, `unjoint` and `body dynamic`. Names with spaces need quotation marks. An older build of Studio cannot open a level with joints.

## Components

A component gives an object behaviour in Play, such as a lift or a switch. Select the object and click **Add component** in the Inspector. The same list makes a new C++ script. See [Components.md](Components.md).

Commands: `component Move y 3 channel 1` adds a component to the selection or changes its fields. `uncomponent Move` removes it. `script Bounce` makes a script and adds it.

## Fog and look

Expand **Rendering** in the Inspector. Exposure, bloom, FXAA, ambient occlusion and fog are saved in the level and support Undo. A level with default values has no extra data. Older levels load with the default values. A build of Studio from before this change cannot open a level with other values.

## Cutscene editor

A cutscene is a `.sequence` text file. The format is in Runtime/include/engine/sequence.hpp.

1. Open **Tools → Cutscene editor**. Click **New cutscene**, or double-click a `.sequence` file in the Project panel. A new cutscene starts from the current view.
2. Move the view. Click the ruler to set the time. Click **+ Camera** to add a shot there.
3. Select the shot. To make the camera travel, select **Move from the last view**. **Set from view** stores the current view in it.
4. Type an actor name and click **Actor mark**. An object at the top level of the scene with the same name moves with the marks in the preview. If the object has bones, it plays the clip that the mark names.
5. Add speech, fades and events. Drag an entry to change its time. Press Delete to remove it.
   - A fade says how the black comes and goes from the fade before it: **All at once**, **As a circle** that closes and opens, **From a side**, or **In strips** like blinds. **Around** gives the circle an object to close on, such as the face of a hero. **Comes from** is the side of the other two. In the file: `fade 2 1 circle on "Hero"` and `fade 2 1 sweep from right`.
   - Hold Ctrl and click to select more entries. Drag one of them to move all.
   - Press Ctrl+C to copy the selected entries. Click the ruler and press Ctrl+V: the first one goes to the white line.
6. Click **Play** to look through the camera. Clear **Preview** to see the camera path and the actors in the scene.
7. Click **Save**. Studio checks that the file loads again before it replaces the old one. Comments stay in the file. Rows are written in order of time.

The cutscene has its own Undo and Redo, separate from the scene. To play it in the game, see **Play a cutscene in the game** in [Components.md](Components.md).

A camera has two more settings:

- **Holds on to** an object or **Player**. **Looks at it**: the camera stays and turns. **Goes along with it**: the camera moves too. **Goes along and turns**: it is fixed to the object, such as in a car.
- **Blur**, for what is nearer or farther away than the point that the camera looks at.

## Film recorded play

You play once. After that you film the same play from any side, with cuts and slow motion.

1. Save the scene. Open **Developer → Recorded play**, click **Record**, play, and click **Stop and save**.
2. Open **Tools → Cutscene editor** and click **New cutscene**. Click **Recorded play**. The film uses the newest recording of this scene and gets its length.
3. In **Player shows as**, select an object that stands where the player is. It can be hidden in the scene. If it has clips with idle, walk or run in their names, they play. Its pivot must be at its feet.
4. Click the ruler to go to a moment. Clear **Preview** to fly around in the play. Click **+ Camera** to film it from there.
5. Click **+ Speed** to change the speed from the white line on. Below 1 is slow motion. At 0 the play stands still. The sound goes with the speed.
6. Click the green bar **Play** to change the recording, the second that it begins at, and the figure. **Film to the end of the play** gives the film the length that it needs.
7. Save. Click the camera button to make the movie. Command: `movie <file.sequence>`.

- A film has one recording and no marks or events, because the play has its own. A game cannot show a film: make a movie of it.
- The text and buttons of the game do not show through a camera of the film. Before the first shot, the film shows what the player saw.
- The preview shows objects and clips. Particles, lamps that scripts change and sound are only in the movie.
- After a change of the scene, the preview plays the recording again. If the play then goes another way, record it again.

## Verification

Run Scripts/TestDeveloper.ps1. It operates the panels with clicks and keys in an isolated folder, then compares render views on Direct3D 11, Vulkan and OpenGL.

## Terrain

Use **Tools → Terrain** to add, sculpt and paint ground. See [Terrain.md](Terrain.md).

## Detail at a distance

Use `detail` and `impostor` to control how far objects are drawn. See [Distance-detail.md](Distance-detail.md).

## Crash reports

When AQUA stops by a fault, it writes two files in the folder `Crashes`, next to `AQUA.exe`: a text file with the fault, the calls that led to it and the end of the log, and a `.dmp` file. Open the `.dmp` file in Visual Studio to see the line. An exported game writes them next to its saved progress. The newest 10 stay. The name has the time and the number of the process, so two windows that stop at once leave a report each. Nothing is sent. The text file also tells what the program was doing, for example `Main was in: Frame > Components > DoorHingeComponent`: a crash in a script names the script. A fault of the graphics driver and a call of `abort` leave a report too. The commands `crash` and `crash abort` try it: save first.
