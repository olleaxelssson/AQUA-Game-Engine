# Input

`engine::Actions` in `Runtime/include/engine/input.hpp` gives names to keys and controller buttons.

## Change the controls of a game

1. Make a text file named `Controls.txt` in the folder of the game: `Engine-My-Games/Slipline/` or `Engine-My-Games/Emberline/`.
2. Write one action on each line: the name, then its keys and buttons.
3. Start the game again.

```
jump   Enter PadA
side   L J:-1 PadLeftX
```

- An action that is not in the file keeps its default keys. An action in the file loses all of its default keys.
- `:-1` pushes in the opposite direction. `:0.5` pushes half as much.
- `#` starts a comment.
- If the file has an error, the game uses the default controls and shows the line number on the title screen.

| Game | Actions |
|---|---|
| Slipline | `steer` `gas` `brake` `choose` `enter` `back` `restart` `next` `ghost` `camera` `sound` |
| Emberline | `ahead` `side` `turn` `tilt` `jump` `use` `drop` `walk` `confirm` `skip` `pause` `sound` |

The mouse always turns the camera in Emberline.

## Names

- Letters and digits: `A` to `Z`, `0` to `9`.
- Keys: `Esc` `Enter` `Tab` `Space` `Backspace` `Up` `Down` `Left` `Right` `Insert` `Delete` `Home` `End` `PageUp` `PageDown` `Shift` `Ctrl` `Alt`.
- Mouse buttons: `MouseLeft` `MouseRight` `MouseMiddle`. Only in games that AQUA exports.
- Controller buttons: `PadA` `PadB` `PadX` `PadY` `PadShoulderL` `PadShoulderR` `PadThumbL` `PadThumbR` `PadUp` `PadDown` `PadLeft` `PadRight` `PadBack` `PadStart`.
- Sticks and triggers: `PadLeftX` `PadLeftY` `PadRightX` `PadRightY` `PadTriggerL` `PadTriggerR`. Right and up are positive.

## Let players choose keys

Call `bind(action, direction, pushed())` after an update in which a key went down, and save `text()` to the player's file. `Player/main.cpp` has a menu for it.

## Use it in a program

Make an `Actions` with the default bindings, in the same format as the file. Call `load` with the player's file. Call `readEntryInput(actions, &mouse)` from `Runtime/host/entry_input.hpp` once for each frame, after `processEvents`. Without the second argument, mouse buttons do nothing. Then read `value`, `down`, `pressed` or `released`, and show `label` in hints. A host without the bgfx entry layer calls `set` and `update` itself.

A key or button that goes down and up again while the game draws one picture still counts, also when the game is slow.

The sticks of a controller have a small dead zone in the middle. From its edge, the movement begins slowly in each direction, also between the axes.

Controllers must support XInput. All connected controllers control the same player. In a level with a **SecondPlayer**, each of the other players takes a controller of their own, see [Components.md](Components.md).

## Vibration

- To make the controller vibrate, add the component **Rumble**, see [Components.md](Components.md).
- In an exported game, the controller vibrates only while the player uses it, and not in the menu. The player can change the strength in **Settings**.
- In **Play** in AQUA, a connected controller vibrates while you walk, also when you use the keys.
- In a program of your own, make a `PadRumble` from `Runtime/host/rumble.hpp`. Give it `Components::rumble()` in each frame, and `{}` while the game is paused.
