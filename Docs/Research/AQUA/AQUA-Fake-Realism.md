# Fake realism: how AAA games make players *believe*
### Research report 7 · Perception, psychology and craft tricks behind "realistic" games, and how to use them in AQUA · January 2027

**The idea in one sentence.** Games don't simulate reality. They simulate *what people expect reality to look, sound and feel like*, and they spend computation only where perception will notice.

**Sources.** Peer-reviewed perception research (Rensink et al. 1997; Simons & Chabris 1999; Storms & Zyda 2000; El-Nasr & Yan 2006; Mori 1970), studio talks (John Hable on Uncharted 2; David Shaver on Naughty Dog's player guidance), a technique paper (van Dongen's *Interior Mapping*), a Disney Research study on motion blur, and press interviews (God of War's camera). Links are at the end.

**Limits.** Where this report says a studio *used* a trick, a source is given. Where it says *why* a trick works, it's citing perception research, and applying laboratory findings to games involves interpretation. I mark that where it matters.

---

## Summary
1. **Attention is narrow.** People miss large changes they aren't attending to (change blindness, inattentional blindness). Players in 3D games look mostly at the centre of the screen, at characters and at moving things (El-Nasr & Yan's eye-tracking study). **So:** spend detail where attention goes, and make changes (LOD switches, streaming, pop-in) where it doesn't.
2. **The senses vouch for each other.** Storms & Zyda found that audio quality changes how good people judge the *visuals* to be. **So:** matched footsteps, reverb and ambience make the same pixels look better.
3. **People judge realism against film, not against reality.** Filmic tone mapping (Hable's Uncharted 2 talk), lens effects, exposure and grain read as "real" because people learned "real footage" from cameras. **So:** camera language is a realism feature.
4. **Grounding and imperfection sell objects.** Contact shadows, ambient occlusion, dirt, wear and edge highlights make objects feel present. Clean, perfect surfaces look computer-generated.
5. **Almost-human is worse than clearly stylised** (Mori's uncanny valley). **So:** put character budget into eyes, skin, motion and faces, or stylise deliberately.
6. **Cheap illusions replace expensive geometry.** Interior mapping (rooms behind windows, used widely in Spider-Man's New York), impostors, matte skies, cloud cards.
7. **Design hides the engine.** Squeeze-throughs and slow traversal while loading (Uncharted), a camera that never cuts (God of War 2018), and colour and light that steer the player (Naughty Dog's yellow and lighting guidance).

AQUA already has many of the rendering pieces (ACES-fit tone mapping, eye adaptation, bloom, grain, fringe, vignette, DOF, motion blur, contact shadows, SSAO, fade transitions, sound paths). What's missing is using them *deliberately*: attention-aware LOD, audio-visual matching, a camera language, interior mapping, and design tools that guide and disguise.

---

# Part I: How perception works, and what games do with it

## 1. Attention: people see far less than they think
- **Change blindness.** Rensink, O'Regan and Clark (1997) alternated two versions of a photo with a brief blank between them. Observers often needed many cycles to notice large changes.
- **Inattentional blindness.** Simons and Chabris (1999): people counting basketball passes often failed to see a person in a gorilla suit walking through the scene.
- **Where players look.** El-Nasr and Yan (2006) tracked players' eyes in 3D games. Attention followed the task and was drawn to the centre of the screen and to objects relevant to the goal. Bottom-up features (colour, motion) mattered less once players had a task.

**What games do with this** (the techniques are standard practice; the reasons come from the research above):
- **LOD and impostor switches** happen at a distance, fade over a few frames (dithered cross-fades), and ideally during camera motion or cuts, when small changes go unnoticed.
- **Periphery and distance get less:** fewer updates (far shadow cascades every second frame, which AQUA already does), lower resolution (half-resolution fog and clouds), coarser animation (distant characters updated at lower rates).
- **Pop-in on the player's path is the one to avoid.** Streaming should finish before something enters the centre of the view (report 3, S7).

## 2. The senses work together
- **Storms and Zyda (2000)** studied how audio and visual quality interact. Higher-quality sound raised how people rated the *visual* quality, and low-quality sound lowered it.
- **What games do:**
  - Footsteps matched to the surface.
  - Reverb matched to the space (a cave sounds like a cave).
  - Ambience that changes with location and weather.
  - Impact sounds scaled to the size of objects.
  - Sound that starts in sync with the visual event.

## 3. Film is the reference for "real"
- **Tone mapping.** John Hable's GDC 2010 talk *Uncharted 2: HDR Lighting* presented linear-space lighting, **filmic tone mapping** and SSAO. The filmic curve gives deep blacks, saturated dark tones and soft highlights like film. It's one of the foundations of the "Uncharted look".
- **Lens and sensor effects read as footage:** bloom and glare, lens flares, chromatic aberration, vignette, depth of field, motion blur, film grain, exposure that adapts. None of these exist for the human eye in the same way. They exist for cameras, and audiences associate them with real footage.
- **Motion blur is a nuance.** A Disney Research study on a racing game found that simulated motion blur **did not improve** player experience at normal frame rates, while at low frame rates (under 30 FPS) it helped smooth out jerky motion. Use it lightly, tie it to frame rate, and let players turn it off.
- **A camera that never cuts.** God of War (2018) used a single continuous camera with no cuts between gameplay and cinematics (director Cory Barlog, in interviews). The lack of cuts makes the world feel continuous and "filmed".

## 4. Grounding and imperfection
*This section is standard craft; there's no single source.*
- **Contact:**
  - ambient occlusion and contact shadows under and between objects
  - small shadows at the feet (AQUA has foot planting)
  - wet and dark bands where water meets ground
- **Wear:**
  - dirt in crevices
  - edge wear on corners (AQUA's edge decals)
  - roughness variation (fingerprints, smudges)
  - colour variation between instances
  - broken symmetry
- **Micro-motion:** nothing in a real place is perfectly still. Leaves move, dust drifts, water ripples, cloth sways, lights flicker slightly. God of War's interactive wind and vegetation (report 5) is this principle at scale.

## 5. The uncanny valley
Masahiro Mori's 1970 essay (English translation in IEEE Spectrum, 2012) proposed that affinity for a humanlike figure rises with likeness, then drops sharply just before full likeness, and that **motion** deepens the effect. The essay is a hypothesis, and research on it is mixed, but studios act on it:
- Budget goes to **eyes** (wet highlights, occlusion at the lids, subtle saccades), **skin** (subsurface scattering: report 4), **faces** and **motion** (weight, anticipation, no foot sliding).
- **Or they stylise on purpose,** slightly away from photoreal, which avoids the dip.

## 6. Cheap illusions instead of geometry
- **Interior mapping.** Joost van Dongen's 2008 technique renders rooms behind windows with a shader. The pixel shader intersects the view ray with virtual ceilings, floors and walls on a regular grid, and textures them. No interior geometry exists. Insomniac's *Marvel's Spider-Man* (2018) drew wide attention for using it across Manhattan's buildings. It's one shader and a few textures per building type.
- **Impostors and cards:** distant trees (AQUA has impostors), cloud cards, distant crowds as sprites.
- **Skies and matte paintings:** a painted or photographed horizon behind real geometry. Distant mountains as low-poly meshes with a texture.
- **Parallax** (parallax occlusion mapping, AQUA's EdgeRelief work): depth where there's none.

## 7. Design that hides the engine
- **Disguised loading.** Uncharted and The Last of Us make players squeeze through cracks, crawl through gaps or walk slowly along ledges while the next area loads (widely noted by players and press). The player keeps control and the story keeps going.
- **Guidance without UI.** David Shaver's Naughty Dog talk *Invisible Intuition* covers how light, colour (yellow markings on climbable edges), moving water and companions pointing the way direct the player without markers. The world looks natural while it steers.
- **Framing.** "Weenies" (the Disney park term for a landmark that draws people towards it) and strong silhouettes on the horizon give a goal and a sense of scale.

---

# Part II: Applying this to AQUA

## 8. What AQUA already has
| Perception lever | In AQUA (from the code and borrowed-code list) |
|---|---|
| Filmic tone mapping | ACES fit by Stephen Hill (`ThirdParty/ShaderParts`), `fs_tonemap` |
| Eye adaptation | `fs_adapt`, adaptation transform from Filament |
| Lens effects | bloom, flare, fringe (chromatic aberration), vignette, grain, DOF (`fs_dof`), motion blur (`fs_motion`, from MiniEngine) |
| Grounding | SSAO, contact shadows, foot planting on slopes |
| Imperfection | edge decals, vertex paint, bevels, wet ground |
| Micro-motion | wind and sway shaders, trodden grass |
| Cheap illusions | impostors, region stand-ins, parallax edge relief, procedural sky and clouds |
| Fading instead of popping | `fs_litfade`, `fs_plantfade`, `vs_manyfade` |
| Spatial sound | sound paths (`soundways`), spatial audio (roadmap: "spatial sound") |
| Camera moves | cameras that blend into each other and follow things (roadmap, step 8) |

## 9. Recommendations
In order of effect for the milestone (a small, dense, well-lit level with a character), each with a test.

1. **Audio-visual matching.** This is the cheapest realism there is.
   - Footsteps by surface material, read from the physics material or terrain layer under the foot, and timed to the foot-plant events AQUA's animation already has.
   - A reverb zone per area. AQUA's sound paths make this a matter of settings.
   - Ambience layers by region and weather.
   - Impact sounds scaled by mass and speed.
   - **Test:** a blind A/B on the test level (with and without), rated by a few people for "how real does it look". Storms & Zyda predict the visuals will be rated higher.
2. **A camera language preset.**
   - One tuned set of lens settings for gameplay, applied together: slight vignette, light grain, restrained bloom, a filmic curve, auto exposure with slow adaptation.
   - Motion blur tied to frame rate and off by default above 60 FPS, per the Disney result.
   - A separate, stronger set for cinematics (DOF, anamorphic flare).
   - Camera lag and spring on the follow camera, with a soft collision pull-in.
   - **Test:** screenshots of the same view with and without, compared side by side. Settings must round-trip in the project file.
3. **Attention-aware changes.**
   - Only allow LOD switches, impostor swaps and region stand-in swaps outside a central cone of the view, or during fast camera motion or cuts, with fades.
   - When something *must* change in view (a region entering), fade it (S5 "Show" stage in report 3) instead of switching in one frame.
   - **Test:** on the route, count LOD and impostor swaps inside the central 20° of the view; the goal is close to 0.
4. **Grounding pass on the character.**
   - A capsule or soft contact shadow under the feet even when the sun is behind.
   - Foot planting (already there) plus stopping foot sliding when the animation speed doesn't match the capsule.
   - Secondary motion on clothing and gear.
   - **Test:** a reviewed close-up video on slopes and stairs, with no floating or sliding.
5. **Eyes and skin before anything else on faces:** an eye shader (wet highlight, darkening at the lids, refraction at the cornea) and skin SSS (report 4). Or choose a slightly stylised character look and stick to it.
6. **Interior mapping for windows.**
   - A material option for building windows: the pixel shader intersects the view ray with a virtual room grid and samples ceiling, floor and wall textures (or a cube map) per room, with a random room variation from the room index.
   - Cheap, and it transforms city blocks at night with an emissive variation per room.
   - **Test:** a building facade with the option on, compared with flat windows, with a negligible change in GPU time.
7. **Micro-motion everywhere.** Dust motes in light shafts (AQUA has shafts and particles), slight flicker on lamps, ripples on puddles, cloth on banners. Each is small. Together they remove the "frozen diorama" look.
8. **Design tools that guide and disguise.**
   - **Guidance:** a Studio marker for "climbable edge" with a consistent visual treatment (colour, light or wear), tied to the traversal data of the climbing prototype. This is the Naughty Dog approach, and it also helps the player understand the climbing rules.
   - **Disguise:** a "squeeze point" component that slows the player in a narrow passage while the next region loads. It ties into report 3's load-distance calculation as a guaranteed time window.
   - **Test:** first-time players find the climbable route without a UI marker, and `waits()` = 0 through squeeze points on a simulated slow disk.

## 10. What to be careful with
- **Don't overdo lens effects.** Too much blur, chromatic aberration or grain reads as a filter, not as footage, and it costs readability. Offer an accessibility toggle for each (AQUA already has options for less shaking).
- **Don't push photorealism without the character budget.** Photoreal environments with stiff or almost-real characters sit in the uncanny valley. Balance the two.
- **Attention tricks are about cost, not about hiding bugs.** Players who stop and look will see what's at the edge of the view. It has to hold up, just at a lower cost.

---

## References
- R. A. Rensink, J. K. O'Regan, J. J. Clark, *To See or Not to See: The Need for Attention to Perceive Changes in Scenes*, Psychological Science 8(5), 1997. https://www2.psych.ubc.ca/~rensink/publications/download/PsychSci97-RR.pdf
- D. J. Simons, C. F. Chabris, *Gorillas in our midst: sustained inattentional blindness for dynamic events*, Perception 28, 1999. https://pubmed.ncbi.nlm.nih.gov/10694957/
- R. L. Storms, M. J. Zyda, *Interactions in Perceived Quality of Auditory-Visual Displays*, Presence 9(6), 2000. https://direct.mit.edu/pvar/article/9/6/557/18370/Interactions-in-Perceived-Quality-of-Auditory
- M. S. El-Nasr, S. Yan, *Visual Attention in 3D Video Games*, ACM ETRA / ACE 2006. https://dl.acm.org/doi/10.1145/1117309.1117327
- M. Mori, *The Uncanny Valley* (1970), translated by K. F. MacDorman and N. Kageki, IEEE Spectrum, 2012. https://spectrum.ieee.org/the-uncanny-valley
- J. Hable, *Uncharted 2: HDR Lighting*, GDC 2010. https://www.gdcvault.com/play/1012351/Uncharted-2-HDR, and *Filmic Tonemapping Operators*: https://filmicworlds.com/blog/filmic-tonemapping-operators/
- J. van Dongen, *Interior Mapping: A new technique for rendering realistic buildings*, CGI 2008. https://www.proun-game.com/Oogst3D/CODING/InteriorMapping/InteriorMapping.pdf
- Alan Zucconi, *Shader Showcase Saturday #9: Interior Mapping* (on its use in Spider-Man). https://www.alanzucconi.com/2018/09/10/shader-showcase-9/
- D. Shaver (Naughty Dog), *Invisible Intuition: Blockmesh and Lighting Tips to Guide Players and Set the Mood*. http://davidshaver.net/DShaver_Invisible_Intuition_DirectorsCut.pdf
- Disney Research, *Simulated motion blur does not improve player experience in racing game*. https://la.disneyresearch.com/wp-content/uploads/Presence-of-Motion-Blur-Effect-Does-Not-Improve-Gaming-Experience-Paper.pdf
- Variety, *Creating God of War's Amazing Single-Shot Cinematography* (2018). https://variety.com/2018/gaming/features/god-of-war-single-shot-camera-1202793441/. Game Developer, *Barlog: God of War's "single shot" camera trick was a tough sell for devs*. https://www.gamedeveloper.com/production/barlog-i-god-of-war-i-s-single-shot-camera-trick-was-a-tough-sell-for-devs
- TheGamer, *We've Been Squeezing Through Cracks In Games Like Uncharted For Longer Than You Think*. https://www.thegamer.com/squeezing-through-cracks-games-uncharted-ff7-unreal/
- Reports 3–5 in this folder (streaming, popular games' graphics, beautiful worlds).
