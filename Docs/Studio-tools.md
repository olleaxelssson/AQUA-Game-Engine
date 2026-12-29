# Studio tools

Start AQUA.exe from D:\Github\Engine. Open Settings in the project library or on the editor toolbar.

| Task | Control |
| --- | --- |
| Resize text, buttons and spacing | Settings → UI scale. Select 80%, 100%, 125% or 150%, or drag the slider. Press Ctrl+0 to restore 100%. Studio.scale stores the preference across projects. |
| Change graphics API | Select the renderer in Settings. Close Studio and launch it again. Studio.renderer stores the choice. Use AQUA.exe --d3d11 to override it if the driver fails. |
| Adjust the view | Settings controls the field of view, clipping planes and VSync. Use Perspective above the 3D view to look from above, the front or the right. **2D** shows a 3D level flat: drag with the right button to move, and use the wheel to zoom. These views use perspective, unless **2D** is on. Press F to center the selection. |
| Arrange panels | Drag tabs and panel borders. Use Ctrl+Space to maximize or restore the viewport. Tools → Reset layout restores the default dock positions. Use Ctrl+K to find commands on narrow screens. |
| Select many objects | Drag a box in the 3D view, from an empty place. It takes what is completely in it. Hold Ctrl to add to the selection. Ctrl+A selects all. |
| Work on a few objects | Press Shift+H to show only the selection, and again to show all. The scene does not change. H hides the selection in the scene itself. |
| Turn the view | Click an axis of the cube at the lower left, or drag the cube. The eye button hides it. |
| Rename an object | Press Ctrl+R, or right-click it and select **Rename**. |
| Go back many steps | Press Ctrl+H for the list of steps. Click one. |
| Edit what a character decides | Open **Tools > Brain**. See [Give a character a brain](Components.md#give-a-character-a-brain). |
| Find a setting | Write a part of its name in **Find a setting...** at the top of the Inspector. Enter goes to the next one. |
| See what you changed | A line at the left of a setting shows that it is not as at the start: grey when it differs from the default, bright when it differs from the prefab. |
| Give a scene the sky of its sun | Under **Lighting**, set **Sun direction** and **Haze**, and select **Real sky**. The sun, the zenith and the horizon get their colors from nature: red when the sun is low, pale with much haze. Command: `sky 3`. |
| Give a light the color of a real one | Right-click the name of a color. Select **Warmth**, then for example **Candle**, **Light bulb** or **Blue sky**. In a script: `warmth(2700)`. |
| Find a color that goes with another | Right-click the name of a color and select **Goes with it**. The five colors are as light as the first, but have another hue. |
| Put one setting back, or copy it | Right-click the name of the setting. This also works in **Scene**, **Lighting** and **Rendering**. Select **Reset to prefab**, **Reset to default**, **Copy** or **Paste**. The menu shows the value that you get. With many objects selected, all of them change. |
| Edit many objects that differ | Select them. A setting shows **-** where their values differ. Change it to give all of them the same value. |
| See what is selected | The selection has an orange line around it, also behind other objects, and not while the game plays. **Developer → Overlays → Outline of the selection** turns it off. |
| Put corner to corner | Select the Move tool. Hold V, drag a corner of the selection, and let go on a corner of another object. |
| Organize objects | Create a Group. Drag an object onto it in the hierarchy, or select the parent under Body and parent. The object stays where it is. To take it out, drag it below the last row or select Root. An object with a physics body cannot have a parent. If you add an object to a copy of a prefab, only that copy has it. Click Apply to prefab to give it to all copies. Expand and collapse branches with the arrow. Use the eye to change visibility. These edits change the saved objects and support Undo. |
| Transform an object | Use Q, W, E and R for selection, movement, rotation and scaling. Switch between Local and World for movement and rotation. Scale uses local axes. Click the step beside the magnet to edit increments. |
| Browse assets | The button at the right of the search box in the Project panel switches between a list and large pictures. The button with layers chooses the kinds of files and the size of the pictures. The star keeps folders. Click a folder in the path to go there. Drag a model into the viewport. Right-click a file and select Inspect dependencies. The Asset inspector shows the file, the objects of this level that use it, and the files that it uses. It also shows pending loads and failures. Click **Load changes** to load changed files again. |
| Choose a startup level | Save a level in the open project. Use File → Set as startup scene. The choice changes the .aqua-proj file. |
| Edit surfaces | Expand Material → PBR maps. Choose or drop a normal, packed metallic/roughness, occlusion or emission image. Edit the strengths and emissive color. The packed map uses green for roughness and blue for metallic. Save the scene to save linked material changes. |
| Give an animal, a toy or a carpet fur | Expand Material → Surface effects and set **Fur** to the length of the hairs in meters. Start with 0.02. The hairs have the color of the material. Fur costs much where it fills the picture, and nothing far away |
| Give a surface lacquer, velvet, brushed lines or depth | Expand Material → Surface effects. Hold the mouse over a slider to read what it does. **Uneven** is for things that stand still. **Depth** reads the height from the alpha of the normal map. With **From three sides**, the pictures come from the world, so do not use it on things that move. |
| See a level as a player with other graphics settings | Open **Performance** (F4) and expand **Graphics levels**. The levels are not saved with the scene. Command: `graphics_bloom 3`. |
| Edit lights and post-processing | Expand Lighting for sun, shadows, additional lights and the HDR environment. Rendering controls exposure, bloom, FXAA and ambient occlusion. Console → Profiler shows timing information. |
| Set collisions | Under Body and parent, give a root mesh a static or dynamic body. Select its collision shape. Set its layer and its 16-bit collision mask. Enable Trigger on static bodies for overlap events. Only static bodies support triggers. |
| Debug physics | Press Play. Open Tools → Physics debugger. Cast a ray from the camera toward the center of the view. Choose a layer or all layers, and click **Cast and select**. Rays ignore triggers. Select a dynamic body to apply a custom impulse. Pause and Step to inspect contact and trigger events. |
| Drive and edit traffic | Stop scene simulation. Open Tools → Highland driving. Use W/S to drive, A/D to steer and Space to brake. Edit daylight, trees, shadows and colors. Expand AI traffic to change a vehicle speed. This pauses driving. Press Drive to resume. The AI can adjust the speed again. |

## Make the editor your own

These choices are for you, not for the project. The files `Studio.theme`, `Studio.keys`, `Studio.favorites` and the folder `Studio.workspaces` beside AQUA keep them.

- **Colors:** open **Editor settings** (the sliders at the upper right). Choose a **Theme** (Night, Black, Grey, Light or Graphite) and an **Accent**. AQUA starts with Graphite and Azure.
- **Keys:** select **Window → Shortcut keys**. Click a key and press the new one. If another action has this key, that action loses it.
- **Workspaces:** click one of the tabs below the menus, such as **Animate**. To keep your own, arrange the panels, click **+** after the tabs, write a name and click **Save**. The **Window** menu has all workspaces.
- **Tools beside the 3D view:** the buttons at the left of the view open and close the tools that you use most. The **Tools** menu has all of them.
- **Notices:** new messages show for a moment at the lower right of the 3D view. Errors stay longer. Click one to close it. The eye button turns them off.

## See a game on other screens

1. Click **Perspective** above the 3D view and select **Screen shape**.
2. Choose a shape, such as 21:9 or a phone. The menus and the scores of the game take their places in it.
3. Choose **As the window** to go back.

## Animate an object

1. Select an object. Select **Tools → Animator** and click **Animate**. This makes an `.anim` file in the folder `Animations` and adds the component Animator.
2. Click the ruler to set the time. **Recording** is on, so each change in the 3D view with Move, Rotate or Scale makes a key at that time.
3. Drag a key to change its time. Click it to type its values, or to select how it goes to the next key: smooth, straight, a jump at the next key, a slow start, a slow end, a little too far and back, a bounce, a spring that swings around the place, or your own curve. For **Own curve**, drag the two blue points. Right-click the list to open the curve again. With **Smooth** the object stops at each key. To go through a key with one speed, select **Do not stop at this key** in the same list. It makes your own curves on both sides of the key.
4. Click **Play** in the panel to look at it. Click **Recording** to stop recording. The object keeps its own place in the scene.

- One file can move a group. Select an object inside the animated one: its keys go in the same file, and blue dots show the keys of the others. The file finds the objects by their names, so do not change a name after that.
- To select more keys, click them with Ctrl. Drag one to move them all. **Ctrl+C** and **Ctrl+V** copy them to the white line, and **Delete** removes them. One key must stay.
- Each change is saved in the file at once. The panel has its own Undo and Redo.
- The values in a key are relative to the object's place, so more objects can use one file. Drag the `.anim` file from the Project panel to the 3D view to give it to the selected object. A copy of an object uses the same file. When more objects of the scene use it, **Own copy** gives the selected object a file of its own.
- An object with a Dynamic body cannot have an Animator. The size of a collision shape does not change with the scale.
- The format is in Runtime/include/engine/keyframes.hpp. The curves are the easing functions of Robert Penner (BSD license). The code is our own.

## Use a map of TrenchBroom or Quake

You can build a level in the free editor [TrenchBroom](https://trenchbroom.github.io) and use it here.

1. Save the map as a `.map` file. The formats **Standard** and **Valve** of Quake work.
2. Drop the file on the 3D view, or use the import of models.

| In the map | In AQUA |
|---|---|
| Brushes | One **HandShape** with a Fixed body, so **Edit shape** can change it. Each texture has a material |
| Brushes of an entity such as `func_door` | An object of its own, with the `targetname` as its name |
| Brushes of a `trigger_` entity | A trigger: a box around them that nobody sees |
| Brushes with only the texture `clip` | A body that nobody sees |
| `info_player_start` | **Player start** |
| `light` | An object with a **Lamp** |
| Other entities | An empty object with their name |

32 units of the map are 1 meter. AQUA looks for the pictures in the folder of the map, and in a folder `textures` there or beside it. They must be `.png`, `.jpg` or `.tga` files with the name of the texture. A texture without a picture gets a color. Pictures lie straight on each face: their shift, turn and size do not come along. Curved surfaces stay out, and AQUA says so.

## Shape an object by hand

Make a house, a ramp or a crate without another program.

1. Right-click in the Hierarchy and select **3D object → Shape by hand**. For a box or a model of at most 5,000 triangles that is in the scene, add the component **HandShape** and press **Edit shape** in the Inspector.
2. Select **Corners**, **Edges** or **Faces**. Click one in the 3D view. **Ctrl** adds another one. Drag over an empty place to select all in a box. **All** selects all of them.
3. Drag the handles to move, turn or scale the selection. The magnet snaps, as for objects. Hold **Shift** with a face to pull out a new part.
4. Use a tool. **Step** is its size in meters.

| Tool | Select | Result |
|---|---|---|
| Pull out | Faces | New sides around them. With a step below 0 they go in, as for a room |
| Inset | Faces | A smaller face in each one |
| Bevel | Edges | A small face in place of a sharp edge |
| Cut ring | One edge | A cut around the shape, through the middle of the edge |
| Round | Nothing: it works on the whole shape | A round shape, with four times as many faces. Bevel an edge first to keep it sharper |
| Soften | Nothing: it works on the whole shape | As Round, but edges with a bend of more than 40 degrees stay: a cylinder gets rounder and keeps its flat ends. The command `shape soften 60` takes another angle |
| Bridge | Two faces, or two edges at holes | A tunnel through the shape, or a face between the edges |
| Fill | Edges of a hole | A face that closes it |
| Join | Corners, or an edge | All of them become one corner, in their middle |
| Smooth, Flat | Faces | How light goes over their edges |

**Delete** takes away faces and leaves a hole. For a corner or an edge, the faces around it become one. **Ctrl+Z** takes back one tool. **Material** gives the selected faces a material of their own: it is an object inside the shape. **Done** or **Esc** ends.

A tool that would leave a shape with faults does nothing, and AQUA says why. To write the shape for other programs, press **…** beside the name in the Inspector, then **Save as GLB...**. A shape with a dynamic body falls as the hull around it.

## Place objects on any surface

1. Make the object one time, for example a stone. It must not be inside another object.
2. Select **Tools → Place objects** and choose the object.
3. Set the size of the brush, the space between the copies and their sizes.
4. Hold the left mouse button in the 3D view. Copies stand on the ground, on walls and on other objects.
5. To remove copies, hold **Shift** too. One stroke is one step for Undo.

- **Lean with the surface** turns each copy with a slope or a wall. Set it off for trees.
- The copies have the name of the object with **copy** after it. The brush finds them by this name.
- For thousands of plants on a terrain, use the brush **Plant** in **Tools → Terrain**. Those cost much less.
- The command is `place <object> <x> <y> <z> <radius> <tries>`.

## Use the clips of another character

1. Import both characters. Their bones must have the same names. Capital letters, spaces and a prefix such as `mixamorig:` do not matter.
2. Select the character that needs the clips. Give it the component **Animate**.
3. Click **Clips of another character...** and choose the file of the other one.

The clips appear in the list of **Animate**, **Walk** and the State graph. They are in a file beside the character, such as `hero.glb.clips`. Keep the two files together. AQUA moves and exports both. Undo does not remove the clips: delete the file to do that. The command is `borrow <file>`.

The file can also be motion capture in a **.bvh** file. It has bones and one clip, but no mesh, so do not import it: do only steps 2 and 3. The clip gets the name of the file. AQUA reads a T-pose or arms that hang down as the rest pose. The clip starts at the place of your character, and its steps fit the length of the legs.

## Make a clip for a character

1. Select an imported character and open **Tools → Clip maker**, or press **Make clips by hand** in the Inspector.
2. Press **New clip**, or select a clip. A clip of the model itself stays as it is: you get a copy with fewer keys, with `_own` in its name.
3. Click the ruler to select a time.
4. Click a dot in the 3D view. Blue-green dots are bones, and yellow dots are the ends of the last bones.
   - **W**: pull it. A hand, a foot or the end of an arm takes its limb along. The hips move the figure, and with **Feet stay** the legs bend.
   - **E**: turn it, with all that is below it.
5. Each change sets a key at the white line. Drag a key to another time, and press **Delete** to remove it.

**Copy** and **Paste** take a pose to another time, also to another clip of the same character. **Mirror** exchanges left and right. **Poses near** shows the bones at the key before (blue) and after (green). If the last pose is the same as the first, the clip goes around without a stop.

Each change is saved at once, in the file `<model>.clips` beside the model. The model file does not change. The components Animate, Clip and Walk and the state graph find the clip after those of the model. **Clips of another character** also takes these clips.

## Draw pixel art

1. Select **Tools → Pixel art**. Select 8, 16, 32 or 64 pixels and click **New**. This makes a PNG file in the folder `Pictures`.
2. Draw with **Pencil**, **Eraser** and **Fill**. **Pick**, or a click with Alt, takes a color from the picture. **Mirror** draws the same on the other side. The right mouse button makes pixels clear.
3. Click **Add to scene** to make an object: each pixel becomes a small block, and clear pixels are left out. Click **Use on selected object** to use the picture as a texture.

- Each stroke is saved at once, and the scene shows it after about a second.
- To change a picture that you have, right-click it in the Project panel and select **Edit pixels**. It can have 64 × 64 pixels at most. A picture that is not a PNG opens as a new PNG copy.

For the Developer menu, walk mode, fog and the cutscene editor, see [Studio-developer.md](Studio-developer.md).

## Make a sound

1. Select **Tools → Sound maker**.
2. Click a kind, such as **Coin**, **Laser** or **Thunder**. Each click makes another one.
3. Click **A little different**, or move the sliders. The sound plays when you let go.
4. Type a name. Click **Save and use on the selected object**, or **Save**. This makes a WAV file in the folder `Audio`.

For a sound of nature, open the list **Steps, animals, weather, tools...**. It has steps on seven grounds, landings, digging, ten animals, wind, waves, crickets, a campfire, calm music and more. **A little different** gives the next variant. Use some variants of a step, so that a walk does not sound like a machine.

The method is that of sfxr by Tomas Pettersson (MIT license). The code is our own (`engine/make.hpp`).

## Make a texture

1. Select **Tools → Texture maker**. Choose bricks, tiles, planks, cobbles or plaster. **Bend** makes the lines crooked, as in a wall made by hand.
2. Move the sliders. The picture shows the texture two times across and two times down, so that you can see that it has no seam.
3. Type a name. Click **Save and use on the selection**, or **Save**. This makes a material and its three pictures in the folder `Materials`: color, normals and roughness.

## Change a sound or a texture again

1. In **Project**, right-click the file and select **Open in its maker**. You can also click **Open...** in the maker.
2. Move the sliders.
3. Click **Save over**. Everything that uses the file gets the change.

The numbers are in the `.meta` file beside it, so they go along when you move the file in AQUA. A file from before this version, or from another program, has none.

## Check that a level still goes the same way

1. Save the scene. Open **Developer → Recorded play**.
2. Type a name and click **Record**. Play the scene from its start.
3. Click **Stop and save**. This makes a file in the folder `Playtests` of the project.
4. After a change, click **Check** or **Check all**. AQUA plays the scene again with the same keys, faster than you did. It says when the player is at another place, or when a kept number is different at the end. The checks run in the background, some at once, and you can go on.

- The commands are `playtest record`, `playtest stop` and `playtest check`.
- A recording is at most ten minutes. It ends when the player goes to another level.
- Clicks in menus are recorded, and regions load as in the game. A click that walks (ClickToWalkComponent) is recorded as the way that the player went. Other clicks in the scene are recorded for scripts that use the mouse, such as SurveyComponent. A scene with a second player cannot be recorded.
- A script that takes numbers by chance goes the same way with `any(low, high)`. With `rand` or a clock it does not.

## Import FBX

Drop an `.fbx` file into the 3D view or the Project panel, as a glTF file. Meshes, materials, pictures, bones and clips come along. It must be a binary file of version 7.1 to 7.7, as Blender and most stores make. Lights, cameras and face shapes of the file do not come along.

Older glTF files say how much a material shines, and in which color, and not how much of a metal it is (`KHR_materials_pbrSpecularGlossiness`). AQUA changes these materials and their pictures to its own kind. The files stay as they are.

## Make an own surface

1. Select an object, then **Tools → Surface** and **New surface**.
2. Click **Box** to add a box, and pull a line from the point at its right to an input of another box.
3. The box **Surface** has the inputs that count: color, glow, holes and others. An input without a line uses the number of the material.
4. The picture shows the result at once. **Put it on the object** uses it.

A box **Changing number** is a number that a script or the component **SurfaceNumberComponent** can change while the game plays. A graph has the five pictures of the material and none of its own.

## Use parts of another project

**Tools → Packages** takes prefabs, levels and scripts to another project, with all that they need. See [Packages.md](Packages.md).

## Make an effect

**Tools → Effect** makes fire, smoke and explosions from many parts. See [Effects.md](Effects.md).

## Mix the sounds

**Tools → Mixer** has a strip for effects, music, voices and surroundings, with volume, dullness, echo and a limit. Play the scene to hear a change and to see the meters. A change stays after Stop. See [Sound.md](Sound.md).

## Look back while playing

AQUA keeps the last part of play. Stop the time with **Pause**, open **Tools → Look back**, and drag the bar to see the scene as it was. The window has the values of the scripts of the selected object. **Now** goes back to the present. Particles, the shapes of ropes and cloth, the sun and screen texts are not kept.

## See what a frame does

**Developer → Timeline** shows the work of each thread as bars. Click a frame above to see it. **Hold** keeps the frames. **Save** writes `timeline.json` for [ui.perfetto.dev](https://ui.perfetto.dev) or `chrome://tracing`. The page **Memory** lists what uses memory, and how much. The commands are `timeline [file]` and `memory [rows]`.

## Make a tool of your own

1. Open **Tools → Own tools**, write a name and click **Make**. AQUA writes a C++ file in `GameScripts/Tools` and opens it.
2. Change the file and save it. AQUA builds it, and the tool's window opens from the same menu, from Ctrl+K and with the command `tool`.

A change by a tool is one step of undo. A tool with a fault stops, and AQUA goes on. Exported games do not have tools. Look at `RingOfCopiesTool.cpp` for an example.

## Compare and join two versions of a level

**Find anything → Compare scenes** shows what is different in another file, object by object. Click a row to select the object. You can take over one object or join both versions. In a Git project, the same window can teach Git to join levels: a change of an object on one side and of another on the other side then need no hand.

## Save objects for Blender and other programs

1. Select one or more objects.
2. In the Inspector, open the menu beside the name and select **Save as GLB...**.

The file has the shapes, the materials, the pictures and the groups of the selection and all in it. Roads, buildings, blends and terrain are in it as they look. A **Lamp** and a **Camera** are in it too. A character has its bones, its shapes and its clips. Clips of an Animator or a StateGraph, hidden objects, sounds and other components are not in it. A terrain has the look of its first layer. The command is `glb <file>`.

## Print an object on a 3D printer

1. Select one or more objects.
2. In the Inspector, open the menu beside the name and select **Save for a 3D printer...**. The command is `stl <file>`.
3. Read the message. It gives the size in millimeters. If it says that edges are open, close the holes of the shape first.

The file is an STL file in the size of the game: 1 m is 1000 mm. Make it smaller in the program of the printer. It has no colors, and characters are not in it.

## Save and return

Use **Save road** before switching projects or quitting. Highland saves its own Highland.scene in the active project folder, or the engine folder when no project is open. **Back to AQUA** returns to the level tabs. The driving workspace runs the existing procedural road and traffic simulation. Road geometry and vehicles are not ordinary .level objects.

Use **Save** for level changes. UI scale and the renderer preference persist independently. Post-processing and fog are saved in the level. Camera settings and VSync are session controls. Low-level systems such as jobs, GPU allocation and frame-graph scheduling run automatically.

## Verification

Scripts/TestStudio.ps1 exercises the editor in an isolated folder. It checks scale after relaunch, a Highland save and return, ray hits, contacts, and prior project, asset, tab and editing workflows. The core suite covers the runtime and graphics backends. Screenshots of Highland after entering from a level were inspected on Direct3D 11, Vulkan and OpenGL. The UI was checked at 1280 × 720 and 960 × 600. At high scale on small displays, scroll or widen panels to reach all controls.
