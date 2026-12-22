# Export a game

Studio can make a game for Windows from the open scene. The game runs on a computer without Studio.

## Make the game

1. Set the body of the floor to **Static**.
2. Set the start. Add an object and give it the name `Player start`. Turn it to set the direction (its +Z side). The game does not show this object. Without it, the player starts where the view points.
3. If the scene has scripts, click **Build scripts** first.
4. Select **File → Export game...** and choose a folder. Studio makes a folder with the name of the project or scene, and opens it.
5. Double-click the program to try the game. To share it, send the full folder, for example as a zip file.

The command `export <folder> [name]` does the same.

- To update the game, export to the same place again. Studio replaces the old files. Close the game first.
- Studio does not write to a folder that has other files in it.
- Studio exports the scene as you see it, also when it is not saved.

## Play

| Key | Controller | Use |
|---|---|---|
| W A S D or arrows | Left stick | Walk |
| Mouse | Right stick | Look |
| Shift | Left stick button or left trigger | Run |
| Space | A | Jump |
| Esc | Start | Menu: Resume, Full screen, Quit |

A player who falls 60 m below the start goes back to the start. Start the program with `--vk` or `--gl` to use Vulkan or OpenGL.

## What is in the folder

| File | Contents |
|---|---|
| `<name>.exe` | The program, with your scripts |
| `data/` | The level, only the files that it uses, and the shaders |
| `*.dll` | The C++ runtime from Microsoft, which not all computers have |
| `Licenses.txt` | The licenses of the libraries. Keep it with the game |

## Limits

- One level for each game. It is always first person.
- Time trials, Breakwater and cutscenes are parts of Studio and are not in the game.
- Windows can show a warning when others open the program, because it has no signature.
- The files are not packed or encrypted. Their names stay the same.
- The program uses the standard icon, and has no sound.

`Player/main.cpp` is the program. `exportGame` and `packLevel` in the engine make the folder. To check them, run `Scripts/TestExport.ps1`.
