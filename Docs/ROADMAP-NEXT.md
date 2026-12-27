# Roadmap: from a full engine to finished games

Written 2026-12-26, after log entry 146. [ROADMAP-15.md](ROADMAP-15.md) was the roadmap before this one, and all of its steps are built. [ROADMAP.md](ROADMAP.md) has the status of every engine system. This document has the next 15 large steps, in the order to build them.

## Summary

**Now.** AQUA is a C++20 engine and editor for one person who makes 2D and 3D games on Windows. (This audience is an assumption, from the project notes and the games that exist.) The engine has most systems that a small game needs. All 15 engine tests and the editor scripts passed on 2026-12-26.

**Weak.** The systems exist, but four kinds of work still go badly:

| Weakness | Evidence |
|---|---|
| A new version of a game throws saved games away | [Export.md](Export.md): "If you export again with changed levels, players begin at the start of the game". `Progress` in `Runtime/include/engine/world.hpp` stores objects by their place in the list. Patches (entry 146) make new versions common |
| Only a person finds faults in a level | `playtest.hpp` repeats keys that a person pressed. Nothing explores a level by itself |
| Nobody sees what a script does, or what it costs | No scope of time in `Runtime/src/component.cpp`; ROADMAP.md has "Reflection for scripts and editor: Planned" |
| Imported things fall as boxes | `Runtime/src/physics.cpp`: Auto is a box for a model file, and an exact mesh cannot be Dynamic |
| No ground that players can dig or build | `Terrain` is one height for each place; `Docs/DEVELOPMENT_LOG.md` lists voxels as not made, because scripts could not make meshes then |
| Water does not react | `Runtime/shaders/lit.sh`: waves are a formula of place and time |
| Clouds are a flat picture | `Runtime/shaders/clouds.sh`: one value of noise for a direction |
| Own pictures use full memory | [Textures.md](Textures.md): sizes need a Python script, and "Only textures with sizes are compressed" |
| Sound knows only left and right | `Runtime/src/audio.cpp`: two volumes for each sound. Muffle ([Sound.md](Sound.md)) looks for a way 1 m and 2.5 m beside the straight line |
| No shapes made by hand | No code for faces or edges in `Studio/`; shapes come from Blender or from numbers |
| No clips made by hand for characters | `Studio/animator.inl` moves objects, not bones |
| An effect is one emitter | The component Particles has a value at the start and at the end, and no particle can make others |
| Work cannot go from one project to another as one thing | `Studio/collector.inl` takes one script file |
| A movie has the camera of the player only | `Studio/playtest.inl` exports the game and films it as it plays |
| Learning means reading | `Studio/help.inl` shows documents. Nothing in AQUA leads a new user |

**Direction.** Not more of the same systems, but the way from an idea to a finished game that stays good after its release: first trust, then richer worlds, then making things without leaving AQUA, and last showing and sharing them.

## Overview

Sizes are relative: M is about a tenth of the largest system in the engine, L two or three times M, XL more than that.

| # | Step | Phase | Size | Needs | Status |
|---|---|---|---|---|---|
| 1 | Saved games that survive a new version | A | L | none | Done |
| 2 | A test player that looks for faults | A | L | none | Done |
| 3 | See inside the scripts | A | M | none | Done |
| 4 | Things that fall as they look | B | L | none | Done |
| 5 | Ground to dig and build | B | XL | 1, for saved ground | Done |
| 6 | Water that answers | B | L | none | Done |
| 7 | Clouds with depth | B | L | none | Done |
| 8 | Pictures that look after themselves | B | L | none | Done |
| 9 | Sound from all sides and through doors | B | L | none | Done |
| 10 | Shapes made by hand | C | XL | 4, for their bodies | Done |
| 11 | Clips for characters made by hand | C | XL | none | Done |
| 12 | Effects of many parts | C | L | none | Done |
| 13 | Packages between projects | D | L | none | Done |
| 14 | Films from recorded play | D | L | none | Done |
| 15 | Lessons inside AQUA | D | M | 10 and 12, which they teach | Done |

---

## Phase A. Games that can be trusted

### 1. Saved games that survive a new version

**Outcome.** A player gets a patch with changed levels and goes on where they were. Players can also save by hand, with a picture of the place.

**Why it matters.** Today a change of any level ends all games in progress: `Player/main.cpp` compares one stamp of all levels and begins again. Objects have ids since the last roadmap, so the state can follow them.

**Work.**
- Progress stores the id of each object next to its state, and the component state by object and type.
- Loading into a changed level: what is still there takes its state, new objects start fresh, removed ones are ignored. If the player now stands inside something, they go to the last safe place.
- Save by hand in the menu: more places, each with a picture, a time and the level. The save at intervals stays.
- Files of older versions still load.

**Risks and open questions.** Regions and copies made by scripts are saved by their number too. A script that changed its own state format must not break the rest.

**Done when.** A test plays, saves, then adds, removes and reorders objects in the level, and every remaining object, switch and kept value is as it was. An exported game with a patch goes on in the test. An older file loads. A damaged one is put aside, as now.

### 2. A test player that looks for faults

**Outcome.** One click, or a command without the editor, sends test players through a level. The result is a list and a map: where they got stuck, fell out of the world, could not reach a pickup or an exit, met an error, or where the picture was slow.

**Why it matters.** A person alone has no testers. Research shows that such agents find places that people miss: [Bergdahl and others at EA](https://arxiv.org/pdf/2103.15819) found stuck places and exploits, and Microsoft's [Go-Explore](https://www.microsoft.com/en-us/research/?p=936006) covered 1.5 x 1.5 km in 10 hours on one computer. The first paper also says that a navigation mesh alone misses such places. Unity has a [Game Crawler](https://docs.unity3d.com/Packages/com.unity.automated-testing@0.7/manual/GameCrawler.html).

**Work.**
- An explorer that needs no training: it keeps a grid of reached places, returns to the edge of the known part and tries walking, jumping and using from there. Many run at once on the processor cores.
- Findings: stuck, fell, unreachable target, error or exception, each with the keys that lead there as a recorded play.
- A window with the list, dots in the 3D view, and **Play it** for each finding. An option of `AQUA.exe --build`.

**Risks and open questions.** It does not understand puzzles or fights, so it reports "not reached", not "cannot be reached". It must give the same result for the same seed.

**Done when.** In a test level with a pit without a way out, a hole in the floor, a coin behind a wall and a normal coin, it finds the first three and reaches the fourth. The recorded play of a finding ends at the same place. A level without faults gives none of them.

**Changed while building.** "Slow" is the time of one step of the game, not of the picture, because the players run without pictures. They do not solve puzzles, use menus or wait for lifts.

### 3. See inside the scripts

**Outcome.** While the game plays, the developer sees the values inside each script, what each type of component costs, and can stop the time when a value passes a limit.

**Why it matters.** ROADMAP.md has reflection for scripts as planned. The timeline of entry 146 shows only whole parts of a frame, so a slow or wrong script means adding log lines and building again.

**Work.**
- A simple way to name the values of a script: one line for each, without macros that hide code. The common ones (fields, time left) without a line.
- The Inspector shows them live, with a small curve, and they can be changed while playing.
- Cost of each component type in each step, in the Performance panel and in the command line.
- Stops: "when speed of Ball > 10", "when this script throws", from the Inspector or a command. Play stops at that step, and Look back works from there.

**Risks and open questions.** It must cost almost nothing when nobody looks. Changing values must not break network play or recordings.

**Done when.** A test reads and changes a named value of a running script, a stop comes at the exact step, and the cost list finds a script that is made slow on purpose. With the windows closed, 10,000 components are at most 2 % slower than before.

**Changed while building.** Measured: about 1.7 % slower with the windows closed. While a game plays, the Inspector shows only the components that have values.

---

## Phase B. Worlds that react

### 4. Things that fall as they look

**Outcome.** An imported chair, cup or arch that is Dynamic has a body in its real shape. A ball rolls into the cup.

**Why it matters.** Jolt, like other engines, needs convex shapes for bodies that move. Today such a model is a box. The usual answer is to cut the shape into convex parts: [CoACD](https://arxiv.org/pdf/2205.02961) (Wei and others, 2022) and the older V-HACD.

**Work.**
- Cut a mesh into convex parts by planes, at the place where the shape differs most from its hull, until the difference is small. An own implementation from the paper's idea.
- A new collider **Parts**, with a number for how exact. The result is kept in a file beside the model, so it is made once.
- Outlines in AQUA, the command `collider`, the mass and its middle from the parts.

**Risks and open questions.** Open and broken meshes from the internet. Time for large models: it runs on a job, on a simplified mesh.

**Done when.** A cup made in the test holds a ball, a table with four legs lets a ball pass under it, and both fall and rest upright. A model of 50,000 triangles takes under 5 seconds once and nothing the next time. An open mesh gives a body and no crash.

**Changed while building.** Measured: a cup makes 14 parts in 0.4 s, a table 6, and a tube of 50,000 triangles 10 parts in 0.8 s.

### 5. Ground to dig and build

**Outcome.** A new kind of ground of small cells that can have caves and overhangs, and that players and scripts change while the game plays: digging, tunnels, craters, building with blocks.

**Why it matters.** `Terrain` cannot have caves ([Terrain.md](Terrain.md), Limits), and the log lists voxels as not made. Whole kinds of games need it.

**Work.**
- A component **Voxels**: a box of cells with a density and a material, in chunks. Two looks: smooth, and blocks.
- Meshes for changed chunks on jobs, bodies for the same chunks, the levels' materials.
- `world->dig`, `world->fill` and a ray that gives the cell, a ready-made script to dig and to build, and brushes in AQUA.
- Only the changes go into a saved game, and equal steps for network play.

**Risks and open questions.** Remaking bodies under a player must not drop them through the floor. Memory of large boxes. Navigation does not follow changes at first.

**Done when.** A test digs a tunnel, walks through it, saves, loads and finds the same tunnel. A crater of 3 m costs under 8 ms in the frame in which it shows, in a box of 128 x 64 x 128 cells. Both looks are in a GPU test on four APIs, and an exported game can dig.

**Changed while building.** Measured: a crater of 3 m takes 1.0 ms, at most 1.7 ms. Changes by hand are kept in the text of the component, up to 64 MB. The object named Player start loses its components in an exported game, as before, so a script that digs belongs on another object. Navigation does not follow changes.

### 6. Water that answers

**Outcome.** Things that fall into water make rings, walkers and boats leave waves behind them, waves turn back at walls, and floating things move with them.

**Why it matters.** Water is in many levels, and now nothing that touches it shows. The [Water component](Components.md) has buoyancy already, so the force exists but not the answer.

**Work.**
- A field of heights around the view for each water, moved by the wave equation in steps of the game.
- Bodies, the player and scripts push it. Terrain and still things hold it back.
- The surface shader adds the field to its waves, normals and foam. Floating uses the same height.
- A splash of particles for hard hits, as a setting.

**Risks and open questions.** The field must stay calm at every frame rate. Rivers and large seas: only a square around the view answers.

**Done when.** A test drops a box: the ring moves at the right speed, turns at a wall, and dies out, and a cork 3 m away moves up and down. The GPU test sees rings on four APIs. A field costs under 0.5 ms for each step.

**Changed while building.** Measured: a ring goes 2.8 m/s, a cork 3 m from a falling box moves 5 cm, and nothing behind a wall. A step costs 0.3 ms, the first one 3 ms. A hard hit makes its ring at once, because a strong push at every step made floating things swing by themselves. The field is 48 m wide, around the first player. Things that stop the waves and move later are noticed within 5 s. The component River has no rings.

### 7. Clouds with depth

**Outcome.** Clouds with a shape: lit on one side, dark below, moving, with a silver edge at the sun, and the same clouds throw the shadows on the ground.

**Why it matters.** The sky is half of the picture of an outdoor level. `clouds.sh` draws a flat layer. Large engines have used marched clouds for years.

**Work.**
- A layer with a bottom and a top, filled by noise in three sizes, that each ray walks through, with light toward the sun.
- Half size and spread over pictures through the history that **Drawn size** already keeps, so that it stays cheap.
- The settings of Weather (cover, storm, rain) shape it. Shadows on the ground use the same field.
- A level in the graphics settings. Low keeps the flat clouds.

**Risks and open questions.** Cost on the graphics card. Mirrors, the reflections in the sky picture and split screen have no history: they use the flat ones.

**Done when.** A GPU test on four APIs finds clouds that are brighter toward the sun, darker below, move with the wind and hide the sun. At 1080p they cost under 1.5 ms on the RTX 3050. Levels without clouds do not get slower.

**Changed while building.** No pictures are kept from frame to frame. Four neighbours take their steps at different heights and the sky takes their mean, so nothing trails behind and split screen has the clouds too. Mirrors and monitors keep the flat ones. The shadows on the ground leave out the smallest puffs. Measured at 1920 x 1080 on the RTX 3050: 0.4 ms when the camera looks ahead and 1.34 ms when the whole picture is sky. The level **With depth, fine** draws them at the full size and needs up to 6.6 ms.

### 8. Pictures that look after themselves

**Outcome.** A user drops any picture or model in, and AQUA makes the sizes, compresses them and keeps them. The game never uses more memory of the graphics card than it may.

**Why it matters.** [Textures.md](Textures.md) needs Python and refuses pictures with transparent parts, and pictures without these files stay at full size and uncompressed: a 4096 picture takes 85 MB with its smaller sizes, compressed 21 MB.

**Work.**
- Sizes for each picture, also those inside model files and with alpha, made by the engine on jobs and kept in a folder that can be deleted.
- Compressed for the graphics card in that folder, so the second start is fast. Exports contain them.
- A limit of memory: over it, the largest pictures of the farthest things get smaller first. The memory list shows it.

**Risks and open questions.** Disk space, which ran out once in this project. The folder must have a limit and clean itself. Normal maps need good quality.

**Done when.** A test loads own 2048 pictures (one with alpha, one inside a GLB): they take at most 30 % of the memory of before, and look the same within a small difference. The second start is at least 5 times faster for them. With a limit of 64 MB, a scene with 40 large pictures stays below it.

**Changed while building.** **Texture quality** starts at High (2048) in place of Medium, because the compressed sizes take less memory than Medium did. Measured: 85 MB before, 21 MB now; second start 11 to 15 times faster; forty pictures at most 53 MB.

### 9. Sound from all sides and through doors

**Outcome.** With headphones, a player hears if something is behind, above or in front. A voice in the next room comes from the door, not through the wall.

**Why it matters.** Now each sound has two volumes, and [Muffle](Sound.md) only looks a little beside the straight line. [Steam Audio](https://valvesoftware.github.io/steam-audio/doc/capi/guide.html) shows both parts: heads and paths. For players who cannot see well, and for stealth and horror games, direction is information.

**Work.**
- A model of a head: time and shade between the ears, and the filter of the outer ear, from formulas, without a measured data set.
- A choice for players: speakers or headphones.
- Paths of sound through openings on a coarse grid of the level, with the direction of the last opening, the longer way and the loss at each turn. Doors that move close and open it.

**Risks and open questions.** Front and behind are hard to tell with a general head. Only a person can judge it by ear.

**Done when.** A test measures the time and level between the ears within 10 % of the formula for a ball-shaped head, different sounds for front and behind and for above, and no clicks when a sound goes around the head. In a level with two rooms, the sound comes from the door, and closing it makes it quieter. 32 sounds cost under 10 % of one processor core.

**Changed while building.** The formula for the level is that of Brown and Duda (1998), a simple filter in place of the exact ball. Measured: time within 2 % and level within 6 % of the formulas. The exact ball differs from this filter by up to 10 dB at single high frequencies. 32 sounds behind walls for headphones: 5 % of a core. Nobody has judged it by ear yet.

---

## Phase C. Make it in AQUA

### 10. Shapes made by hand

**Outcome.** In the 3D view, a user pulls a face of a box out, cuts in edges, moves corners, and gives each face its own material. From a box to a house, a ramp or a crate without Blender.

**Why it matters.** Unity has [ProBuilder](https://docs.unity3d.com/Packages/com.unity.probuilder@6.0/manual/workflow-edit-tasks.html) for this. AQUA has eleven fixed shapes and parts from numbers, and everything else needs another program.

**Work.**
- A mesh of faces with any number of corners, in a small text file, with groups for materials.
- Tools: choose corners, edges and faces; move, turn and scale; pull out, inset, bevel, cut a ring, bridge, delete, fill, join; flat or smooth.
- Pictures lie in meters on each face and do not stretch.
- Snapping, undo, the body follows, save as GLB, and commands for tests.

**Risks and open questions.** Broken shapes after many tools: each tool must leave a mesh that is closed where it was closed. Large models from files are not for this.

**Done when.** Tests check each tool by numbers: corners, faces, closed, volume. 2,000 random tools in a row leave a valid mesh. A script builds a small house with the mouse in AQUA, walks into it, undoes and saves it, and the exported game shows it.

**Changed while building.** The mesh is text in the component **HandShape** of the object, not a file of its own. So undo, copies, prefabs, saved levels and exports work as for all components. A material group is an object inside the shape, so each group has all settings of a material. Of the 2,000 random tools, AQUA refuses about one in ten, because the result would not be whole; the shape then stays as it was.

### 11. Clips for characters made by hand

**Outcome.** A user opens an imported character, turns its bones or pulls its hand, sets keys, and gets a clip that Animate, Clip and the state graph can use. An existing clip can be changed too.

**Why it matters.** Animator moves objects only. A wave, a sit or a hold for a game's own object needs another program now. Unreal has [Control Rig](https://www.unrealengine.com/en-US/tech-blog/learn-how-to-create-a-character-animation-rig-with-unreal-engine-s-new-control-rig-mannequin-sample) in the editor for the same reason.

**Work.**
- Bones in the 3D view that can be chosen and turned, and a hand or foot that pulls its limb along.
- A timeline with keys, copy, mirror left and right, onion skin of the poses near it, and playback.
- A file for own clips beside the model, that the rig loads like its own clips. A start from an existing clip with fewer keys.
- Undo, export, and use by characters with the same bones.

**Risks and open questions.** Bones have names in any style, so the mirror must find pairs. Editing must not touch the model file.

**Done when.** A script poses the sample walker with the mouse, sets three keys, and the game plays the clip through Clip and StateGraph. A hand pulled to a point is there within 1 cm. A clip saved and loaded gives the same poses, and a converted clip stays within 1 cm of its source.

**Changed while building.** The clips go into the file that already holds the clips of other characters, `<model>.clips`, so copies, moves and exports have them. A key is a whole pose, not a key for each bone. That is simpler to use and to mirror, but a copied walk keeps 18 of its 25 keys, because each limb has its turning points at other times. The poses near are shown as bones, not as ghosts of the whole figure. The sample figure has no hand bone, so AQUA finds the end of the arm from the skin.

### 12. Effects of many parts

**Outcome.** An explosion with a flash, sparks that leave smoke, a ring and a light is one file that a user edits in a window with curves and a live picture.

**Why it matters.** Particles has a start and an end value. Godot has [particles that make others](https://docs.godotengine.org/en/4.6/tutorials/3d/particles/subemitters.html) and curves. Now each part is an object with its own channel and time.

**Work.**
- A file `.effect` with several emitters, each with a delay, and curves over life for size, color, opacity and speed.
- Particles that make others at birth, on the way, when they hit and at their end. Starts from a point, ball, box, ring or the surface of a model. Pictures with frames. A light and a sound as parts.
- A window with a list, curves with handles, and a picture with a time bar. Six ready-made effects.
- A component **Effect** and `world->effect("Boom", place)`.

**Risks and open questions.** The existing component must look the same. Limits, so that particles that make particles do not run away.

**Done when.** A test counts the particles of each kind at given times, curves give the exact values, and the same seed gives the same effect. The window makes an effect with the mouse, and an exported game plays it. Old levels with Particles do not change.

**Changed while building.** The parts use the emitter of the component Particles, which did not get a second one beside it. A part can only be made by a part before it in the list, so there are no circles. The six ready-made effects are in the engine as `@Boom` and so on, not as files in each project: a copy is made when the user changes one.

---

## Phase D. Share and show

### 13. Packages between projects

**Outcome.** A user chooses objects, prefabs, scripts and levels in one project and gets one file. Another project takes it in, with everything it needs, and can update or remove it.

**Why it matters.** The next game of the same person should start with the best parts of the last one. The script collector takes single script files, and copying folders by hand breaks links.

**Work.**
- A `.aqua-pack` file: what it is, its version, and all files with their ids. It finds what is needed: pictures, models, materials, scripts, other prefabs.
- A window with what is in a file before it goes in, what is new, and what would replace something changed by hand.
- Update and removal, without touching what the user changed. A shelf of own packages for all projects.

**Risks and open questions.** A package can have scripts, which are programs: AQUA must say so clearly before it builds them. Two packages with the same script name.

**Done when.** A test moves a prefab with a model, two pictures and a script to an empty project, where it works. An update changes one picture and keeps a file that was changed by hand. Removal leaves no file behind. Paths that lead outside and damaged files are refused.

**Changed while building.** Scripts are in one folder for all projects, so removal asks if the scripts go too. A file outside the project is refused and not copied, because its links would change. Two packages with the same script name: the second one shows **You have another one**, and the user decides.

### 14. Films from recorded play

**Outcome.** The user plays once. After that they film the same play from any side, with several cameras, slow motion and cuts, and save it as a movie.

**Why it matters.** The user shows the work in videos. Unreal has [Take Recorder](https://dev.epicgames.com/documentation/en-us/unreal-engine/take-recorder-in-unreal-engine) for this. AQUA has recorded play, a cutscene editor and MP4, but they do not work together: a movie shows only what the player saw.

**Work.**
- Recorded play as a part of the cutscene timeline, with its length and speed, also slow motion and stops.
- Cameras: fixed, on a path, following an object, or free from the 3D view, with cuts and depth of field.
- The movie runs the recorded play in exact steps with these cameras, with the sound in time.
- The player's character can show in place of the eyes.

**Risks and open questions.** Slow motion needs pictures between two steps: poses are mixed. Play must give the same result as when it was recorded.

**Done when.** A script records a play, sets two cameras and a slow part, and the movie has the right length, a cut in the right picture, and a moving object at the place that the record says. The same film twice gives the same pictures.

**Changed while building.** The film is a `.sequence` file with a recording, so it has the same editor. The figure of the player is an object of the scene. Found with it: red and blue were swapped in all movies since they exist, because bgfx swaps them when it captures. Fixed. A cut in a cutscene also showed one picture with the blur of the jump. Fixed.

### 15. Lessons inside AQUA

**Outcome.** A new user opens **Learn**, and AQUA shows where to click, waits until it is done, and checks it. After six lessons they have a small finished game.

**Why it matters.** AQUA has more than 25 windows and long documents. Nothing in it leads a beginner, and videos get old with each change.

**Work.**
- A lesson is a text file: words, the part of the window to show, and a check of the scene or the editor.
- A panel with the step, a light around the part to click, **Show me** and **Back**.
- Six lessons: move around, first scene, make something move, a coin and a door, a shape and an effect of your own, export.
- Each lesson is also a test: a script does all steps, so a lesson cannot get old without a failed test.

**Risks and open questions.** Users do things in another order: checks look at the result, not at the click.

**Done when.** A script goes through all six lessons with the mouse, and each check fails before its step and passes after it. The game of the last lesson starts. Lessons leave the user's own project alone.

**Changed while building.** The light, **Show me** and the test read the same line of the lesson, so a lesson cannot say one thing and show another. The lessons share one scene, because they end in one game. The window lies over the Console: at the first place it covered the tools for shapes, which the test found.

---

## What was left out, and why

| Idea | Reason |
|---|---|
| Linux, consoles, phones, web, VR | No device to test on, and audio, movies and crash reports use Windows. It stays a wish |
| Own window layer in place of the bgfx example host | Large, with no gain that a user can see. Open in [ROADMAP.md](ROADMAP.md) |
| HDR screens | It cannot be checked in pictures here |
| Players over the internet without an open port | It needs a server that costs money and an account. That is the user's decision |
| Motion matching | It needs a large set of recorded movement with a license |
| Signing programs and patches | It needs a certificate and a key that only the user can have |

## What could not be verified

- No survey was found that ranks missing features for people who work alone. The results of the [Godot poll of 2026](https://godotengine.org/article/godot-community-poll-2026/) are public, but the search did not show its ranking. The order comes from the weaknesses above.
- That large engines use marched clouds is general knowledge, without a page that was read for this document.
- The license of the CoACD program was not found. Only the idea of the paper is used, not its code.
- Numbers for cost in **Done when** are goals, set before the work.
- Nobody here can listen to sound. Step 9 is checked by numbers.

## How each step is checked

1. A test in `Runtime/tests` for the logic, and a GPU test on four APIs for a picture.
2. The feature itself, in AQUA and in an exported game, with a picture that is looked at.
3. At the end: all engine tests and all editor scripts.
