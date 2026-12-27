# Effects of many parts

An effect is one file, `.effect`. It has parts that work together: fire, smoke, sparks, a light and a sound. Each part can begin later, and the particles of one part can make those of another. For one simple stream of particles, use the component **Particles**: see [Components.md](Components.md#make-particles).

## Use one that is ready

1. Right-click in the Hierarchy and select **Effect**. AQUA has **Boom**, **Fire**, **Smoke**, **Sparks**, **Magic** and **Splash**.
2. The object has the component **Effect**. It plays in the 3D view while the object is selected.
3. To start it from a Switch, set `channel`. With `again`, it starts again after that many seconds. `size` makes the whole effect larger or smaller.

## Make your own

1. Select **Tools → Effect**, then **New**. Begin with one that is ready, or with **Empty**. For an object that has one of the engine, press **Change that of the object**: the object then has its own file.
2. Select a part in the list. **Part** adds particles, a light or a sound. An indented part is made by the part above it.
3. Set the numbers. Hold the mouse over a number to read what it does.
4. For **Made by**, select the effect or a part that is before this one. **When** is the moment: when a particle is born, on its way, when it hits, or at its end. For "when it hits", the other part needs **solid**.
5. Select **Size**, **Opacity** or **Speed** to change a curve. It goes from the birth at the left to the end at the right. Click to add a point, and drag it. Drag the blue handle to bend the curve. The right button takes a point away, or makes a bent handle straight.
6. Click the color bar to add a color. Two colors that are far apart, such as orange and blue, are grey in the middle. Select the first one and press **Mix without grey**: AQUA adds colors between it and the next one, around the color wheel.
7. Drag the time bar below the picture to see one moment. Drag the picture to look around.

**Ctrl+Z** takes back one change. The file is saved after each change. **Put it in the level** makes an object with it.

A picture can hold many small ones, as in a flip-book. Set `columns` and `rows`. With `rounds` 0, each particle keeps one of them, by chance. With 1, each particle shows all of them once.

## Start one from a script

```cpp
world->effect("Boom", place);                     // One of the engine.
world->effect("Assets/Effects/Hit.effect", place); // One of the project.
```

The third value is the direction that is up for the effect, and the fourth is its size. The same seed and the same steps give the same effect.

## Limits

- 32 parts, and 5,000 particles for each part. 256 effects of scripts at the same time.
- One picture has at most 16,384 particles and pieces of tails, together with those of **Particles**.
- The pictures of a flip-book change at once. They are not blended.
- The window plays no sound. Start the game to hear it.
