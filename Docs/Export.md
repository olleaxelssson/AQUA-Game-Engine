# Export a game

Studio can make a game for Windows from the open scene, or from a project with more levels. The game runs on a computer without Studio.

## Make the game

1. Set the body of the floor to **Static**.
2. Set the start. Add an object and give it the name `Player start`. Turn it to set the direction (its +Z side). The game does not show this object. Without it, the player starts where the view points.
3. If the scene has scripts, wait until the status line shows **Scripts loaded**, or click **Build scripts**.
4. For your own icon, put a square picture with the name `Icon.png` in the project's folder, 256 x 256 pixels or more.
5. Select **File → Export game...** and choose a folder. Studio makes a folder with the name of the project or scene, and opens it.
6. Double-click the program to try the game. To share it, send the full folder, for example as a zip file.

The command `export <folder> [name]` does the same.

- To update the game, export to the same place again. Studio replaces the old files. Close the game first.
- Studio does not write to a folder that has other files in it.
- In a project, the game begins in the startup scene: **File → Set as startup scene**. The export has every level that an Exit or a Region leads to, see [Components.md](Components.md).
- Studio exports the open scene as you see it, also when it is not saved, if the game begins there. Save the other scenes first.

## Play

The player sees through the eyes of the character. To show the character from behind, or to add cutscenes, see [Components.md](Components.md).

| Key | Controller | Use |
|---|---|---|
| W A S D or arrows | Left stick | Walk |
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

Players can choose other keys in the menu, under **Controls**. The game saves them in `%APPDATA%\<name>\Controls.txt`, in the format of [Input.md](Input.md).

**Settings** has the sound, the speed of the mouse, the field of view, the vibration of the controller, the quality, the size of the textures (see [Textures.md](Textures.md)), the screen's rate and full screen. For players who need it: larger texts (up to 175 %), less camera shake, no motion blur, and other colors for those who do not see red, green or blue well. The game saves them in `Settings.txt`, in the same folder. **Quality: Low** has no ambient occlusion, no bloom and no smoothing, and shows distant models with fewer triangles.

**Graphics** in **Settings** has fifteen effects with four levels each: procedural noise, normal maps, roughness maps, ambient occlusion, soft shadows, subsurface scattering, water reflections, water caustics, rim light, volumetric fog, bloom, tone mapping, procedural sky, god rays and point lights. A level only has an effect where the scene uses it: an effect that the level or **Quality: Low** turns off stays off. **Graphics API** selects Direct3D 11, Vulkan, OpenGL or Direct3D 12 for the next start. If the computer does not have it, the game uses another one that works.

**Photo mode** is in the menu of a 3D level that has the component **PhotoMode**. The game stands still. The keys to walk move the camera, **Jump** and **Crouch** move it up and down, and the mouse wheel changes the zoom. **Attack** or **Enter** saves a PNG file in the folder `Pictures\<name>` of the player. **Esc** goes back.

The game saves by itself, and goes on at the same place the next time. It saves when the menu opens, at the entrance to another level, once each minute, and when the player quits. Levels that the player left through an **Exit** with `stay` are saved too. **New game** in the menu begins again and replaces the saved game that is played.

**Saved games** in the menu has three places, each with its level and time. Click another one to save this game and go on with that one. An empty place begins a new game. The next start goes on with the one that was played last.

- The files are `Progress.txt`, `Progress 2.txt` and `Progress 3.txt` in `%APPDATA%\<name>`, for each Windows user.
- It has the level, the place of the player, the kept values, and what moved, vanished or was switched, also in regions.
- If you export again with changed levels, players begin at the start of the game. The kept values stay.
- If the file is damaged, the game begins at the start and adds `.broken` to the name of the file.
- If a game stops with an error each time it starts, delete the newest of these files.
- A script that must remember something needs `save` and `load`, see [Components.md](Components.md).

A player who falls 60 m below the start goes back to the start. Start the program with `--vk` or `--gl` to use Vulkan or OpenGL.

## What is in the folder

| File | Contents |
|---|---|
| `<name>.exe` | The program, with your scripts |
| `data.pack` | The levels, only the files that they use, and the shaders, in one file |
| `*.dll` | The C++ runtime from Microsoft, which not all computers have |
| `Licenses.txt` | The licenses of the libraries. Keep it with the game |

## Limits

- There are three saved games. The player cannot choose when to save.
- Time trials and Breakwater are parts of Studio and are not in the game.
- Windows can show a warning when others open the program, because it has no signature.
- `data.pack` is compressed, but it is not secret. Pictures and sounds that are already compressed stay as they are. To see what is in it, run `Scripts/Unpack.ps1 <data.pack> <folder>`.
- A game from before the packs has a folder `data`. If you export to the same place again, the pack replaces it.
- An icon needs a project. A single scene gets the standard icon. Windows can show an old icon for some time after a new export.

`Player/main.cpp` is the program. `exportGame` and `packLevels` in the engine make the folder. To check them, run `Scripts/TestExport.ps1` and `Scripts/TestLevels.ps1`.
