# AQUA Research Report 11: How AAA Games Tell Convincing, Emotional Stories

## Summary
AAA stories feel emotional mostly because of **craft and production**: good writing, actors performing together, and many passes of iteration. Engine features help, but they come second. The engine's job is to deliver:
1. **Performances that survive into the game**, meaning faces, eyes, voices and bodies.
2. **Story that happens while the player keeps control**: walk-and-talk scenes, optional conversations, and cutscenes that blend back into play with no cut.
3. **Camera, light and sound** that direct the player's attention the way film does.
4. **Gameplay that carries meaning**, where what the player does is part of the story ("ludonarrative" harmony).

AQUA already has a surprising amount of (2) and (3) at a simple level. Part 3 below lists what to build, in order.

---

## Part 1: What the big studios do

### 1. Write characters first, plot second
- Naughty Dog (The Last of Us, Uncharted 4) builds its stories around **one relationship** (Joel and Ellie, Nate and Elena, Nate and Sam). Each scene is judged by how it moves that relationship. Neil Druckmann has said in interviews that the core story stays fixed while the scripts keep changing around what the game needs and what the actors bring. ([Creative Screenwriting interview](https://www.creativescreenwriting.com/cswcms/the-last-of-us/))
- In Druckmann's talks he describes a tension between **top-down goals** (themes and symbols) and **bottom-up needs** (gameplay, levels, actors), and says it gets resolved through iteration, not a locked script. ([Notes from the talk](http://notebook.maryrosecook.com/NeilDruckmanntalkingaboutwritingthestoryforTheLastofUs.html))
- **Lesson for AQUA:** the story tools must make rewrites cheap. Text files, hot reload and a checker that finds dead branches all help.

### 2. Performance capture: body, face and voice together
- Arthur Morgan in Red Dead Redemption 2 was played by Roger Clark through full performance capture. Rockstar commissioned **2,200 days of motion capture**, which is a Guinness record. ([Guinness](https://www.guinnessworldrecords.com/world-records/557479-most-motion-capture-work-performed-for-a-videogame), [Wikipedia](https://en.wikipedia.org/wiki/Arthur_Morgan))
- Recording actors **together in the same room**, instead of voice in a booth and motion separately, is what makes scenes feel like acting rather than puppetry.
- **Solo-developer version:** an iPhone with ARKit face capture (Live Link Face style), or MediaPipe face landmarks, for blendshapes. Rokoko or a video-based motion capture service for bodies. Record your own scratch performances, and hire voice actors for the final lines.

### 3. Cinematography: the camera as a narrator
- **God of War (2018)** runs the whole game as a single unbroken shot, with no camera cuts. Cory Barlog pushed for it against team doubts, and Santa Monica Studio said it grew out of the game's emotional goals. It keeps the player next to Kratos and Atreus for every beat. ([Game Developer](https://www.gamedeveloper.com/production/barlog-i-god-of-war-i-s-single-shot-camera-trick-was-a-tough-sell-for-devs), [Variety](https://variety.com/2018/gaming/features/god-of-war-single-shot-camera-1202793441/))
- Common tools across these games:
  - A lower, closer camera and a narrower field of view during emotional moments.
  - Shallow depth of field on faces.
  - A slower walk speed forced in quiet scenes.
  - The camera gently pulled toward what matters ("look-at" hints).
- **Lesson:** blend between gameplay cameras and cutscene cameras instead of hard cuts.

### 4. Story during play, not only in cutscenes
- **Uncharted 4** has dozens of **optional conversations**, marked by a button prompt, while walking, climbing or swimming. Guides list them by location. ([TheGamer list](https://www.thegamer.com/uncharted-4-a-thiefs-end-every-optional-conversation-prompt-location-guide/))
- The walk-and-talk dialogue in Naughty Dog and Rockstar games (which you can see in play) is **interruptible**. If combat starts, the line stops. Afterwards a character says something like "anyway, as I was saying…" and the conversation picks up.
- In RDR2, the companion's dialogue while riding to a mission is timed to the length of the ride, and the horse follows the companion automatically.
- **Camp and hub life:** NPCs with daily routines, overheard barks, and reactions to what you did (wearing blood, your honour level). This shows up in RDR2, and in Rockstar's other open worlds too.

### 5. Faces and eyes: where players look
- Players forgive bodies but not faces. The big-ticket items are:
  - Eye lines: characters look at each other, with small darting movements (saccades) and blinks.
  - Wrinkle maps that activate with expressions.
  - Subsurface scattering on skin.
  - A wet film on the eyes, with refraction in the cornea.
  - Lip sync that matches visemes (mouth shapes) to the audio.
- A cheaper rule that counts: **procedural eye contact and blinking** on every talking NPC adds more life than a higher polygon count.

### 6. Ludonarrative: the actions mean something
- The Last of Us: you hold Ellie's hand with a button, boost her up ledges, and share scarce supplies. The mechanics are the relationship.
- God of War: you call Atreus with a button, and he grows more capable as the story goes on.
- RDR2: slow, deliberate animation (skinning animals, looting bodies) and the honour system make Arthur's choices feel heavy.
- **Lesson for your milestone:** climbing and cover are chances for **companion interactions**, such as helping a partner up a ledge, or sharing cover while they whisper a line.

### 7. Music, sound and silence
- Adaptive music that fades in stems (separate layers) as tension rises, and drops to silence for the key moment.
- Foley and breathing that change with exertion and emotion.
- Dialogue ducking, where other sound is lowered under speech. Mix speech above everything during story beats.

### 8. Pacing: the intensity curve
- AAA campaigns alternate **action, exploration and quiet character moments**. Naughty Dog's quiet scenes are famous for this: the giraffes in The Last of Us, and Nate and Elena playing Crash Bandicoot at home in Uncharted 4.
- Plot the intensity of each level on a graph, and make sure every peak is followed by a valley.

---

## Part 2: What AQUA already has (from the repo, commit 58d10a4)
| Feature | Where | Notes |
|---|---|---|
| **Cutscene timeline** | `Runtime/include/engine/sequence.hpp` (113 lines) | Text format with shots, camera moves, actor marks, `say` lines, fades (circle, sweep, blinds), events, depth-of-field blur, and cameras that watch, follow or ride an object. Good base. |
| **Branching dialogue ("Story")** | `Runtime/src/story.cpp` (498 lines) | `Teller` runs a `.story` graph with choices and portraits. It keeps a history so the player can read old lines again. A checker reports unreachable steps and answers nobody can give. |
| Localisation | `words.hpp` / `words.cpp` | Language tables in CSV, with plural and ordinal rules. |
| Morph targets | `animation.hpp` (line 140) | glTF import supports shapes, which is the basis for faces and visemes. |
| Barks | `GameScripts/DialogueBarkComponent.cpp` | Short one-liners. |
| Hand and foot IK, look-at possible through `Rig` | `animation.hpp` | Useful for eye lines and hand-holding. |

## Part 3: Recommended additions (in order, sized for one person)
1. **A "say" that works during gameplay.** Let `Teller` and `Sequence` lines play over gameplay (walk-and-talk). Add **interrupt and resume**: if combat starts, pause the line and queue a "where was I" bark, then continue after a calm period.
2. **Blend cutscene cameras into and out of play.** The first and last shot of a `Sequence` should blend from and to the gameplay camera over about 0.5–1 s. Add a `blend` keyword to `shot`. This is a big cinematic gain for little work.
3. **Procedural eyes and head.** Speakers look at their listener's head bone, with occasional small eye movements and blinks every 2–6 s. Drive it through `Rig` look-at plus eyelid morph targets.
4. **Lip sync from audio.** Either run an offline tool such as Rhubarb Lip Sync (MIT) to produce viseme timings next to each voice file, or use a cheap live fallback that opens the jaw with the loudness of the audio. Check the licence before adding either.
5. **Companion pacing.** A companion follows the player at a set distance, matches their speed, and waits at climbs. Add "help up" and "share cover" animations. This ties directly into the traversal prototype (report 4).
6. **Story-aware mix and music.** Lower other sound under lines, add music stem layers with intensity driven by `Brain`/`Senses` alert state, and add a `music` keyword in sequences.
7. **Optional conversation prompts.** A trigger volume plus a button prompt starts a `.story` branch, and it expires if the player walks away.
8. **Later:** face capture import (ARKit 52 blendshapes to your morph targets), wrinkle maps, eye shader, and skin subsurface scattering (see report 7 for cheap tricks).

### Warning for a solo developer
- Treat **voice acting and motion capture as the real cost**, not the engine. Budget for a few key scenes with real actors. Elsewhere use barks and text.
- A short story told well beats a long one. Pick **one relationship** and build your first milestone around it: the player and a companion climbing and taking cover together.
- Don't build a Sequencer-style visual timeline editor yet. The text format plus hot reload is faster for one person.

## Sources
- Druckmann interview, Creative Screenwriting: https://www.creativescreenwriting.com/cswcms/the-last-of-us/
- Druckmann talk notes: http://notebook.maryrosecook.com/NeilDruckmanntalkingaboutwritingthestoryforTheLastofUs.html
- God of War one shot: https://www.gamedeveloper.com/production/barlog-i-god-of-war-i-s-single-shot-camera-trick-was-a-tough-sell-for-devs and https://variety.com/2018/gaming/features/god-of-war-single-shot-camera-1202793441/
- RDR2 motion capture record: https://www.guinnessworldrecords.com/world-records/557479-most-motion-capture-work-performed-for-a-videogame
- Arthur Morgan / Roger Clark: https://en.wikipedia.org/wiki/Arthur_Morgan
- Uncharted 4 optional conversations: https://www.thegamer.com/uncharted-4-a-thiefs-end-every-optional-conversation-prompt-location-guide/
- Points without a link (interruptible dialogue, camp life, pacing examples) come from playing the games, not from studio statements.
