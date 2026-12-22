# Emberline

Emberline is a third-person story adventure. This version contains the opening section only: *The Lantern Stair*. Start it with **Emberline.aqua**. Use `AQUA.exe Emberline.aqua --vk` or `--gl` to use a different graphics API.

Tove Halden is a lighthouse surveyor. Her brother Aksel went to the ruin at Skarn Point and did not come back. Juno waits in the boat and speaks on the radio.

## Play

| Control | Keyboard and mouse | Gamepad |
|---|---|---|
| Move | WASD or arrows | Left stick |
| Look | Mouse | Right stick |
| Jump, climb, reach for the next hold | Space | A |
| Use | E | X |
| Let go of a ledge | C | B |
| Walk | Shift | Move the stick a little, or LB |
| Skip a cutscene | Enter or Space | Y or A |
| Pause | Esc | Start or Back |
| Sound on or off | M | Press the left stick |

- To change the controls, see [Input.md](Input.md).
- Jump at an edge to catch it. She holds on by herself.
- On a wall, push up and she goes to a hold above. For a hold at the side, push to that side and press Space.
- After a fall you continue from the last safe place.
- Turn the mirrors to send the light to the door.

## Files

| File | Contents |
|---|---|
| `world.h` | Rules without graphics: level layout, movement, climbing, bridge, mirrors, story, and the bot for tests |
| `hero.h` | Skeleton, body and choice of animation |
| `scene.h`, `shape.h` | Geometry, textures and lights, all made in code |
| `sound.h` | Synthesized wind, sea, effects and score |
| `Data/*.sequence` | Cutscenes. The game reads them at each start of play |
| `Data/tove.clips` | Animation keys |

To change a cutscene, edit its text file and start the game. The format is in `Runtime/include/engine/sequence.hpp`. The clip format is in `Runtime/include/engine/animation.hpp`. An error names the file and the line.

## Test

Run `Scripts/TestEmberline.ps1` after `Scripts/BuildWorld.cmd`. A bot plays the section from the first shot to the last. The script then takes pictures on the three graphics APIs. `--bot SECONDS` starts the game with the bot, that many seconds in. Programs are silent when they take pictures.

## Limits

- Progress is not saved between runs.
- Speech is subtitles only. Faces do not move.
- The body is a smooth model made in code, not a sculpted one.
- The level layout is in C++, not in a Studio scene.
