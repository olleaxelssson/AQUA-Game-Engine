# The next 15 big steps

Written 2026-12-26, after log entry 145. [ROADMAP.md](ROADMAP.md) has the status of every engine system. This document has the direction from here: 15 large steps, in the order to build them, each with its evidence, its work, its risks and the check that says it is done. The status table below changes as the steps are built.

## Where the project stands

AQUA is a C++20 game engine with an editor (`AQUA.exe`), a program for exported games (`Player`), and about 63,000 lines of its own code. It is made for one person who makes 2D and 3D games on Windows without a team, and who shows the work in videos. (The audience is an assumption, from the project notes and the games that exist.)

**Strong.** Rendering (PBR, bounced light, area lights, glass, four graphics APIs), physics (Jolt), world building (terrain, roads, buildings, water, Scatter), characters that decide, stories, menus, 2D, recorded play that is checked again, network play for four, export to one folder. All 14 engine tests and 11 editor scripts passed on 2026-12-26.

**Weak.** These are facts from the code, not opinions:

| Weakness | Evidence |
|---|---|
| Things in a level know each other by name only. A new name breaks the link | `Components::find`, 47 script files use `world->find`; log entry 145, Limits |
| Two versions of a level cannot be joined | A `.level` file has objects by number (`Runtime/src/assets.cpp`, parents, `JOINTS`, `COMPONENTS`); no merge code exists |
| A project cannot be checked or exported without opening the editor by hand | `Studio/main.cpp` has `--run` and test switches, but no build command with a report and an exit code |
| No FBX, the usual file for bought characters | No match for "fbx" in `Runtime/` or `Studio/` |
| The look of a surface is fixed: 15 numbers and 5 pictures | `Material` in `Runtime/include/engine/studio.hpp`; no user shaders |
| The editor cannot be extended | `ComponentType` adds components, but nothing adds a window or a command |
| Music is one looped file. Groups of sounds only have volume and dullness | `Sounds::Data::Voice` and `groups` in `Runtime/src/audio.cpp` |
| 16 lights for one thing, chosen on the CPU for each draw. One large floor under 40 lamps shows 16 | `mostShine = 16`, `shineOn` in `Runtime/src/lighting.cpp` |
| The scene is always drawn at full size. The graphics card is the limit in the benchmark | Log entry 143; `Lighting::render` has one size |
| 16,384 particles at most, moved on the CPU | `Lighting::mostParticles`, `Emitter` in `component.hpp` |
| One terrain has at most 256 x 256 cells | `Runtime/src/terrain.cpp:21` |
| A fault in play can be seen only while it happens | No record of past steps in the editor |
| Times are totals for each name. No timeline, no memory | `ProfileSample` in `Runtime/include/engine/log.hpp` |
| Menus are silent for a player who cannot see them | No speech code in the repository |
| Players cannot add levels to a finished game, and an update is the whole game again | `openPack` opens one pack |

## Direction

The engine already has breadth. The next gains are in four areas, and the phases follow them:

- **A. Projects that hold together.** Safe names, safe joining of work, and a check that needs no hands. All later steps get tested by it.
- **B. Larger and faster scenes.** Many lights, more frames, many particles, large land.
- **C. More ways to make things.** Characters from other programs, own surfaces, own tools, music that follows the game.
- **D. From a fault to a finished game.** See what went wrong and what costs time, reach more players, and let a game live on after its release.

## Overview

Size: **M** is the smallest here, about one new engine file with a panel. **L** touches engine, editor and exported games. **XL** also changes shaders or file formats on all four graphics APIs.

| # | Step | Phase | Size | Needs | Status |
|---|---|---|---|---|---|
| 1 | Links that survive a new name | A | L | none | Done |
| 2 | Compare and join levels | A | L | 1 | Done |
| 3 | Check and build a project with one command | A | M | 1 | Done |
| 4 | Hundreds of lights in one place | B | XL | none | Done |
| 5 | A smaller picture that looks like a large one | B | XL | none | Done |
| 6 | A hundred thousand particles | B | L | none | Done |
| 7 | Land of many kilometers | B | L | none | Done |
| 8 | Characters and models from FBX | C | XL | none | Done |
| 9 | Own surfaces: a graph that makes shaders | C | XL | 4, both change the lit shader | Done |
| 10 | Own tools in the editor | C | L | none | Done |
| 11 | Music that follows the game, and a mixer | C | L | none | Done |
| 12 | Look back in time while playing | D | L | none | Done |
| 13 | A timeline of each frame, and memory | D | M | none | Done |
| 14 | Menus that speak | D | M | none | Done |
| 15 | Patches and mods | D | L | 3 | Done |

The steps are built in the order of the table. No step needs a later one.

---

## Phase A. Projects that hold together

### 1. Links that survive a new name

**Outcome.** You give an object another name, and everything in the level that points at it goes on working. Every object also has a number that never changes.

**Why it matters.** Monitor, Driver, HandReach, Agent, Scatter, Camera, Brain parts and 47 script files find objects by name. The log of the last round lists this as a known limit, and it fails silently in play. Joining two versions of a level (step 2) needs to know that two objects are the same one, also after a move in the list.

**Work.**
- `Object::id`: a random 64-bit number, made when missing, kept by undo, tabs and saving, and new for each copy. An optional `IDS` section in the level file, so older levels load without a change.
- A list of which component types hold names of objects in their text, beside `Field::Kind::Object`.
- `renameObject(level, object, name)`, which changes all of them in the level. Only when no other object keeps the old name.
- The Inspector and the console use it, and undo takes both back in one step. A notice says how many links followed.

**Risks and open questions.** A name can stand for more objects on purpose (all "Coin"). Then the links must stay. Files outside the level (`.brain`, `.story`, `.sequence`) can be shared by levels, so the step reports them but does not change them. Names inside C++ scripts cannot be followed.

**Done when.** A test renames objects that a Monitor, a Driver, a Camera, a HandReach and an object field point at, and all still work after saving and loading. A name used twice leaves the links alone. Ids stay the same after save, load, undo and reorder, and copies have new ones. An old level loads, and gets ids at its next save.

### 2. Compare and join levels

**Outcome.** AQUA shows what differs between two versions of a level, object by object, and joins two versions that began from the same one. Git can use it.

**Why it matters.** Unity has [Smart Merge](https://docs.unity3d.com/Manual/SmartMerge.html) for this because line-by-line joining breaks scene files. AQUA's files are worse for it: a new object in the middle changes the numbers of all later ones. With backups, autosaves and branches, a person alone needs this too.

**Work.**
- `compareLevels(a, b)`: added, removed and changed objects by id, with the names of the changed fields, and changes of the level itself (sun, sky, look).
- `mergeLevels(base, ours, theirs)`: takes each change of one side, field by field. Where both changed the same field, ours stays and the conflict is listed.
- `AQUA.exe --merge base ours theirs output` for Git, with an exit code, and a button that sets this up for the project's repository.
- A window **Compare with a file** with the differences. A click selects the object, and one object can be taken over.

**Risks and open questions.** Levels without ids (before step 1) must be matched by name and place in the tree. Objects refer to each other, so parents, joints and plants must be mapped after the join. Terrain is one value: if both sides changed it, one side wins.

**Done when.** A test joins two edits of one level (a moved object and a new one on one side; a removed one, another color and a changed component on the other), and the result validates and has all of them. Same-field conflicts are listed. `git merge` joins two branches of a real repository without a hand on it.

### 3. Check and build a project with one command

**Outcome.** `AQUA.exe --build <project>` checks every level, plays the recordings, exports the game, writes a report and ends with 0 or 1. The same check is a window in the editor.

**Why it matters.** Godot has [export from the command line](https://docs.godotengine.org/en/stable/tutorials/editor/command_line_tutorial.html), and that is how people build on a server or each night. AQUA has all the parts (`packLevels`, `exportGame`, `engine/playtest.hpp`), but only a person at the editor can start them, and a missing sound or a wrong name appears first in the finished game. **Scene report** (`Studio/developer.inl`) looks at the one scene that is open: its models, pictures and empty groups. It does not see other levels, links, exits or scripts.

**Work.**
- `checkProject(project)` in the engine: all levels load, all files exist, component types are known, `componentProblem` is empty, links by name lead somewhere (uses the list from step 1), exits lead to levels, the start level exists.
- The command line: `--build`, `--out`, `--report` (text, and JUnit XML that build servers read), `--no-play`.
- A window **Check the project** with a click to the object of each problem.

**Risks and open questions.** The export needs the graphics device only for icons and pictures; the command still opens a hidden window. Recordings take time, so they run some at once as today.

**Done when.** A script builds the example project to a game that starts, breaks a copy of it in five ways (missing file, unknown component, dead link, dead exit, broken level) and finds all five in the report with exit code 1.

---

## Phase B. Larger and faster scenes

### 4. Hundreds of lights in one place

**Outcome.** A city street or a hall with 500 lamps, where every surface shows each lamp that reaches it, at a cost that depends on the lamps near each pixel.

**Why it matters.** Each draw takes the 16 strongest of 128 lights. A long floor or road is one draw, so lamps go missing on it, and equal things in one instanced draw share one choice. [Clustered shading](https://research.chalmers.se/en/publication/161725) (Olsson, Billeter and Assarsson, 2012) solved this, and the large engines use it.

**Work.**
- Divide the view into blocks (screen tiles and depth slices). A job puts each light into the blocks it reaches.
- Light data and lists in textures, read by the lit shaders of all APIs. The limit for a picture goes from 128 to 1,024, and from 16 for a thing to 64 for a block.
- The same for plants, grass, terrain, particles, glass and mist.
- The old way stays for `Lighting::draw`, which has no depth range of its own.

**Risks and open questions.** Texture slots are nearly used up in the lit shader. Scenes with few lights must not get slower. Shadows stay with the nearest lamps, as today.

**Done when.** A GPU test with 300 lamps over one floor finds light under each of them, on four APIs. With 16 lamps or fewer the picture is the same as before. Canopy is at most 3 % slower. A scene with 500 lamps has a measured time in the log.

### 5. A smaller picture that looks like a large one

**Outcome.** The scene is drawn with fewer pixels and brought to full size from several pictures. In a game, the size follows the graphics card so that the frame rate holds.

**Why it matters.** The graphics card is the limit in all four scenes of the benchmark (log entry 143), and the user has asked for more frames many times. [Unreal](https://dev.epicgames.com/documentation/en-us/unreal-engine/dynamic-resolution-in-unreal-engine) states that cost follows the number of pixels, and hides changes of the size with its temporal upscaling. The engine already has what that needs: `PostSettings::steady` with moving things and a history.

**Work.**
- A scale from 50 to 100 % for all passes before the last ones, with a shift of less than a pixel in each picture.
- Bringing it to full size from the history: weights by the distance to the sample, limits from the neighbors, sharper edges.
- A controller that reads the time of the graphics card and changes the scale slowly, between limits.
- Settings in games and in AQUA: Off, Quality, Balanced, Fast, and **Hold the frame rate**.

**Risks and open questions.** Thin things can shimmer and fast ones can leave a trail. Texture detail must follow the final size. Mirrors, monitors and split screen have histories of their own.

**Done when.** At 67 %, a still scene differs from the full picture by less than half as much as plain stretching does (measured in a GPU test on four APIs). Canopy at 1440p is at least 25 % faster at Balanced. The controller holds a target in a test with made-up times and does not swing.

### 6. A hundred thousand particles

**Outcome.** Snowstorms, sparks, swarms and magic with 100,000 particles, moved by the graphics card.

**Why it matters.** 16,384 is the limit for a whole picture, and more are dropped. Unity has VFX Graph and Unreal Niagara for this.

**Work.**
- A choice in the component Particles: moved by the graphics card. The state is in textures and moves in a pass, which works on all four APIs without compute shaders.
- Birth, life, gravity, drag, wind, swirl, and hitting what the depth picture shows.
- Drawing without reading back to the CPU. The same colors, sizes, pictures and glow as today.

**Risks and open questions.** OpenGL here is version 3.3, so compute shaders are not certain. These particles cannot be sorted and cannot tell a script where they are. Light on them comes from one place for all.

**Done when.** A GPU test follows known particles for 60 steps against the formula, on four APIs. 100,000 particles cost less than 2 ms on the computer of the user. Existing effects look the same as before.

### 7. Land of many kilometers

**Outcome.** One terrain with up to 2,048 x 2,048 cells: 4 km with a point every 2 m, that can be painted, walked on, saved and exported.

**Why it matters.** 256 x 256 cells is the limit. With 2 m cells that is 512 m, which a car crosses in 15 seconds. The forest already had to choose between detail for its stream and size (log entry 142).

**Work.**
- 512, 1,024 and 2,048 cells in the file, in a packed form, since the text form would have tens of megabytes.
- Drawing in tiles by distance, uploading only tiles that changed, and textures of the ground weights in parts.
- Physics, walking map, plants, weather and undo without copies of the whole field for each stroke.

**Risks and open questions.** Undo keeps whole terrains today. Navigation for the whole land is too slow, so it stays with the box that the user sets. Old levels must load, and small ones should keep their form.

**Done when.** A level with 2,048 cells loads in under 3 seconds, saves and loads without a changed height, a stroke of the brush takes under 30 ms, a walker crosses it, and it draws in under 3 ms at 1080p on the computer of the user.

---

## Phase C. More ways to make things

### 8. Characters and models from FBX

**Outcome.** An `.fbx` file from a store or from Blender comes in as easily as a `.glb`: meshes, materials, pictures, bones and clips.

**Why it matters.** Most ready characters and motion libraries give FBX. Today the user must convert each file in Blender first. The log lists "clips of real Mixamo files" as never checked.

**Work.**
- A reader for binary FBX 7.1 to 7.7 (32-bit and 64-bit records, packed arrays with miniz, which the engine already has), written from the [public notes of the Blender developers](https://code.blender.org/2013/08/fbx-binary-file-format-specification/). No new library.
- Geometry with polygons of any size, normals, two ways of indexing, and one mesh for each material. Units and axes to meters and Y up. Pivots and pre-rotation.
- Skins, clips from curves, embedded pictures.
- It goes into the same place as glTF, so previews, colliders, StateGraph and export work without a change.

**Risks and open questions.** The format has no public standard. The check is against Blender, which is installed here. The text form of FBX and shapes (morphs) are not part of it. Real files from Mixamo need a login, so only the user can supply one.

**Done when.** Files made by Blender 5.1 (a model with two materials and a parent, and a character with two clips) give the same corners as the same scene saved as GLB, within 1 mm, at rest and in three moments of each clip. Damaged files give an error and no crash.

### 9. Own surfaces: a graph that makes shaders

**Outcome.** In a window with boxes and lines you make a surface that no slider gives: lava that flows, a shield that glows at its edge, a hologram, a surface that dissolves. It is a file, used by any object, and works in exported games.

**Why it matters.** Unity has [Shader Graph](https://unity.com/glossary/shader-graph), Godot and Unreal have the same. AQUA has only the values that the engine offers. For videos and for games with their own look this is the largest gap in Phase C.

**Work.**
- `.surface` files: a graph with inputs (place, normal, view, time, picture, number, color), mathematics, noise and mixing, and outputs (color, metal, roughness, glow, normal, cut out, moving the corners).
- A step from graph to shader code that goes into the lit shader, so light, shadows, fog and reflections stay right.
- Compiling with the `shaderc.exe` that is part of the build, for all APIs, on a job, with a cache in the project. The game gets only the results.
- An editor window as for Story and State graph, with a live preview on a ball and a clear message when a graph is wrong.
- Numbers of the graph that a component can change while the game plays.

**Risks and open questions.** A computer without `shaderc.exe` cannot change a surface, only use it. Compiling takes seconds for each API. The impostor and shadow passes need the cut out and the moved corners too. Shaders of a game do not fit an engine with another lit shader, so the cache holds a version.

**Done when.** A GPU test draws a graph with a known color, glow and hole on four APIs and reads the pixels. The editor makes one with the mouse, saves it and shows it. An exported game shows the same picture as AQUA. A graph with a ring or a wrong line gives a message and no crash.

**Changed while building.** An input without a line is not a fault: it uses its own number, or what the material says, so a graph always shows something. A graph reads the five pictures of the material and has none of its own, because the lit shader has no free picture slots. An object with an own surface gets no impostor and does not fade between its levels of detail. Moved corners do not make the box larger that decides if the object is in view.

### 10. Own tools in the editor

**Outcome.** A C++ file in the project adds a window, a menu entry, a console command or a button to AQUA, and it loads again while AQUA is open, as scripts do.

**Why it matters.** [Godot](https://docs.godotengine.org/en/stable/tutorials/plugins/editor/making_plugins.html) and [Unity](https://docs.unity3d.com/ScriptReference/EditorWindow.html) grow through tools that their users write. Each game here needed one (track tools, a match designer), and they were built into the editor itself: `Studio/campaign.inl`, `course.hpp`, `director.inl`.

**Work.**
- `engine/tool.hpp`: a `Tool` with a name, a window drawn from simple parts (text, number, switch, choice, color, object, button), and access to the level, the selection and the camera.
- Registration beside `Script`, in the same `GameScripts.dll`, so there is one build.
- Each change through a tool is one step of undo, with the tool's name. An error in a tool is logged and stops only that tool.
- **New tool** in the editor makes a file that works. Two useful ones are included.

**Risks and open questions.** Dear ImGui cannot be shared safely with the DLL, so tools use the simple parts and not ImGui itself. Tools must not be in exported games.

**Done when.** A test loads a tool from the DLL, clicks its button with the mouse, sees the changed level, and undoes it in one step. A tool that throws does not stop AQUA. The exported game has no tool code that runs.

**Changed while building.** Tools have the folder `GameScripts/Tools`. Only the file that AQUA loads has them, so an exported game does not contain their code at all. The three older tools stay in the editor, because they draw their own windows in ways that the simple parts do not have.

### 11. Music that follows the game, and a mixer

**Outcome.** Music has layers that come and go with danger, and changes to another piece on the beat. All sounds go through a few named channels of a mixer with effects, and the player can set music, effects and voices apart.

**Why it matters.** Large engines have this in the box (Unreal MetaSounds and Quartz, Unity's Audio Mixer), and small ones buy FMOD or Wwise. Here the player has one volume for everything (`Settings` in `Player/main.cpp`), which the [accessibility guidelines](https://gameaccessibilityguidelines.com/basic/) name as a basic fault.

**Work.**
- A bus for each sound: Music, Effects, Voices, Surroundings. Volume, dullness, echo and a limiter for each, in the mixer thread.
- A component Music: files that play in the same beat, each with a channel or a kept number that brings it in; beats in a minute and beats in a bar; changes on the next beat or bar; a short piece over it.
- A mixer window with meters, and volumes in the settings of exported games.

**Risks and open questions.** Layers must start at the same sample, so they are decoded whole and not read in parts. Nobody can listen in the automated runs, so tests check the numbers of the mix.

**Done when.** A test mixes three layers without a sample of drift after 10 minutes, a change happens on the exact sample of the bar, each bus changes only its own sounds, and the limiter never passes 1. An exported game has three volume settings that work and stay.

**Changed while building.** A game has the settings **Music**, **Effects** and **Voices**. Surroundings follow Effects, because players do not know the difference. What you change in the mixer while the game plays stays after Stop.

---

## Phase D. From a fault to a finished game

### 12. Look back in time while playing

**Outcome.** Pause play in AQUA, drag a time bar back up to a minute, and see where everything was, with the values, channels, clips and events of that moment.

**Why it matters.** Unreal has the [Rewind Debugger](https://dev.epicgames.com/documentation/en-us/unreal-engine/animation-rewind-debugger-in-unreal-engine) for this. Faults in games with physics and characters that decide last for one step, and today only a log line stays.

**Work.**
- A recorder: places of what moved, hidden objects, channels, kept numbers, clips, chosen steps of brains, touches and log lines, for each step, as differences with a full state now and then.
- A window with the bar, marks for events, and a list of what the selected object did.
- The 3D view shows that moment. Going back changes nothing in the game, which goes on from now.

**Risks and open questions.** Memory: it needs a limit. The components' own insides are not all visible, only what `save()` gives.

**Done when.** A test records 30 seconds of falling and walking things, goes to ten moments, and finds each place within 1 mm. Play goes on exactly as without looking back. 1,000 moving things cost less than 1 ms for each step.

**Changed while building.** Particles, the shapes of ropes and cloth, the sun and the screen texts of the past are not kept, so they show as they are now. The memory limit is 128 MB, and at least the last 120 steps stay. Objects of regions that are gone do not show.

### 13. A timeline of each frame, and memory

**Outcome.** See each thread of a frame as bars on a time line, find the frame that stopped, and see what uses the memory.

**Why it matters.** `profileResults` gives one sum for each name. It cannot show that a job waited, or that one frame of a hundred took 40 ms. There is no number for memory at all in the editor, while levels grow (steps 4 to 7).

**Work.**
- Keep start, end, depth and thread for each scope, in a ring for the last 300 frames.
- A window with frames as columns, the slow ones marked, bars for each thread, zoom, and the graphics passes below.
- Memory of meshes, pictures, sounds, physics and the level, with the largest files, and a file in the Chrome trace format.

**Risks and open questions.** Measuring must cost nearly nothing. Memory inside the driver is an estimate.

**Done when.** A test with nested scopes on three threads gets the right order and nesting, the cost of a scope is below 0.2 microseconds, the saved file is valid, and the memory list agrees with known sizes of test files.

**Changed while building.** What no row of the memory list explains is one row, **The rest**: the number of the graphics driver without the rows above it.

### 14. Menus that speak

**Outcome.** A player who cannot see the screen can start the game, use the menus and hear hints and subtitles, with the voice of Windows.

**Why it matters.** [Godot 4.5](https://godotengine.org/releases/4.5/) added support for screen readers. AQUA got larger texts and colors in the last round, but nothing speaks. Menus made with Canvas and the menu of the Player both work with keys already, so speech completes them.

**Work.**
- `engine/voice.hpp`: speaks a text with the voices of Windows (SAPI), in the background, and stops for the next one.
- The Player says the name, kind, value and place of the chosen part of a menu, titles of pages, hints and, if wanted, subtitles.
- `label` for pictures in a Canvas. A setting, a key, and speech from the first start when Windows runs a screen reader.
- The editor warns in the check of step 3 about buttons without words.

**Risks and open questions.** Voices for each language depend on the computer. Automated runs are silent, so tests read the words and not the sound. A person who uses a screen reader has not tried it.

**Done when.** A test goes through a menu with keys and gets the right words in the right order, also after a value changed. A second text stops the first. Without a voice on the computer the game goes on as usual.

**Changed while building.** F2 turns the voice on and off. It is always the standard voice of Windows. Games speak, but play inside AQUA does not.

### 15. Patches and mods

**Outcome.** A released game takes a small patch in place of a new download, and players can add levels and pictures as a file in a folder, if the maker allows it.

**Why it matters.** Godot documents [packs, patches and mods](https://docs.godotengine.org/en/stable/tutorials/export/exporting_pcks.html) as one of its ways to release. AQUA has one `data.pack`, and one changed picture means the whole file again.

**Work.**
- More packs over each other: files of a later one count. A pack of differences between two exports, with the stamp of the version that it fits.
- A page **Mods** in the game's menu: on and off, order, and what each one is. Only data, never programs.
- **Export a patch** and **Export a mod** in AQUA, and in the command of step 3.

**Risks and open questions.** Files from strangers: paths must stay inside, sizes need limits, and scripts must not be loaded. Saved games and network play need the same set of mods. A signature for patches needs a key that only the user can keep, so it is not part of this step.

**Done when.** A test changes one picture and one level of an exported game, and the patch is less than a tenth of the game and gives the same result as a new export. A mod adds a level that can be played. Damaged packs, wrong versions and paths that lead outside are refused with a message.

**Changed while building.** A patch has the files that changed as a whole, not the differences inside them. It cannot change the program, so a new script needs a new export. Its check sum finds damage, not a forger: players must get a patch from the maker. A mod also replaces files by name (a picture `wood.png` takes the place of each `wood.png`). A mod with an own surface is refused, because that is a program for the graphics card. Each set of mods has its own saved games, so that nobody loses progress by turning one on.

---

## What was left out, and why

| Idea | Reason |
|---|---|
| A layer of our own for windows, in place of the bgfx example host | Large, with no gain that a user can see. It stays open in ROADMAP.md |
| HDR screens (new in [Godot 4.7](https://godotengine.org/releases/4.7/)) | It cannot be checked in pictures here, and it is not known if the user has such a screen |
| Linux, consoles, phones, VR | No device to test on, and the audio, the movies and the crash reports use Windows |
| Signing the exported program | Needs a certificate that only the user can buy |
| IPv6 and passwords for network play | Smaller than a step here. They stay open in ROADMAP.md |

## What could not be verified

- No survey was found that ranks these features for people who work alone. The order comes from the weaknesses in the code, the user's requests and the features that other engines describe.
- The statement that most stores give FBX is general knowledge. The search found no page about the settings of Mixamo.
- The claims about Unreal's Niagara, MetaSounds and Quartz and Unity's VFX Graph and Audio Mixer are general knowledge too, without a page that was read for this document.
- Sizes are estimates. Steps 4, 5 and 9 are the ones most likely to be larger.

## How each step is checked

1. A test in `Runtime/tests` for the logic, and a GPU test on four APIs for a picture.
2. The feature itself, used in AQUA and in an exported game, with a picture.
3. All engine tests and the editor scripts that touch it. At the end of all steps, all of them.
4. The status above, [ROADMAP.md](ROADMAP.md) and the [log](DEVELOPMENT_LOG.md).
