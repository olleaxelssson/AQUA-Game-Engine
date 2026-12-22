# Slipline

Slipline is a time-attack racer on roads above the sea. Start it with **Slipline.aqua**. Use `AQUA.exe Slipline.aqua --vk` or `--gl` to use a different graphics API.

## Play

Select a track. Press Enter. The clock starts after the countdown. Go through each checkpoint in sequence, then the finish.

| Control | Keyboard | Gamepad |
|---|---|---|
| Accelerate | W or Up | Right trigger |
| Brake, reverse | S, Down or Space | Left trigger |
| Steer | A, D or Left, Right | Left stick |
| Go back to the last checkpoint | Enter | A |
| Restart | R | Y |
| Pause, then track list | Esc | B or Start |
| Next track, after the finish | N | X |
| Change the ghost: your best, ace, off | G | Left shoulder |
| Change the camera distance | C | Right shoulder |
| Sound on or off | M | Back |

- To change the controls, see [Input.md](Input.md).
- Brake and steer together to start a drift. Release the brake to stop the drift.
- Yellow arrows on the road give a boost.
- Dirt has less grip than asphalt. Ice has much less grip.
- Loops need speed. A slow car falls from the top.
- A respawn gives you the speed that you had at the checkpoint. Respawn again within three seconds to start from a standstill.
- Steer in the air to turn the car before it lands.

The ace time comes from the built-in autopilot. Gold is 6% slower, silver 18% and bronze 40%. Changing the ghost during a run restarts the run.

Best runs are in `Slipline/Records`. Each file contains the inputs of the run. The game drives the inputs again to calculate the time. If you change a track, the game ignores the old records for that track.

## Make a track

1. Add a text file with the extension `.track` to `Slipline/Tracks`. The file name sets the position in the list. The list shows eight tracks.
2. Write one command on each line. Text after `#` is a comment.
3. Start the game. If a file is incorrect, the track list shows the line and the reason.
4. Run `build\cmake\bgfx\SliplineChecks.exe Slipline\Tracks`. It makes sure that the road does not go through itself and that the track can be completed.

| Command | Function |
|---|---|
| `name Text` | Track name. |
| `sky noon`, `dusk` or `dawn` | Light and colours. |
| `width 14` | Road width in metres, 6 to 40. |
| `rails on` or `off` | Side rails. |
| `surface asphalt`, `dirt` or `ice` | Road surface from this point. |
| `straight 80` | Straight road, length in metres. |
| `left 90 60 25` or `right ...` | Bend: angle, radius, and an optional bank angle. |
| `pitch 10 25` | Change the slope to 10 degrees in 25 metres. |
| `loop 15 right` | Full loop: radius, and the side where it ends. Set the slope to 0 first. |
| `jump 40 -3 -8` | Gap: length, height change, and an optional landing slope. |
| `boost` | Boost arrows on the next 9 metres. |
| `checkpoint` | Checkpoint. |
| `finish` | Finish. This must be the last command. |

The game does not start a track that the autopilot cannot complete.

## Code

| File | Contents |
|---|---|
| `track.h` | Track file format, road samples, and road contact. |
| `race.h` | Car, race rules, autopilot, records and medals. It runs at 120 Hz and has no graphics code. |
| `scene.h` | Road, car and scenery meshes for `engine::Lighting`. |
| `sound.h` | Engine, wind, tyre and signal sounds. |
| `main.cpp` | Window, input, camera, HUD and menus. |
| `checks.cpp` | Automated checks. |

Run `Scripts\BuildWorld.cmd` to build and `Scripts\TestSlipline.ps1` to test. `AQUA.exe Slipline.aqua --d3d11 --demo 2` shows the autopilot on track 2.
