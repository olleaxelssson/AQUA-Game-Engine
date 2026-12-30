# Export a game

Studio can make a game for Windows from the open scene, or from a project with more levels. The game runs on a computer without Studio.

## Project settings

**File → Project settings** has what belongs to the game and not to one level. The `.aqua-proj` file keeps it, and the next export has it.

| Setting | What it does |
| --- | --- |
| **Name** | The name of the game, of its program and of its folder with saved games |
| **Version** | The menu of the game shows it |
| **Begins in** | The first level |
| **Icon** | The icon of the program |
| **Players can add mods** | The menu gets the page **Mods** |
| **A new player begins with** | Full screen, field of view, sound and graphics levels. When a player changes a setting, their choice counts |

## Templates

1. Open the project that new projects must begin with, and save its scenes.
2. Select **File → Save as template**, and give a name.
3. In the hub, select **New project → My templates**, and choose the template.

A template is a copy. A later change in the project does not change it. The folder `Templates` of the engine has them. To delete one, right-click it.

## Make the game

1. Set the body of the floor to **Static**.
2. Set the start. Add an object and give it the name `Player start`. Turn it to set the direction (its +Z side). The game does not show this object. Without it, the player starts where the view points.
3. If the scene has scripts, wait until the status line shows **Scripts loaded**, or click **Build scripts**.
4. For your own icon, select **File → Project settings → Icon**, and choose a square PNG picture, 256 x 256 pixels or more. The project keeps a copy, `Icon.png`.
5. Select **File → Export game...** and choose a folder. Studio makes a folder with the name of the project or scene, and opens it.
6. Double-click the program to try the game. To share it, send the full folder, for example as a zip file.

The command `export <folder> [name]` does the same.

To export a project without opening AQUA, such as from a script:

```
AQUA.exe --build <folder of the project> --out <folder for the game> --report report.txt
```

It checks all levels, plays each one for a moment, and ends with 1 when it finds an error. `--no-play` leaves out the playing. A report with the ending `.xml` is for build servers. **Find anything → Check the project** shows the same list in AQUA.

- To update the game, export to the same place again. Studio replaces the old files. Close the game first.
- Studio does not write to a folder that has other files in it.
- In a project, the game begins in the startup scene: **File → Set as startup scene**. The export has every level that an Exit or a Region leads to, see [Components.md](Components.md).
- Studio exports the open scene as you see it, also when it is not saved, if the game begins there. Save the other scenes first.

## Play

The player sees through the eyes of the character. To show the character from behind, or to add cutscenes, see [Components.md](Components.md).

| Key | Controller | Use |
|---|---|---|
| W A S D or arrows | Left stick or D-pad | Walk |
| Mouse | Right stick | Look |
| Shift | Left stick button or left trigger | Run |
| Space | A | Jump. In a cutscene: go to its end |
| E | X | Use: objects with a Press |
| Left mouse button | Right trigger | Attack: objects with a Press |
| Q | LB | Dash: objects with a DashComponent |
| R | Y | Reload: a WeaponComponent with a magazine, and turns a piece of a GridPlacementComponent |
| C | B | Crouch and slide: a level with a CrouchComponent. A spaceship goes down |
| Right mouse button | RB | Aim: CameraZoomComponent and LockOnCameraComponent |
| Esc | Start | Menu: Resume, Controls, Settings, Saved games, New game, Quit |

With a controller, the D-pad or the left stick goes through a menu and the answers of a talk, A chooses, and B goes back.

When a game starts, it shows "Powered by AQUA" for two seconds, or longer while the first level loads. Later levels show it only while they load. To show a screen of your own there, turn on `loading` of a Canvas, see [Components](Components.md). At the start, yours comes after the two seconds.

Players can choose other keys in the menu, under **Controls**. The game saves them in `%APPDATA%\<name>\Controls.txt`, in the format of [Input.md](Input.md).

**Play together** is in the menu of a level with SecondPlayer, see [below](#play-together-over-a-network).

**Settings** has the sound with one slider each for music, effects and voices, speakers or headphones (**Listen with**), the speed of the mouse, the field of view, the vibration of the controller, the graphics (see below), the screen's rate and full screen. **Easier to see and play** has larger texts (up to 175 %), larger subtitles (up to twice as large again), how dark it is behind them, less camera shake, other colors for those who do not see red, green or blue well, and one press in place of holding the key to run, aim and crouch. Motion blur can go off too. The game saves them in `Settings.txt`, in the same folder.

**Graphics** in **Settings** is one choice with four levels: **Low**, **Medium**, **High** and **Ultra**. Each level sets the size of the textures, the size at which 3D is drawn, and all effects, such as shadows, reflections, clouds, bloom and god rays (`graphicsLevels` in `Runtime/include/engine/studio.hpp`). **High** is how levels are made. **Low** also has no smoothing, and shows distant models with fewer triangles. A level only has an effect where the scene uses it: an effect that the level turns off stays off. The button shows **Custom** when the game's own first settings, or an older `Settings.txt`, are none of the four. The next press selects **Low**. **Graphics API** selects Direct3D 11, Vulkan, OpenGL or Direct3D 12 for the next start. If the computer does not have it, the game uses another one that works.

**F8** opens and closes the debug menu, in each exported game. It shows frames per second, the longest frame, the part of the processor that this game and all programs use, the part of the time that the graphics card works for this game, memory, draw calls, triangles, what was not drawn, the sectors (**Region**) that are loaded, and the longest passes and parts of the last half second. It takes no mouse or keys, so the game goes on. A graphics API that cannot measure its time shows that in place of the numbers.

**Photo mode** is in the menu of a 3D level that has the component **PhotoMode**. The game stands still. The keys to walk move the camera, **Jump** and **Crouch** move it up and down, and the mouse wheel changes the zoom. **Attack** or **Enter** saves a PNG file in the folder `Pictures\<name>` of the player. **Use** saves a picture of everything around the camera, twice as wide as it is high, for a program or a page that shows 360° pictures. It has no effects of the lens, such as bloom and dark corners, because they would show where its six parts meet. Particles that face the camera can show a small step there. **Esc** goes back.

The game saves by itself, and goes on at the same place the next time. It saves when the menu opens, at the entrance to another level, once each minute, and when the player quits. Levels that the player left through an **Exit** with `stay` are saved too. **New game** in the menu begins again and replaces the saved game that is played.

**Save this place** in **Saved games** keeps the game as it is now, with a small picture. There is room for 12 of these. Click one to go back to it. That replaces the saved game that is played. **Remove** deletes one.

**Saved games** in the menu has three places, each with its level and time. Click another one to save this game and go on with that one. An empty place begins a new game. The next start goes on with the one that was played last. A game with a title screen always begins there, see **Make a menu** in [Components.md](Components.md).

- The files are `Progress.txt`, `Progress 2.txt` and `Progress 3.txt` in `%APPDATA%\<name>`, for each Windows user.
- It has the level, the place of the player, the kept values, and what moved, vanished or was switched, also in regions.
- The saves by hand are in the folder `Saves` beside them.
- If you export again with changed levels, players go on where they were. AQUA finds each object again by its hidden id, so names and order can change. New objects begin as the level has them. If a wall stands now where the player was, they begin at the entrance of the level.
- What the saved game knows about an object goes before the level. A door that you moved in AQUA stays at its old place for a player who has been there.
- If the level is gone, or the saved game comes from a version before 2026-12-26, players begin at the start. The kept values stay.
- If the file is damaged, the game begins at the start and adds `.broken` to the name of the file.
- If a game stops with an error each time it starts, delete the newest of these files.
- A script that must remember something needs `save` and `load`, see [Components.md](Components.md).

A player who falls 60 m below the start goes back to the start. Start the program with `--vk` or `--gl` to use Vulkan or OpenGL.

## Menus that speak

The game can read its menus, its **Press** texts and its subtitles aloud. **F2** turns this on and off at any time. It is also under **Settings → Easier to see and play**, as **Speak menus** and **Speak subtitles**. When a screen reader tells Windows that it runs, as NVDA does, the voice is on from the start.

- All menus work with the arrow keys, Enter and Esc. The left and right arrows change a slider.
- Give each **Button**, **Slider**, **Toggle** and **Entry** a text. **Check the project** warns about those without one. The text of an **Image** says what the picture shows.
- The voice is the standard voice of Windows. Play inside AQUA does not speak.

## Update a game with a patch

A patch is a small file with only what changed.

1. Keep the folder of the export that your players have.
2. Change the project, and select **File → Export a patch...**. Choose that folder, then the name of the patch.
3. Send the `.patch` file to the players. They put it beside the game's program and start the game.

With a command: `AQUA.exe --build <project> --out <file.patch> --patch <folder of the released game>`.

- A patch fits one version. If you release a second patch from a folder that is newer, players need both.
- A patch cannot change the program. If a script, the icon or AQUA itself changed, AQUA says so, and you export the whole game.
- A patch that is damaged or for another version is not used. The game starts without it, and the menu says why.
- The check finds damage, but not a forger. Tell players to take patches only from you.

## Let players add mods

1. In a project, select **File → Project settings**, turn on **Players can add mods**, and export the game. Its menu then has the page **Mods**.
2. Players put `.mod` files in `%APPDATA%\<name>\Mods`. **Open the folder** in the menu opens it.
3. On the page, they turn each mod on or off. **Up** moves it up. When two mods replace the same file, the lower one counts. A change needs a new start of the game, and there is a button for it.

To make a mod:

1. Make a project, and a level with a `Player start`. Or put new pictures, sounds or models in the folder `Replace` of the project, with the names that the files have in the game.
2. Select **File → Export a mod...**, and give it a name.

With a command: `AQUA.exe --build <project> --out <file.mod> --mod <name> [--maker <name>] [--about <text>]`.

- A mod has only data. A mod with a program, an own surface, a script that the game does not have, or a file outside its own folders is refused with a message.
- While a mod is on, the game reads no files outside the game and its own settings folder.
- Each set of mods has its own saved games. Players who play together need the same mods in the same order.
- If the game cannot start with the mods, it turns them all off.

## Play together over a network

A level for more players (with the component SecondPlayer) can also be played on two to four computers.

1. On the first computer, open the menu and select **Play together**, then **Host this game**.
2. On the others, select **Play together**. Games in the same network show in a list. Click **Join**.
3. If the game is not in the list, type the address that the first computer shows, and click **Join**.

- All need the same export of the game. Another version cannot join.
- To test it on one computer, use **Play in two windows** in AQUA, beside the choice to export the game.
- Each computer calculates the whole game, and only the keys go over the network. So all see the same, and it needs little data. A slow line gives later moves for the others.
- Across the internet, the first computer must open UDP port 27045 in its router. IPv4 and IPv6 addresses and names work: `192.168.1.20`, `2001:db8::5`, `[2001:db8::5]:27045`. The list of games uses IPv4 only.
- Everybody in the same network who has the game can join. There is no password.
- In first person, the other player shows only if the level gives that player a body (Avatar).
- Regions load around each player. A SecondPlayer begins best on ground of the level itself, not on that of a region.
- For tests: `--host`, `--join <address>`, and `--trouble <part lost> <seconds of delay>`. `Scripts/TestMatch.ps1` does it.

## Make a movie

AQUA makes MP4 files with 60 pictures a second and sound. The movie is not made in real time, so it has no lost pictures on a slow computer.

- **Developer > Recorded play**: **Movie of the scene**, or **Movie** beside a recording. Select the size and the seconds there.
- In the cutscene window, the camera button **Movie** makes one of the saved cutscene.
- A film shows recorded play from other sides, also slower: see **Film recorded play** in [Studio-developer.md](Studio-developer.md).
- Select **GIF** for a file that plays by itself on a web page or in a message: at most 640 pixels wide, 20 pictures a second, no sound. Keep it below 10 seconds, because the file grows fast.
- The commands are `movie <seconds> [recording] [gif]` and `movie <file.sequence> [gif]`.
- The file is `Movies/<name>.mp4` or `Movies/<name>.gif` in the project.
- Save the scene and the cutscene first. The movie is of the files.
- It needs the media parts of Windows. Windows editions with an N in the name do not have them at the start.

## What is in the folder

| File | Contents |
|---|---|
| `<name>.exe` | The program, with your scripts |
| `data.pack` | The levels, only the files that they use, and the shaders, in one file |
| `*.dll` | The C++ runtime from Microsoft, which not all computers have |
| `Licenses.txt` | The licenses of the libraries. Keep it with the game |

## Limits

- There are three saved games. The player cannot choose when to save.
- A time trial plays in the game: **Reload** (R) tries again, and **Crouch** (C) goes on from the checkpoint after a crash. The menu of a campaign and Breakwater are only in AQUA.
- A saved game of a time trial begins the run anew. The best time holds until the game closes.
- Windows can show a warning when others open the program, because it has no signature.
- `data.pack` is compressed, but it is not secret. Pictures and sounds that are already compressed stay as they are. To see what is in it, run `Scripts/Unpack.ps1 <data.pack> <folder>`.
- A game from before the packs has a folder `data`. If you export to the same place again, the pack replaces it.
- Pictures, sounds and models from mods come from strangers. AQUA checks the package, but the readers for these file types are the usual ones.
- An icon needs a project. A single scene gets the standard icon. Windows can show an old icon for some time after a new export.

`Player/main.cpp` is the program. `exportGame` and `packLevels` in the engine make the folder. To check them, run `Scripts/TestExport.ps1`, `Scripts/TestLevels.ps1`, `Scripts/TestProject.ps1`, `Scripts/TestSpeech.ps1` and `Scripts/TestMods.ps1`.
