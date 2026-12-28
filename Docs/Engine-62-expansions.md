# The 62 codes, and 14 of them expanded

Asked by Olle on 2026-12-28: take the 62 codes that came from the [100 engines](Engine-100-review.md) and expand the ideas behind them.

**The list.** All 62 were found. 57 have copied source in AQUA and 5 gave only an idea. The review, the [list of borrowed code](Borrowed-code.md) and the Git commits `Engine <number>, ...` name the same 62.

**The choice.** 14 are expanded: 17, 18, 24, 33, 46, 52, 55, 61, 65, 72, 77, 79, 82 and 93. Each of them did one half of a job and left the other half to the user. The other 48 are at the end, each with its reason.

**The source.** The new code is our own, on top of what was borrowed. No source of another engine was opened for it. Formulas from public standards (CLDR, PNG, STL, the panorama note) are named in the entry.

**The tests.** Four new parts of `FeatureTests` hold the checks: `expandedScreens`, `expandedShapes`, `expandedLooks` and `expandedMotion`. They stand together in `Runtime/tests/features.cpp`, with the number of the engine beside each part. Run one alone from `build/run`:

```powershell
../engine/Runtime/FeatureTests.exe D:/Github/Engine/Runtime/assets expandedMotion
```

| Code | In one line | Where |
|---|---|---|
| [17 Axmol](#17-axmol-dials-that-begin-anywhere) | Dials that begin at any angle, cover a part of a turn and go both ways | `dialOf` |
| [18 GamePlay3D](#18-gameplay3d-the-air-holds-a-car-back) | Air drag, and a slipstream behind other cars | `Drive` |
| [24 Filament](#24-filament-white-balance-from-a-color-you-point-at) | White balance from a color that should be white | `balance` |
| [33 Skylicht](#33-skylicht-a-slice-of-a-round-shape) | Half columns, slices and round benches | `latheMesh` |
| [46 Thunder](#46-thunder-engine-bars-from-all-sides) | Bars from the right, the top and the middle | `filledRegion` |
| [52 StereoKit](#52-stereokit-stl-the-other-way-for-a-3d-printer) | Save as STL, with a check that a printer can use it | `writeStl` |
| [55 Fling](#55-fling-places-in-a-row-and-five-more-languages) | 1st, 2nd, 3rd, and five more languages | `ordinalCategory` |
| [61 Radium](#61-radium-round-but-with-sharp-edges) | Rounding that keeps sharp edges | `HandShape::subdivide` |
| [65 OSPRay](#65-ospray-a-round-picture-that-says-what-it-is) | A 360 degree picture that viewers know | `noteRound` |
| [72 appleseed](#72-appleseed-a-real-sky-for-each-hour) | The real sky follows the clock of the game | `setAir` |
| [77 Skia](#77-skia-black-from-each-side) | Wipes and strips from all four sides | `wiped`, `drawFilm` |
| [79 Solar2D](#79-solar2d-the-circle-closes-on-somebody) | The circle closes on an object | `Sequence::Frame::middle` |
| [82 Drag\[en\]gine](#82-dragengine-a-pull-to-a-line) | Particles pulled to a line: tornado, beam | `pull_line` |
| [93 IceShard](#93-iceshard-colors-that-go-together) | Five colors that go with a color | `matching` |

## 17 Axmol: dials that begin anywhere

**The original idea.** Axmol gave two things: frames that keep their corners (`border`), and a picture that shows a part of a turn, as the hand of a clock wipes it. AQUA used the second one for attack timers. It always began at the top, always ran with the clock, and a full one was always a whole turn.

**What it does now.** An **Image** with `filled` set to **Around** has two more fields. `dial_from` is the angle where it begins: 0 is the top, 90 the right side. `dial_wide` is how many degrees it covers when it is full, and below 0 it runs against the clock. A speedometer is `dial_from -135`, `dial_wide 270`. A timer that empties to the left is `dial_wide -360`.

`dialOf(around, begin)` makes the outline as a fan of triangles from the middle. It finds where a hand with a given angle meets the edge of the square: the direction, divided by the larger of its two sides. It then adds the corners of the square that lie between the two ends. A negative part is the same area seen from its other end, so there is one path for both ways.

**What it adds.** The code from Axmol cut the hand with each of five edges, and its top edge was split in two for the fixed start at 12 o'clock. A free start would have needed a split at any place. The new form has no split and is 15 lines in place of 33. An Image without `filled_by` can now also be a plain arc, which was not possible before.

**What it is connected to.** The value comes from `filledPart`, which it shares with 46. `ScreenShape::begin` carries the start to `Runtime/host/interface.hpp`, the one place that draws screens for the editor and for exported games. Old levels keep their look, because both new fields have the old behavior as their default. The entry in `Borrowed-code.md` now says that this function is written after Axmol, and is no longer a direct copy.

**Limits and open questions.**
- The cut goes through the middle of the box. For a dial whose hand turns around another point, use a larger picture with clear space.
- `corner` and `border` have no effect on a dial. For a ring, use a picture of a ring.
- The two ends are hard edges. A thin dial can show steps on a screen with few pixels.
- Tested: the area of five dials within a hundredth of the box, the exact ends of a speedometer, and the way from field to shape. Six dials and bars were looked at in the editor on Direct3D 11, not in an exported game.

## 18 GamePlay3D: the air holds a car back

**The original idea.** GamePlay3D is one of the five that gave only an idea: air that presses a fast car on the road. AQUA has it as `downforce`. It helps in bends and does nothing on a straight road.

**What it does now.** `drag` of **Vehicle** is how hard the air holds the car back at 100 km/h, in m/s². The force grows with the square of the speed, as real air does: at 200 km/h it is four times as much. `slipstream` is the part of that drag that is gone right behind another vehicle.

`Drive::shelter` finds the best shelter in each step. Another vehicle counts when it is ahead within 25 m, less than 2 m to the side of the way that the car goes, and drives the same way with at least half of the speed. The shelter fades in a straight line with the distance and with the way to the side. The car of the player also keeps the number `slipstream`, so `{slipstream%}` in a Text shows it.

**What it adds.** Races get a reason to follow and then to overtake. In the test, three equal cars drive for 12 seconds with `drag 4` and `slipstream 1`:

| Car | Speed after 12 s |
|---|---|
| No drag | 32.5 m/s |
| Drag, alone | 25.1 m/s |
| Drag, 10 m behind another | 28.2 m/s |
| Drag, another one 6 m to the side | 25.1 m/s |

**What it is connected to.** It uses the poses of the physics world and the same `impulse` as `downforce`. The two work against each other in a good way: `downforce` lets a car keep its speed in a bend, `drag` limits the speed that it takes there. The numbers of the kept value work with bars (46) and dials (17). Cars that the computer drives get the same shelter, as they are Vehicles too.

**Limits and open questions.**
- The list of other vehicles is made when the game starts. A vehicle that a script adds later gives no shelter. This is the first thing to change if a game makes cars while it runs.
- Distances are from middle to middle. For trucks of 15 m, the 25 m are short.
- Walls and tunnels do not matter: a car on the other side of a thin wall still gives shelter.
- Each car looks at each other car. That is nothing for 20 cars. It was not measured with hundreds.
- `drag` is 0 at the start, so no existing game drives in another way. Whether 2 or 4 feels best in Slipline is open: nobody has driven it by hand yet.

## 24 Filament: white balance from a color you point at

**The original idea.** Filament gave the matrix that changes the light from one white to another, as a camera does. AQUA has two sliders for it: `warmth` and `magenta`. You must find the right pair by eye, and the two change each other.

**What it does now.** The command `white <color>` does the search. Give it the color that a white or grey thing has on the screen now, such as `white #bdb8ad`. It sets both sliders so that this color becomes grey, prints them, and says how much of the cast is left when the sliders cannot take away all of it. One undo takes it back.

`balance` in `Runtime/src/lighting.cpp` first removes the balance that the scene has now: it solves the 3 x 3 matrix for the light before it. Then it looks for the pair with the least color left. It tries 25 places around the best one, makes the steps 40 % smaller, and does this again until a step is below 0.0001. That is about 425 small matrix products, so the result is there at once.

**What it adds.** It turns a slider into an answer. The first removal matters: without it, a second `white` on a corrected picture would measure the wrong light and drift. The test begins from three different balances, gets each to less than 1 % of color, and then checks that grey stays grey.

**What it is connected to.** It calls the same `whiteBalance` that fills the matrix for `fs_tonemap.sc`, so the search and the picture cannot disagree. It reads the color with `readColor` (45), so `#bdb8ad` and color names both work. It goes through the history of the editor like all commands.

**Limits and open questions.**
- The sliders end at -1 and 1. A strong yellow of `#d1bd99` still has 26 % of its color left at the end. The command says so.
- It takes the color as if only the white balance had changed it. **Tint**, the tone curve and the split colors (4) also change colors and are not removed. For the best result, set them after.
- You must read the color from a picture yourself. A pipette that takes it from the view would be the next step. It was left out, as the editor cannot read one pixel of the view back yet.
- The way was tested with numbers and through the command line. No photo with a grey card was used.

## 33 Skylicht: a slice of a round shape

**The original idea.** Skylicht gave the lathe: an outline turned around an axis makes a vase or a column. It always made the full turn. A half column on a wall or a round bench was not possible.

**What it does now.** `turn` of **Lathe** says how many degrees it goes around, from 1 to 360. Below 360 the piece is closed by two flat sides. So 180 is a half column for a wall, 40 a slice of a cheese, and 270 a round bench with a way in.

`latheMesh` divides the smaller angle by `sides`, so a slice stays as fine as you ask. The flat sides need more care, because the outline of a bowl or a bottle bends inward. It is handed to `HandShape::triangles`, which AQUA already uses for faces with any outline. Each flat side gets its own light and the picture of the material in meters.

**What it adds.** Beside the look, the piece is a closed body. The test makes all five shapes with 45, 180 and 270 degrees. It compares the volume with the full shape (within 0.2 %), checks that every triangle faces out, and finds no open edge. The second and the third are what a normal test of a picture would miss.

**What it is connected to.** The open edges are counted by `writeStl` (52), so the two entries check each other: a quarter of a vase can go to a 3D printer. The flat sides use the code of Edit shape (61). A Static body takes the same triangles, so you can sit on the bench and walk into the opening.

**Limits and open questions.**
- The start of the turn is fixed. Turn the object to place the opening.
- All around, the picture is fitted to meet itself. On a piece it is not, and it can end in the middle of a brick.
- `sides` belong to the piece: a slice of 10 degrees with 32 sides has far more triangles than it needs.
- A column shows a few dark specks at its foot in the editor. They are there with a full turn too, so they are older than this change. The cause was not looked for.
- Looked at in the editor on Direct3D 11 with five shapes. The body was not walked on for a piece, only for the full bowl in the older test.

## 46 Thunder Engine: bars from all sides

**The original idea.** Thunder cuts the region of a picture by a value, so a bar fills without being squeezed. AQUA had it from the left and from the bottom.

**What it does now.** `filled` of **Image** has three more choices: **From the right**, **From the top** and **From the middle to both sides**. The right one is the bar of the second player in a fighting game, which empties to the middle of the screen. The top one is a curtain or a cooldown that sinks. The one from the middle is a charge or the breath under water.

`filledRegion` works on the four edges of the part that shows. Each choice moves one edge, and the middle moves the left and the right one by half of what is missing. An edge can only move inward, so a bar in a list that scrolls is still cut by the list.

**What it adds.** Two players can face each other with the same picture. Before, both bars had to empty in the same direction.

**What it is connected to.** The value and `full` come from `filledPart`, as for the dials of 17. **Around** keeps the number 2, and the new choices have 3, 4 and 5. So saved levels keep their meaning, and the order in the menu is by age and not by side.

**Limits and open questions.**
- The value jumps at once. A bar that follows slowly, with a pale rest that shows the last hit, would need a memory of the old value for each bar. A script can do it with two Images and `keep`.
- The bar has one color. A change to red at a low value needs a second Image or a script.
- With `border` or `corner`, the cut is straight and goes through the frame. Put the frame in an own Image above.
- Tested: the four edges for each new choice at a fifth of the value, after a save and a load, and by eye in the editor.

## 52 StereoKit: STL the other way, for a 3D printer

**The original idea.** StereoKit gave the reader for STL, the format of CAD programs and 3D printers. AQUA could open such files and could not write one.

**What it does now.** The menu beside the name of an object has **Save for a 3D printer...**, and the command `stl <file>` does the same. It writes the selection and all in it as one binary STL. The file is in millimeters, Z points up, the shape stands on the ground and its middle is at 0. AQUA then says the size, and how many edges are open.

`writeStl` in `Runtime/src/make.cpp` walks through the visible objects under the selection. It takes the real triangles of models, built-in shapes, shapes by hand, roads, lathes and terrain. Three things need care:
- **Outside.** A printer finds the inside by the order of the corners. Some shapes of AQUA have theirs the other way, and only their light says what is outside. So each triangle is turned to agree with its light.
- **Up.** Y and Z change places, which mirrors the order of the corners. They are written in the other order to make up for it.
- **Holes.** Every edge of a closed shape is used twice, once each way. Each use adds or takes one. What is not 0 at the end is an open edge.

**What it adds.** AQUA becomes a tool for real things: a shape by hand can leave the screen. The number of open edges saves a failed print. All eleven built-in shapes were written and read back: ten are closed, and `@sheet` has 4 open edges, which is right for a flat sheet.

**What it is connected to.** `readStl` from the original reads the file back in the test, so the two check each other: the same volume, size and place. It uses the same list of objects (`topmost`) as **Save as GLB**, and the pieces of 33 and the shapes of 61 are natural input. GLB stays the format for Blender, as STL has no colors.

**Limits and open questions.**
- Shapes that overlap are written as they are, not joined. Most slicer programs join them. This was not tried with one.
- The size is the size in the game. A house of 6 x 8 m becomes 6000 x 8000 mm. Scale it in the slicer, or scale the object first.
- `readStl` takes numbers as millimeters only when one is above 10. A thing smaller than 10 mm to each side comes back into AQUA a thousand times too large. Other programs are not affected.
- Characters with bones are left out, as they have no fixed pose.
- An edge is found by its place, rounded to a thousandth of a millimeter. Two shapes that share an edge exactly can hide a hole. This is rare, and it was not solved.
- The menu opens a window of Windows, which the tests cannot press. The same function was tested through the command.

## 55 Fling: places in a row, and five more languages

**The original idea.** Fling gave the rules by which languages choose a word for a number: 1 coin, 2 coins. A text can say `{coins} {coins|coin|coins}`.

**What it does now.** A `#` after the name asks for the word of a place: `{place}{place#|st|nd|rd|th}` shows 1st, 2nd, 3rd, 4th, 11th, 21st and 112th. A translation gives its own forms, and has as many as the language needs: two in Swedish (`2:a`, `12:e`), two in French (`1er`, `2e`), one in German or Polish.

The second part is new counting rules for Slovenian, Welsh, Irish, Maltese and Icelandic. Fling has none for them, and AQUA gave them the English rule. Welsh has six forms.

**What it adds.** A place is not a count, and languages that look simple for counts are not simple for places: English has two forms for coins and four for places. `ordinalCategory` holds these rules beside `pluralCategory`. `pluralOf` then finds which of the forms a language uses at all, and in which order, in the same way for both. So nobody has to write empty forms.

**What it is connected to.** Texts of menus, stories and subtitles go through `fillText`, so all of them know the new form. The code of the language comes from the first row of the table. It fits to 18: a race with a slipstream has a place to show.

**Limits and open questions.**
- The rules follow the public CLDR tables, written from knowledge of them. They were tested against 34 numbers that were chosen by hand, not against the CLDR files, because that would need a download. Nobody who speaks these languages read a text.
- Languages with a gender for places, such as Spanish `1.º` and `1.ª`, need one text for each gender.
- Arabic and Hebrew stay out: AQUA cannot draw their letters from right to left. Rules for them were written, and then taken out again for this reason.
- Whole numbers only. A place of 2.5 counts as 2.

## 61 Radium: round, but with sharp edges

**The original idea.** Radium gave Catmull-Clark subdivision. **Round** in Edit shape makes any shape softer. It makes everything softer: a cylinder loses its flat ends and becomes a bean.

**What it does now.** **Soften** does the same, but edges with a bend of more than 40 degrees stay. The command `shape soften 60` takes another angle. A cylinder with few sides becomes a rounder cylinder, and its ends stay flat and sharp.

`subdivide(sharp)` measures the bend at each edge from the two faces beside it. The original has a rule for the rim of a hole: points on it only follow the rim. A sharp edge now uses the same rule, so it becomes a smooth line but does not melt into the faces. A corner where three or more sharp edges meet stays exactly where it is. A face with only sharp edges around it keeps its flat light.

**What it adds.** Things made by people have both: a cup is round and has a rim. With numbers from the test, for the built-in cylinder:

| | Volume | Width of its end |
|---|---|---|
| Before | 0.773 m³ | 0.5 m to the middle |
| **Soften**, two times | 0.759 m³ | 0.491 m |
| **Round**, one time | 0.478 m³ | no flat end |

**What it is connected to.** With 180 degrees, all of it is the old **Round**, corner for corner; the test compares both. The older tests of 61 (exact places, 50 random closed shapes) still pass. The result goes on to bevel, materials, GLB and STL (52) like each shape by hand.

**Limits and open questions.**
- The angle is for the whole shape. You cannot mark one edge as sharp yet. That needs a value for each edge in the saved shape, and all tools would have to keep it.
- A cylinder with 6 sides has bends of 60 degrees at its side, so 40 keeps them as corners. Give a larger angle there, such as `shape soften 70`.
- Light: AQUA keeps smooth light for a face, not for an edge. Two smooth areas that meet in a sharp edge mix their light there. A cylinder is right, as its ends are flat.
- Each use makes four times as many faces. The tool has the same limit as **Round**.
- Pressed in the editor by a test script on a box, and measured and looked at on a cylinder. Its look on a complex shape was not judged by eye.

## 65 OSPRay: a round picture that says what it is

**The original idea.** OSPRay gave the way of a pixel in a 360 degree picture. Photo mode saves such a PNG with **Use**. The picture was right, but the file did not say what it is. The review noted this: "Some pages need to be told."

**What it does now.** The file has the note that Google made for photo spheres and that most viewers read: the projection, the full size and the part that the picture covers. Viewers and web pages that know this note can then open it as a place to look around in, not as a bent strip.

`savePng` has a last value `round`, which Photo mode sets for pictures from six sides. `noteRound` adds a text chunk (`iTXt`) with the XMP note right after the first chunk of the PNG, and gives it the checksum that PNG asks for. It is added to the temporary file before that takes the place of the old one, so an error leaves no half file.

**What it adds.** One step less for the player: no program is needed to add the note by hand. The picture itself does not change. The test reads each chunk of the file with an own checksum and compares all pixels with those before.

**What it is connected to.** It uses `writeFile` and the safe replace of `savePng`, which all pictures of AQUA use. A normal photo gets no note, and the test checks this too. The picture stays the one of the original: six sides, three frames each.

**Limits and open questions.**
- This was **not** tried with a real viewer. The names in the note follow the public description by Google. Some sites read the note only from JPEG files. For them, a change of the format is needed, and AQUA writes no JPEG.
- The note does not say where north is, so viewers begin at the middle, which is ahead of the camera.
- No stereo, as before.
- The pictures that `TestCharacter.ps1` takes in an exported game on Direct3D 11, Vulkan and OpenGL all have the note.

## 72 appleseed: a real sky for each hour

**The original idea.** appleseed gave the sky of Preetham: colors for the zenith, the horizon and the sun from the height of the sun and the haze. AQUA had it as a button that sets the colors once. A game with a day that passes (**Day**) mixed the colors of the level with one orange for the evening and one dark blue for the night.

**What it does now.** `haze` of **Day** joins the two. Above 0, the colors come from the real sky for every moment: 2 is clear mountain air, 10 is thick haze. At 0 all is as before.

`setAir` asks `realSky` with the place where the sun is at that hour. The formula has no sky for a sun below the horizon, so it is asked for a sun just above it, and the result fades into the night of AQUA with the same curve that the day uses. The light of the sun gets its color from the same call: almost white at noon, deep orange before it sets.

**What it adds.** The evening is no longer one orange that is laid over the level. The colors come from one physical model, so the haze that makes the horizon pale also makes the sun redder. The test walks through 24 hours in steps of 4 seconds. No color changes by more than 0.007 in a step, so no jump can be seen, also at sunrise.

**What it is connected to.** Rain and snow make the zenith and the horizon grey after this step, so bad weather covers a real sky as it covers the old one. `startAir` shows the first hour before the game begins. The balance of 24 can take an evening cast away again when a scene needs it.

**Limits and open questions.**
- The model is made for a sun that is up. The last minutes of the evening are a mix, not physics. There is no blue hour with its own colors.
- Values below 2 count as 2, as in the original.
- With haze, the colors of the level for the day are not used. An alien green sky needs `haze 0`.
- The cost is one evaluation of the formula for each frame. It is small, and it was not measured.
- Looked at in the editor at 8, 12 and 17:36 o'clock with haze 0 and 3, on Direct3D 11. With 3, noon is paler than the old look. This is right for the model, and some will like the old blue more.

## 77 Skia: black from each side

**The original idea.** Skia gave two ways for the black of a cutscene to come: a soft edge that sweeps over the picture, and strips like blinds. Both only went from the left to the right.

**What it does now.** Both can come from the left, the right, the top or the bottom. In the cutscene editor, a fade **From a side** or **In strips** has the list **Comes from**. In the file it is `fade 2 1 sweep from right`. Strips from the top are real blinds, which close downward.

The math of the soft edge stays in `wiped`, which works along one line. The new `side` chooses what that line is: the width for left and right, the height for top and bottom. `drawFilm` turns the list of edges around for the right and the bottom. So there is one calculation for four sides, and not four copies.

**What it adds.** A cut can now follow the motion: when someone leaves to the right, the black comes after them from the left, and the next scene opens the same way. Before, half of these cuts went against the motion.

**What it is connected to.** The editor, exported games and movies all call `drawFilm`, so they show the same. The word stands after the shape in the same place where 79 has `on`. A file without the word means the left side, and a file that uses the left side is written without it. So old files stay as they are, byte for byte.

**Limits and open questions.**
- Four sides, no free angle. A slanted edge needs a shape with corners in place of bars.
- The number of strips is fixed at twelve. From the top on a wide screen they are thinner than from the side.
- The side belongs to the fade that comes. To leave to the same side, set it on the second fade too.
- Tested: the words in a file both ways, six wrong lines that are refused, and that strips from the bottom are laid along the height. The choice was clicked in the editor and read from the file. A sweep from the right, one from the top and strips from the bottom were looked at in the preview.

## 79 Solar2D: the circle closes on somebody

**The original idea.** Solar2D gave the iris: the black closes as a circle, as at the end of an old cartoon. It always closed on the middle of the picture. In a cartoon it closes on the face of the hero.

**What it does now.** A fade **As a circle** has the list **Around** with the objects of the scene and **Player**. In the file it is `fade 2 1 circle on "Hero"`. The circle follows the object while the fade runs, also when the object or the camera moves.

`Sequence::sample` asks for the place of the object in the world. `Frame::middle` turns it into a place on the picture, with the camera of that moment and its zoom. The circle must start large enough to be out of view, so `stops` now measures to the corner that is farthest from that place, and not half of the diagonal. An object outside of the picture gives the nearest point on the edge.

**What it adds.** The end of a scene can point at something: the hero, a clue, a door that will matter. It needs no work with coordinates, and it stays right when the shot is changed later.

**What it is connected to.** It uses the same list of places as the cameras that hold an object in view, so names, `Player` and actors that walk on marks work in the editor, in games and in movies. The words `on` and `from` (77) share one reader, which refuses `circle from left` and `sweep on "Hero"` with a clear message.

**Limits and open questions.**
- It takes the origin of the object. For a character that is the feet. Put an empty object at the head and use its name.
- When the object is behind the camera, or has no such name any more, the circle takes the middle of the picture. If the object goes behind the camera during the fade, the circle jumps. That did not seem worth an own rule.
- One circle at a time.
- Tested: the place on the picture for six positions, among them outside and behind, the distance to the farthest corner, and the file both ways. It was clicked in the editor, and the preview showed the circle around an object at the side of the picture.

## 82 Drag[en]gine: a pull to a line

**The original idea.** Drag[en]gine gave a force that draws particles to a point: a black hole, or magic that charges up. All particles end in one ball.

**What it does now.** `pull_line` pulls them to the green axis of the object, each at its own height. With `swirl` this is a tornado or a whirlpool. With speed along the axis it is a beam or a pillar of light. Without either it is a curtain that closes to a rope.

`pulled` did not change. Before the call, the middle is moved along the axis to the height of the particle, so the force has no part that goes up or down. `pull_reach` and `pull_fade` then count from the axis, and not from the point.

**What it adds.** A round force could not make a column, whatever the numbers were, because it always also pulled along the column. In the test, 200 particles rise 1 m in the time that they are drawn in. With the old pull, some are up to 0.42 m off that height. With the line, the difference is below 0.000001 m, and they come just as near.

**What it is connected to.** **Particles** and the parts of an effect have the field, and both go through the same line in `Emitter`. It works with `curl` from rbfx (3) and with `solid`. The axis is the one that the particles leave along, so when the object tilts, the tornado tilts.

**Limits and open questions.**
- The line has no ends. Particles far above are pulled as much as those in the middle, as long as they are within the reach.
- `swirl` turns around the same axis, but with a fixed speed. In a real whirl the inside is faster.
- `pull` does not work with `card`, the particles of the graphics card, and so `pull_line` does not either.
- The numbers were tested. Nobody has made a good looking tornado with it yet, and no example of it is in the project.

## 93 IceShard: colors that go together

**The original idea.** IceShard gave the way to OKLCH and back: a color as light, strength and hue, close to how the eye sees them. AQUA used it to mix two colors without grey.

**What it does now.** A right-click on the name of any color in the Inspector has **Goes with it**, with five colors as swatches: the opposite one, the two that are a third of the wheel away, and the two beside it. A click sets the color. Undo takes it back.

`matching` keeps the light and the strength and turns only the hue: by 180, 120, -120, 30 and -30 degrees. A screen cannot show every hue as strong as every other, so `gammut_corrected` from the original brings a color that is too strong back into range, and gives up strength before light. A color above 1, which glows, is scaled down first and gets its glow back after.

**What it adds.** On the usual wheel of RGB, the opposite of a yellow is a blue that looks much darker, so pairs do not fit. Here both have about the same light. That makes teams, traps and safe places, or the lamp and the shadow of a room, easy to choose without knowing about colors.

**What it is connected to.** It is in `Studio/fields.inl` beside **Warmth** (71), so materials, lamps, fog, particles and the colors of components all have it. A pair from it is a good input for **Dark parts** and **Bright parts** (4), and for **Mix without grey**, which is the other use of the same code.

**Limits and open questions.**
- A color with almost no hue (strength below 0.02) has no opposite. The menu then shows the same grey five times.
- The same light is a goal, not a promise. For a strong yellow no blue is as light. The test allows a factor of two.
- For people who see few colors, a pair with the same light is a bad choice: red and green become the same. Use different light, not only different hue, for things that must be told apart. AQUA does not warn about this.
- The five angles are common rules of taste. Nobody judged them for games made with AQUA.

## The 48 that were not expanded

There are three kinds of reason. **Complete**: the job is done, and more would be another job. **Blocked**: the next step needs something that AQUA or this computer does not have. **Low use**: the next step is clear, but no game or user has asked for it.

| Code | What AQUA has from it | Why not expanded |
|---|---|---|
| 1 ezEngine | Move to the grid of the world | Complete. Steps for turning and scaling are there through ImGuizmo |
| 2 Crown | Even frame time in games | Complete. More smoothing would add delay to the keys |
| 3 rbfx | Whirls in the air for particles | Blocked. The next step is the same on the graphics card (`card`), where the noise must be written again and compared on four graphics systems |
| 4 O3DE Atom | Own colors for dark and bright parts | Complete. A third color for the middle is what **Tint** does |
| 5 Wicked Engine | Hair and tails go around the body, fog from a distance | Blocked. No real character with such bones was tried yet. That comes before more |
| 6 OGRE-Next | Light of real lamps from IES files | Blocked. Lamps that are not round need a texture for each lamp, and the shader has all 16 places full |
| 7 Lumix | **Bend** in the Texture maker | Complete. It is one step in a chain with sliders |
| 9 Panda3D | A-law and µ-law sound files | Complete. It is a file format, and all of it is read |
| 10 Urho3D | Maps of Tiled | Blocked. Maps with slanted or six-sided tiles need Tiles that are not square |
| 11 Godot | Search, sums in fields, copy and paste, dropped files | Low use. Names of functions in sums were left out, as a field needs numbers only |
| 14 Overload | A name of its own for each copy | Complete. A name can only be free or taken |
| 15 Torque 2D | Equal gaps | Complete with 25: gaps and sides are the whole set |
| 16 Cocos2d-x | Bodies in the shape of a picture | Blocked. A wider outline and one cut into triangles need two packages that AQUA does not have (Clipper and poly2tri) |
| 20 Lumos | The adapting eye ignores small bright spots | Complete. More limits would be sliders that nobody can judge |
| 23 Acid | Old television and big pixels | Low use. It is one look, and its strength can be set |
| 25 Torque 3D | Line up sides | Complete, see 15 |
| 27 Diligent | Tighter shadow areas | Complete. The gain in sharpness was measured then: about 10 % less blur at the edge of a shadow. The next gain needs larger shadow pictures |
| 28 Donut | How shadow areas are divided | Complete. It works in the same function as 27 |
| 29 MiniEngine | Blur from motion | Blocked. The next step is a picture of half size, which adds passes and needs a measurement on slower graphics cards |
| 30 nCine | Sprite pictures back and forth | Complete. It is a third way beside once and again |
| 31 Atlas | Sound in the shape of a box | Low use. Other shapes can be made from more boxes |
| 34 Hyperion | Mountains in a terrain | Low use. `erode`, 64 and the brushes already change them after |
| 38 Hork | Maps of Quake | Blocked. The place of a picture on a wall is lost, because a shape by hand lays its pictures itself |
| 40 RaZ | Moves from BVH files | Complete. It is a file format |
| 41 Isetta | Round dead zone of a stick | Blocked. There is no controller here to feel a curve with |
| 42 FlexEngine | Sounds of nature that are calculated | Blocked. More sounds must be judged by ear, and nobody has listened to the present ones yet |
| 45 ÖbEngine | Names of colors | Complete. 24 uses it now for its command |
| 48 Yave | The right cursor of the mouse | Complete. Its other ideas, a search, handles and undo, are in AQUA |
| 49 Garden | A list that scrolls while you drag | Complete. The hierarchy is the long list in which one drags |
| 50 MoerEngine | A report after a crash | Low use. The next step is a fixed memory for the case that none is left, a second system for the same task |
| 51 Echo | A short press is not lost | Complete. A press is there or not, and now it is there |
| 53 olcPixelGameEngine | A 2D camera that stays in its box | Low use. Rooms with soft changes between them would be a tool of their own |
| 54 LÖVE | Letters from a picture | Blocked. Pairs of letters that stand closer (kerning) need an own layout for measuring, wrapping and drawing, as ImGui places the letters |
| 59 Oxylus | Old glTF materials | Complete. It is a change from one form to another |
| 63 EveryRay | Fur | Blocked. Wind and pictures for the length need places for textures, which this shader does not have |
| 64 Doriax | Slopes that slide | Complete. A version for a brush needs a brush that uses it |
| 68 pbrt-v4 | Fast light in rooms | Complete. It is a search tree, and faster ones would not change the picture |
| 69 Mitsuba | Glass with two faces | Complete. The next steps in Mitsuba choose rays by chance, and AQUA draws both faces at once |
| 70 Intrinsic | A place with its own look | Blocked. The sun and the sky by place would make shadows jump |
| 71 Cycles | Light from a temperature | Complete. Its menu stands beside the new one of 93 |
| 73 LuxCore | Light in rooms stops when it is good | Complete. It is a test for the end |
| 78 ThorVG | Pictures that move, from GIF files | Complete for GIF. SVG and Lottie are large and bring their own renderer |
| 86 o2 | A move goes through a key without a stop | Complete. Own curves do the rest |
| 87 Little Engine Vulkan | A cursor in an entry of a game | Low use. Marking a part of the text is the next step, and entries are names of a few letters |
| 90 Scion2D | A motion that springs | Complete. The way with an own curve can already pull back before it goes |
| 97 Explosion | Checks of a recorded play at the root of a drive | Complete. It was a fault in paths |
| 99 GlistEngine | Marks for color in texts | Blocked. Bold and italic need more fonts, and AQUA has one |
| 100 ETEngine | The line that you began comes back | Complete. Its other idea, letters with an outline and a glow, needs fonts of another kind |

## What could not be checked

- 18 and 82 were not played or judged by a person. Their numbers are right, how they feel is open.
- 65 was not opened in a viewer for 360 degree pictures.
- 52 was not opened in a slicer, and nothing was printed.
- 55 was not read by people who speak the languages, and not compared with the CLDR files.
- Pictures were looked at on Direct3D 11 in the editor. The other graphics systems ran the automatic tests only. The new looks were not looked at in an exported game.
