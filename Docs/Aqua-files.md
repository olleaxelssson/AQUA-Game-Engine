# AQUA files

AQUA has two file types of its own. Both are text files.

| File | Use |
|---|---|
| `<name>.aqua-proj` | A project. It is in the project folder. Double-click it to open the project in the editor. |
| `<name>.aqua` | A launcher. It starts a game, or opens the editor in a special way. |

## Open them with a double-click

1. Start **AQUA.exe** and select **Settings**.
2. Click **Open .aqua files with AQUA**.

Do this once, and again if you move the engine folder. It applies to your Windows user only. Without it, drag the file onto **AQUA.exe**, or write `AQUA.exe "Play Flux Run.aqua"` at a command prompt. Options can follow the file, for example `--vk`.

## Write a launcher

The first line is `AQUA1`. Then use one line for each instruction. Paths start at the folder of the file.

| Line | Result |
|---|---|
| `game "Highland"` | Starts this program from `build/cmake/bgfx`. Use it alone. |
| `project "Projects/Flux Run"` | Opens this project |
| `play` | Starts the game of the project |
| `open "Runtime/assets/Forest.level"` | Opens this scene |
| `commands "Scripts/Forest.txt"` | Runs the developer commands in this file |

For example, `Play Flux Run.aqua`:

```
AQUA1
project "Projects/Flux Run"
play
```

A launcher can only start games from the engine's build folder, not other programs.

## Earlier projects

Before, the project file was `project.engine`. AQUA still opens those projects. When it does, it replaces the file with `<name>.aqua-proj`.

## Build scripts

The files that build the engine, such as `Scripts/BuildStudio.cmd`, stay `.cmd` files. They make AQUA.exe, so they must work without it, and Windows cannot replace AQUA.exe while it runs.
