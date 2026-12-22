# Firstlight

An incremental game on the engine. Strike a crystal for light, buy things that make more light, and brighten a floating island until the dawn comes.

## Play

1. Build once with `Scripts/BuildWorld.cmd`.
2. Start **Firstlight.aqua**.
3. Click the crystal, or press Space. Buy a firefly at 15 light.

- Keys: 1 to 6 buy, F buys Focus for stronger strikes, B changes the amount (x1, x10, Max), M sets the sound.
- Every 25 of a kind doubles that kind. The bar under its name shows the way.
- A falling star crosses the view about once each minute. Click it: everything gives five times as much for 20 s.
- At 50M light in one night you can call the dawn. The island starts over, and each ember adds 25% light for ever. More light gives more embers.
- The island earns half its light while the game is closed, for eight hours at most.
- The game is saved every 15 s and on exit in `Firstlight/Saves/night.txt`. To start again, delete that file. A damaged file is kept as `night.txt.damaged`.

An automatic player with four strikes per second needs 31 minutes to the first dawn and 16 to the second.

## Files

| File | Contents |
|---|---|
| `Firstlight/rules.h` | Prices, income, star, dawn, saving and the automatic player. No graphics. Change the balance here. |
| `Firstlight/scene.h` | Meshes made in code, the sky and the movement. |
| `Firstlight/sound.h` | Bells and the pad, through `engine::AudioStream`. |
| `Firstlight/main.cpp` | Window, input and screen. |

`Scripts/TestFirstlight.ps1` runs the rules, plays with a simulated mouse on Direct3D 11, and makes pictures on the three graphics APIs. Options for pictures: `--play <minutes>` and `--star`.
