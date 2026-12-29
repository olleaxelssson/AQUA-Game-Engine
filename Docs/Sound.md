# Sound

An object can make a sound while the scene plays. The sound is quieter far away, and comes from the left or right of the view. It works in the editor and in exported games.

## Add a sound

1. Select an object.
2. Click **Add component** and select **Sound**. Choose a `.wav`, `.ogg`, `.mp3`, `.m4a` or `.flac` file. You can also double-click the file in **Project**.
3. In the **Sound** section, select when it plays.
4. Click **Listen** to hear the file.
5. Click **Play** to hear it in the scene.

The folder `Runtime/assets` has three sounds to try: `hum.wav` for a loop, `knock.wav` for a hit and `chime.mp3`.

| Setting | Use |
|---|---|
| Plays from the start | For machines, water and music |
| Plays when something hits it | For balls, doors and pickups. A harder hit is louder. The object needs a body or a trigger. The player starts it when they step on the object or enter the trigger. |
| Plays with a channel | A **Switch** component with the same channel number starts it |
| Plays when a script says so | For your own scripts: `world->play(self)`. `world->play(self, 1, 0, 1.5f)` also sets the pitch |
| Loop | Repeats. With a channel, it stops when the channel goes off. |
| Volume | 0 to 1 |
| Same everywhere | For music and wind. The distance and direction have no effect. |
| Pitch varies | Each start is a little higher or lower, by at most this part. Use 0.1 for steps and hits |
| Silent at | The distance where you do not hear it |

The command `sound <file|none> [play|touch|channel|script] [volume] [reach] [loop 0|1] [channel]` does the same.

To make a room sound like a room, add an object as large as the room and give it the component **Echo**.

To make many sounds quieter at once, put their objects in one object with the component **SoundGroup**. Its `channel` can turn that on, such as for a menu or a cellar.

Give an object that speaks the component **Speech**. The music is then quieter while it speaks. With the component **Doppler** on one object of the level, sounds that come nearer are higher.

Under the water of a **Water** component, sounds are dull. To make short sounds, use **Tools → Sound maker**, see [Studio-tools.md](Studio-tools.md).

## Music that follows the game

1. Add the component **Music** to an object. Set the `tempo` (beats in a minute) and the `bar` (beats in a bar) of your files.
2. Add a **MusicLayer** for each file, such as calm, drums and danger. The files must have the same tempo, and a length of whole bars.
3. Give a layer a `channel`, or write the name of a kept number under it. The layer comes in on the next bar, and all layers keep the same beat.
4. For a short piece over the music, such as a win, set `plays` to **Once**.

## Mix

**Tools → Mixer** has the channels Effects, Music, Voices and Surroundings. A sound chooses its channel by itself: a loop that is the same everywhere is Music, an object with **Speech** is Voices, another loop is Surroundings, and the rest is Effects. **Mixer** in the Sound section changes that. The settings are components **SoundBus**, so one with a `channel` can make the music dull in a menu.

## Walls and doors

Walls do nothing to a sound, until an object of the level has the component **Muffle**. Then a Static body, or a door on a hinge, between the listener and the sound makes it quieter and dull. If there is an open way of at most 60 m, such as through a door and around a corner, the sound comes from there: from the direction of the door, quieter for the longer way, and a little dull for each turn. A door that closes ends that way at once. In a 2D level this works in its plane.

AQUA looks for ways in squares of 0.75 m. A hole that is smaller than that can be missed.

## Headphones

With headphones, a player can hear if a sound is behind, above or below. In a game: **Settings → Listen with: Headphones**. In AQUA: **Tools → Mixer → Headphones**, or the command `headphones 1`.

The engine computes when and how loud a sound reaches each ear, and what the outer ear does to it. With speakers this would sound wrong, so it is off at the start.

## Limits

- 1 or 2 channels. A `.wav` file must have PCM of 8 to 32 bits, 32-bit float, A-law or µ-law. An `.ogg` file must have Vorbis sound, not Opus.
- For a loop without a gap, use `.wav`, `.ogg` or `.flac`. The other types add a short silence.
- AQUA reads `.ogg` files itself. Windows reads the other compressed files. Windows N needs the Media Feature Pack from Microsoft for them. Without it, the game runs, but these sounds are silent.
- A song larger than 1 MB plays while Windows reads it, 2 s ahead, and uses little memory. This is for a sound with **Loop** or **Same everywhere**. Other large files load while the game plays, and start when they are there. AQUA reads smaller files before Play starts. The longest sound that loads as a whole is about 19 minutes.
- An object has one sound of its own. Add the component **ExtraSound** for each other one.
- For rain on a yard, a forest or a river, make an empty object, scale it over the place, add **ExtraSound** and turn on `loop` and `box`. The sound is loud everywhere in the box, and `reach` counts from its nearest side.
- A sound that starts again before its end goes on to its end, below the new one. An object has at most four at once. A sound that loops starts anew.
- A general head is not the head of a player. Most people hear left, right and the distance well, and mix up front and behind now and then.
- Ground that somebody digs in play counts for the ways of sound after 10 s.
- A sound from an object plays in mono. With **Same everywhere**, it keeps its stereo.
- A time trial plays these too. The short sounds for a core, a crash and the finish are only in AQUA. Breakwater has its own sounds.
- Windows only.
- An older build of AQUA cannot open a level with sounds.

## In your own program

Make `engine::Sounds` (`engine/sound.hpp`) from the same level as `Components`. Call `Sounds::update` once each frame with the camera. `Runtime/src/audio.cpp` reads and mixes the sounds.
