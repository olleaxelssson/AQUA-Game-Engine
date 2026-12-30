# Natural light: what was built and measured

2026-12-30. The research is in [README.md](README.md). It did not change. This file tells what is in the engine now.

## What you see

In the shade of trees it is darker than in the open, at the same exposure. The sky and what it lights are brighter on the side of the sun. A bright sign lights the wall across the street. A lamp that goes out no longer glows on in the fog.

![Forest](results/forest.jpg)

| Pictures | Show |
| --- | --- |
| [forest.jpg](results/forest.jpg) | The strongest comparison: the river in the shade, and the path |
| [street.jpg](results/street.jpg) | A wet street at night, also with the doorway outside of the picture |
| [sky-sides.jpg](results/sky-sides.jpg) | Gray cubes and metal balls, smooth to rough, at noon and at sunset |
| [weather.jpg](results/weather.jpg) | Seven hours and kinds of weather from one camera |
| [weather-change.jpg](results/weather-change.jpg) | Three hours and a storm in six seconds, one picture each second |
| [fog-lamp-off.jpg](results/fog-lamp-off.jpg) | The fog 8 pictures after a lamp went out |
| [rooms.jpg](results/rooms.jpg) | Two rooms with walls of 10 cm: one with a doorway of 0.8 m, one closed |
| [walkway.jpg](results/walkway.jpg) | The walkway of the study, which did not change |

All pictures come directly from the engine. They are only smaller, with a label above. Camera, exposure, tones, plants and weather are the same on both sides.

## Try it

**The quick way:** open `build/natural-light/Forest.level` in AQUA. It is a copy of the Forest with Natural light on. The folder `build` is not in Git, so make it again with the steps below if it is gone.

1. Open `Runtime/assets/Forest.level` in AQUA.
2. Open the command line, and enter `natural_light 32`. Or open **Rendering** and select **Natural light**.
3. Wait for one second. The light comes from a job.
4. To go back, enter `natural_light 0`, or use Undo.
5. Do not save the level if you want to keep the original.

The setting is `PostSettings::natural`, and `NATURAL` in a level. It is 0 in all old levels. The limits are 8 and 200 m.

## How it works

- **Leaves.** A RoomLight outdoors did not know the plants of a terrain. Now each kind of plant gives the area of its leaves and trunk to cubes of 0.5 to 1 m that stay in the world (`Runtime/src/leaves.hpp`). A ray loses light in each cube, and gets the light that the leaves throw on. This is also in RoomLight with `outdoors`.
- **The box of the level.** With Natural light, a box of up to 24 x 12 x 24 points (24 x 9 x 24 at 32 m) goes along with the camera. A RoomLight that somebody made always wins. One with `outdoors` takes its place.
- **Small things.** A crate or a post is smaller than the space between two points. In this box it holds back a part of the light, as leaves do. As a wall, it gave hard edges.
- **Corners.** In a corner of a room, the nearest point can be outside, past both walls. The shader now takes the point whose own walls enclose the place. It does this only in this box, and only near corners.
- **Signs.** Each point looks at small bright things directly. With 160 rays, only some points met them, and the wall got spots.
- **Sky.** `buildEnvironment` gets the side of the sun and the mean of the clouds (`SkySide`). The light on things and the reflections come from the same picture. The disc of the sun is not in it, because that light has its own shadows.
- **Fog.** Nine tenths of the light in the fog come from the pictures before. Around a lamp that changed, the new picture gets more (`airChanges`). This is on for all levels with Light in fog.

## The study, measured again

| Observation | Result |
| --- | --- |
| Plants do not change a RoomLight outdoors | True before. Now 390 plants take 27 % and 10,000 take 53 % of the green light that comes down in the middle of the Forest |
| A roof does | True, before and now. It holds back more than a tree |
| The walkway changes with RoomLight and its reflections | True, and the picture is the same as before |
| A closed room in the open, walls of 10 cm | Mean green 71 of 255 before (the sky lit it), 0.1 now. Without the change for corners it was 44 |
| The old picture is repeatable | Two runs of 12 views: no pixel differs |
| The setting off is the old picture | 12 views: no pixel differs |

The leaves against real triangles, for `tree.glb` and 700 rays: 85.5 % of the sky comes through the triangles, 85.5 % through cubes of 0.5 m and 80.8 % through cubes of 1 m.

## Cost

RTX 3050 OEM, driver 32.0.16.1060, i5-13400F, Windows 11, no VSync. Forest, revision 471a670 with local changes. Old and new by turns, 400 pictures each. Milliseconds, mean of the runs.

| Picture | GPU old | GPU off | GPU on | 95 % of pictures old | on |
| --- | --- | --- | --- | --- | --- |
| 1920 x 1080, D3D11, 390 plants | 5.65 | 5.69 | 5.97 | 5.94 | 6.25 |
| 1920 x 1080, D3D11, 10,000 | 6.19 | 6.21 | 6.59 | 6.46 | 6.94 |
| 1920 x 1080, D3D11, 10,000 from above | 5.47 | 5.50 | 5.84 | 5.75 | 6.12 |
| 1920 x 1080, D3D11, 10,000, walking | 6.51 | 6.53 | 6.84 | 7.08 | 7.54 |
| 1280 x 720, D3D11, 10,000 | 3.90 | 3.90 | 4.04 | 4.14 | 4.29 |
| 2560 x 1440, D3D11, 10,000 | 9.57 | 9.59 | 10.00 | 9.86 | 10.32 |
| 1920 x 1080, D3D12, 10,000 | 7.62 | 7.60 | 7.84 | 8.13 | 8.34 |
| 1920 x 1080, Vulkan, 10,000 | 6.10 | 6.17 | 6.44 | 6.41 | 6.76 |
| 1920 x 1080, OpenGL, 10,000 | 7.95 | 7.82 | 8.34 | 8.47 | 8.86 |

- On D3D11 at 1080p, Natural light takes **0.32 to 0.40 ms**, about 6 %. The processor takes at most 0.12 ms more in each picture.
- The slowest picture while walking was 9.1 ms, and 10.4 ms with the old engine. Pictures of about 1 s come only in the first run of a graphics API, also in the old engine.
- One update takes 0.53 to 0.61 s, and a sky with sides 0.07 s. Both run on a worker. Only one of each runs at a time. The old light stays until the new light is ready.
- The box moves on each 8 m. The light at a place then changes by 0.2 % in the mean, and by 4 % at most.
- The texture of the light is 1.6 MB for this box. While an update runs, the program takes up to 62 MB more. After seven updates it keeps no more than after one (6 MB).
- Fog, the worst block of 32 x 32 pixels, 8 pictures after a lamp went out: 66 steps of 255 before, 1.9 now. When nothing moves, the noise is the same as before (0.036).

## Checks

- New: `leafShade` (features), sides of the sky in `environment` (core), `Tests::naturalLight` (gpu), and `Scripts/TestNaturalLight.ps1` (command, limits, undo, save, play, stop, and exported games on three graphics APIs).
- All test programs of the engine pass: core, features, projects, scripts, collector and host, detail and forest on three graphics APIs, and gpu on four.
- The part for corners fails with the shaders from before that change (1,063 lit pixels, limit 327) and passes now (128).
- Studio: TestNaturalLight, TestDeveloper, TestWeather and TestExport pass. When four ran at the same time, TestDeveloper and TestExport failed once from a time limit and a file in use. Alone, both pass.
- The programs that measured this are in [tools](tools). They expect the folder `build/lighting`, with the old engine in `base` and the new one in `out`.

## Ready, and what is left

**Ready:** leaves in the light outdoors, Natural light in Studio and in exported games, the sky with sides, signs, and the fog that follows its lamps.

**Use with care:** values over 48 m. The points are then more than 4 m from each other. A house gets better light from a RoomLight of its own: the light from a door or window is too coarse here.

**Left:**

- Fog has the light of the open sky, also under trees. The ground there gets darker, and the haze over it does not. In thick fog this shows, for example at sunrise.
- With a low sun, the ground gets up to a fifth more light from the sky than before, because the sky near the sun is brighter.
- In a RoomLight with a small spacing, things of the same size as the spacing still have hard edges in the light. See the pillars of the walkway. This did not change, so that old levels keep their look.
- Reflections of the picture (`mirrors`) still have steps along the edge of small bright things.
- A very fast vehicle can leave the box before the next light is ready. The sky then lights things, as before.
- In a split screen, the box goes along with the first player only.
- Not measured: the cards of other makers, and a whole game with Natural light.
