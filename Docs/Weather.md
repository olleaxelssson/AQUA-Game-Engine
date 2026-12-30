# Weather that changes by itself

The component **Climate** changes the weather of a 3D level. A `.weather` file has the kinds of weather, their limits, and what can come next. You can add a kind of weather, or change the numbers, without code. Saint-Barthelemy (`Assets/Weather/Caribbean.weather`) is a full example.

For weather that you set by hand, use the component Weather. The two can be in one level: the stronger rain and the larger part of clouds count.

## Set it up

1. Make an object. Add the component **Climate**, and choose the `.weather` file.
2. For lightning, add a **Storm** to the same object. Climate sets its `every`. Give the object the sound of thunder, with **Start** Script and **Same everywhere**.
3. For each sound, make an object below it. Give the object a sound with **Loop**, **Start** Script and **Same everywhere**. Write its name in the part `[sounds]` of the file.
4. Put ships and boats below an object with the component **Afloat**.

## The file

```
[normal]                  # What a weather has when it does not say it.
minutes = 3 to 7
wind = 5 to 8

[fair]                    # The game begins with the first weather.
clouds = .3
next = rain 3, storm 1    # Rain is three times as likely as a storm.

[rain]
clouds = 1
rain = .4 to .7
next = fair

[sounds]
Rain sound = rain 0 0, 1 .8
```

A value is one number, or `low to high`. Each time a weather comes, it gets a value between them. `#` starts a remark. If a line is wrong, the Console says its number and the reason, and the level plays without the Climate.

| Name | Range | Effect |
| --- | --- | --- |
| `minutes` | .02 to 1440 | How long the weather stays, after the change |
| `fade` | 0 to 3600 | Seconds of the change to it |
| `next` | names, each with a number | What can follow. All need it, if there is more than one weather |
| `clouds` | 0 to 1 | Part of the sky |
| `gloom` | 0 to 1 | Dark clouds: less sun and a grey sky, also without rain |
| `rain` | 0 to 1 | Drops, wet ground, grey sky and fog. The wind blows the drops |
| `wind` | 0 to 60 | Meters per second. It moves clouds, rain, plants, each Cloth and each Afloat. Above 12, it pushes a player who has no wall on the windy side |
| `gusts` | 0 to 1 | How much wind and rain change from moment to moment |
| `fog` | 0 to .05 | More fog in each meter of air |
| `sea` | 0 to 10 | Times the wave height of each Water in the level |
| `lightning` | 0 to 60 | Flashes in a minute, from the Storm |
| `colors` | 0 to 2 | Strength of the colors of the picture |
| `warmth` | -1 to 1 | Cold to warm |

To make a material get wet in its own way, set **Takes up water** in the material, under **Surface effects**: 0.1 for asphalt, 0.8 for old wood. At 0, all materials look the same in rain.

The wind always goes to -x, as the clouds do (`windWay` in `studio.hpp`).

Each line in `[sounds]` has the name of an object, one quantity from the table, and amounts with their volumes. Between two amounts, the volume changes evenly. The quantity `height` is the height of the player over y = 0. The quantity `hour` is the time of the component Day, from 0 to 24. Two lines for one object multiply. The sound follows the picture, because it follows the same numbers.

## The changes

All values go softly from what they are at that moment to the new ones, so a change can begin in the middle of another. Rain and lightning come late in the change, and go early. Thus clouds are there before it rains.

## Force a weather

Each weather has a number: 1 is the first in the file. 0 lets the weather change by itself again.

- **AQUA, during play:** select the object. In the Inspector, choose `hold`. `fade` has the seconds for the change, and `pace` makes all of it faster. In the console: `values hold 7`.
- **Another script, a Button or a rule:** set the kept number `weather`. The kept number `weather.fade` has the seconds. If it is not there, the time is that of the file.
- **An exported game:** `--keep weather 7 0`. The last number is the time of the change in seconds of play. 0: the game begins with it. More than one `--keep` is possible: `--keep weather 7 0 --keep weather 1 5` shows the change from 7 to 1.

The Console of AQUA tells each change.

## Saved games

A saved game has the weather, the change that goes on, the time that is left, and the number for what comes next. If the names in the file changed since then, the weather starts again.

## Add a quantity

1. Add it to `WeatherPlan::Quantity` in `climate.hpp` and to `weatherQuantities` in `climate.cpp`, at the same place.
2. Use it in `Climate::show`.

The file, the changes, the sounds and the saved games then know it.

## Test

`FeatureTests assets weather` tests the rules, and each change from each weather to each other. Set `WEATHER_FILE` to test the file of a game: it also plays two weeks and prints how often each weather comes.
