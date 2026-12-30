# Why some AQUA scenes look flat

Lighting study · 30 December 2026 · RDR2, GTA VI and two AQUA scenes

**Make the light in shade depend on what surrounds the surface.** In AQUA, the sheltered side of a building can receive the same blue sky as an open courtyard. In Forest, haze also lifts nearby dark objects. Treat these as separate problems. The strongest result was a ceiling that became brighter while the floor below became darker, with the same sun and exposure.

Research only. The tests used the local build on main at `471a670` with work in progress on volumetric fog. No game, renderer or preset was changed. The scenes below are AQUA captures. No particular level was specified, so I used [Forest](../Forest.md) and a small covered walkway with known materials.

## What changed in the building

**Global sky lighting.** Follow the blue strip of floor toward the red wall. Look at the faces of the beams and the tops of the spheres.

![AQUA walkway lit by the sun and global sky, with blue light deep inside](room0.png)

**Same scene with RoomLight.** Warm light from the sunlit floor reaches the ceiling. The floor near the wall loses most of the blue. The middle sphere picks up the opening. The hard change at the left edge of the volume is a limitation of this setup.

![The same view with a local light field and reflection map](room2.png)

I put an 8 × 3.6 × 14 m RoomLight box inside the building, with 0.65 m requested spacing. The left side is open. The sun, geometry, material values, contact shadows and camera stayed fixed. There were no local lamps. The low-ambient control changes only the global multiplier. The last row disables the local reflection map and uses the shader's diffuse fallback for specular light.

| Test | Ceiling RGB | Sheltered floor RGB | Sunlit column RGB |
|---|---|---|---|
| Global sky, ambient 0.50 | 47, 44, 41 | 34, 61, 105 | 196, 180, 159 |
| Global sky, ambient 0.20 | 25, 23, 22 | 19, 32, 56 | 192, 172, 140 |
| RoomLight, ambient 0.50 | **84, 72, 56** | **27, 23, 22** | 197, 179, 149 |
| RoomLight, no local reflection map | 83, 72, 56 | 26, 23, 22 | 197, 179, 149 |

These are mean 8-bit output values, rounded per channel. They show the direction and color of the visible change. They cannot measure the physical energy of a bounce. The reflection control shows that the local light field accounts for most of the difference in these patches. A single ambient setting cannot raise one patch while lowering the other. The column stays close in brightness.

In [lit.sh](../../Runtime/shaders/lit.sh), search for `irradiance(n)`, `inRoom` and `ambient=`. Outside a volume, a surface samples one sky field by normal. Roughness and view angle select the reflected light. Material and screen-space occlusion reduce both. The sun has its own visibility. Blocking sunlight does not by itself block the sky. Inside the box, the shader looks up position-dependent irradiance and uses wall distances to limit interpolation through solids.

[bounce.cpp](../../Runtime/src/bounce.cpp) already casts 160 CPU rays per point, stores four directional coefficients per color and iterates diffuse bounce up to 12 times with early termination. It uses simplified static geometry and mean material colors. Dynamic bodies and skinned poses do not participate as bounce geometry. The [renderer](../../Runtime/src/lighting.cpp) schedules this work on a job. Its update checks can leave old light visible after a change. The result above is a settled still.

**Practical choice.** Use RoomLight first in porches, interiors and covered streets. Inspect bright openings at both ends of a box. Keep the existing sun shadows. Check the transition at the boundary before placing many adjoining volumes. [The room interface](../../Runtime/include/engine/bounce.hpp) limits selection to four volumes. Outdoor volumes follow the camera, fade at the edges and retain sky reflections.

## What changed in Forest

**Saved level settings.** The haze separates distant tree rows but also lightens the rock in the foreground.

![Forest at eye height with the level settings](walk0.png)

**Gentle adjustment.** Look at the large rock just right of center, the grass on the left and the tree line across the water. The far trees keep their haze.

![The same Forest view with delayed haze, moderate contact shadows and slightly less sky light](walk8.png)

The saved [Forest.level](../../Runtime/assets/Forest.level) uses sunlight 3.4, ambient 0.45, fog density 0.008 per meter, height 12 m, start 0 m, contact 0 and exposure 1. Its sun shadows end at 60 m. It has no RoomLight. The optional light in fog was off for both pictures.

| Test at 10,000 placements | Near rock RGB | Distant trees RGB | Dark 5th percentile | Bright 95th percentile |
|---|---|---|---:|---:|
| Saved | 35, 44, 58 | 100, 117, 134 | 30.7 | 171.4 |
| Only ambient 0.18 | 27, 34, 44 | 98, 115, 132 | 25.4 | 170.7 |
| Only fog start 8 m | 22, 29, 38 | 100, 117, 134 | 15.1 | 171.3 |
| Only contact 0.80 | 35, 44, 58 | 100, 117, 134 | 30.7 | 171.3 |
| All three strong changes | 12, 16, 21 | 98, 115, 132 | 9.0 | 170.6 |
| **Gentle adjustment** | **25, 32, 43** | **99, 117, 133** | **19.0** | **171.0** |

The largest isolated change to the dark end in this view came from delaying haze. Contact shadows mainly affected grass here. They cannot explain broad shade on the rock. The strong combination lost too much bark and rock detail for my taste. The gentle test also worked at the 390-placement limit used by Forest.aqua. Its 5th percentile went from 30.7 to 19.0. In the high view at 10,000 placements it moved only from 56.6 to 55.7. A universal preset would miss that difference.

To try the gentle version on this level, use these [Studio console settings](../../Studio/developer.inl) with graphics quality High. The captures use the corresponding runtime fields directly.

```text
fog_start 4
contact 0.45
ambient 0.40
```

In [fog.sh](../../Runtime/shaders/fog.sh), the first 4 m stay clear. The weight reaches full strength at 8 m. The distant density stays the same. Restore the saved values with `fog_start 0`, `contact 0` and `ambient 0.45`. These settings are a scene trial. No color grade, sharpening, exposure adjustment or external image treatment was used.

### A separate test found a missing input

Forest has no active local light grid. I called `lightRoom` separately to test what would happen if we enabled one. The volume spans x and z from −12 to +12 m, and y from 0 to 8 m. Its spacing is 2 m. Eleven of the 10,000 placements have roots inside that footprint.

1. I evaluated all 576 points with the saved terrain, then removed every plant placement in a copy and evaluated again. **All 6,912 lighting coefficients matched byte for byte.** The wall distances and center visibility matched too.
2. I added a 16 × 0.4 × 16 m roof at y = 5 m. All 6,912 coefficients changed. The test can detect an ordinary blocker.
3. I removed the roof and added 28 opaque green boxes at nearby crown positions within 16 m on each horizontal axis. Mean upward-facing green irradiance across 144 points at y = 1 m fell from 0.373842 to 0.286242, about 23.4%. This measures sensitivity to deliberately crude geometry. It gives no target for how dark real leaves should be.

The cause is visible in the code. [lighting.cpp](../../Runtime/src/lighting.cpp) expands `t.plants` into roots for drawing and also darkens terrain near roots. The `Scenery` constructor in [bounce.cpp](../../Runtime/src/bounce.cpp) takes a coarse terrain mesh and ordinary eligible objects. It never expands the plant list. The finding is specific to indirect light. The rasterized trees still shade the sun. Enabling outdoor RoomLight alone cannot account for this canopy.

## What Rockstar's work tells us

### Red Dead Redemption 2 · documented by Rockstar

Fabian Bauer's [SIGGRAPH 2019 presentation](https://advances.realtimerendering.com/s2019/#:~:text=Creating%20the%20Atmospheric%20World) and [original slides with speaker notes, 227 MiB](https://advances.realtimerendering.com/s2019/slides_public_release.pptx) describe the atmospheric pipeline. The details below use the slide numbers in that file.

| Visible result | Mechanism described by Bauer | Implication for AQUA |
|---|---|---|
| A shaft of sun appears in one part of a valley while the next stays cool | Slides 28–37 and 42–47. Near the camera, a 160 × 88 × 64 grid holds separate information about shadows, participating material and scattered light. Sun, local lights and spatially varying ambient light contribute. The near range can reach 160 m. | Light the air with local sky visibility. Dense ambient fog in a sheltered doorway can hide the work done by surface lighting. |
| Clouds change the color of nearby objects as well as the horizon | Slides 66–68. A 32 × 32 coarse sky grid uses terrain height and preferred open directions. Atmospheric samples feed spherical harmonics and a finer field. Visible probes use 32 rays and others 16. | Separate slowly changing geometry visibility from weather-dependent radiance. A cloud shadow on the direct sun alone leaves the wrong fill. |
| Distant clouds stay detailed when the view moves | Slides 48–56. A separate far ray march refines its step around clouds. It reconstructs skipped rays with depth and neighborhood checks. The near scattered-light buffer avoids direct temporal blending to reduce trails. | Give moving headlights a different history policy from slowly changing fog. Check silhouettes against the sky. |
| Water and shiny surfaces belong to the same weather | Slides 70–72. A camera reflection map gets its own atmospheric approximation. Water combines several reflection sources and handles the reflected air path separately. | Track which reflection buffers already include fog. A second full camera fog term can wash out the reflection. |

An [independent PC frame study](https://imgeself.github.io/posts/2020-06-19-graphics-study-rdr2/) also identifies broad baked occlusion and shorter screen-space occlusion in the same frame. Treat this as capture analysis. Bauer's sky grid describes atmospheric illumination and does not specify every part of Rockstar's surface GI implementation.

### Grand Theft Auto VI · platform facts and technical analysis

[Rockstar's PS5 footage](https://www.rockstargames.com/VI/an-extended-look) is a visual reference. [Sony's platform notes](https://blog.playstation.com/2026/11/10/pre-load-grand-theft-auto-vi-on-ps5-starting-today/) confirm ray-traced shadows on PS5 Pro. [Digital Foundry's release analysis](https://www.youtube.com/watch?v=qsBU0bcpONA), also [summarized by Game*Spark](https://en.gamespark.jp/article/2026/11/18/2452.html), reports ray-traced indirect illumination and reflections across consoles, including rough surfaces. It describes colored light from large luminous panels and tinted glass, plus noise on rough metal and artifacts in layered reflections. These are external findings. The exact ray budget, cache, bounce count and denoiser remain unverified.

Three useful tests follow from that evidence.

- **Move from sun to shelter.** Watch a neutral object near a colored wall. Its shaded side should pick up light from the opening and wall. A global reduction in ambient light fails the walkway test above.
- **Pan past rough metal.** A reflected doorway should broaden as roughness rises and remain plausible after the doorway leaves the frame. AQUA's ordinary screen-space reflection path in [lit.sh](../../Runtime/shaders/lit.sh) fades between roughness 0.2 and 0.45. When it drops out, the local or global environment determines what remains. Improve the fallback first.
- **Switch a sign on at night.** A bright sign should affect a nearby matte wall, a wet surface and the air differently. Test an emissive material alone, then the same sign with a matching area light. AQUA already includes emission in the CPU light solve and supports area lights. Measure update latency and check for duplicated energy before pairing them in production.

## What I would build first

1. **Give terrain plants a representation in the outdoor light solve.** Start with a low-resolution per-species estimate of how much sky passes through a crown. Use the same plant positions, height, rotation, scale and kind as the drawing code. Represent trunks as solid. For leaves, accumulate partial transmission along a ray. Do not copy every leaf triangle or use the solid boxes from the sensitivity test. Cache the static data per terrain tile. Keep wind animation out of the rebuild key. Include edits to species, placement, terrain and scale.
2. **Preserve the direction of incoming light.** For a first prototype, store the visible sky fraction and the average open direction at each point. Compare with a directional visibility basis if a bright horizon or side opening gives poor results. Apply visibility to incoming sky radiance before the diffuse bounce solve. Leave direct sun visibility to the existing cascades. Avoid applying the same canopy loss again through ground tint, material AO and [screen-space AO](../../Runtime/shaders/fs_ssao.sc). Favor the existing room texture layout because some terrain shader variants already use all 16 texture slots.
3. **Connect sky, surfaces, reflections and air.** [environment.cpp](../../Runtime/src/environment.cpp) converts procedural sky colors into a map with constant color across each row. [fs_sky.sc](../../Runtime/shaders/fs_sky.sc) adds directional features and clouds to the visible sky. The sun also receives a cloud mask. The diffuse and glossy environment can therefore miss the bright side of a cloud bank. Generate an inexpensive directional sky sample set from the same weather state. Exclude the solar disc where the direct sun already supplies its energy. Filter that set separately for diffuse and rough specular light.
4. **Test motion before raising volumetric quality.** The working tree's `fillAir` already uses 160 × 90 × 64 cells at level 2. [cs_air.sc](../../Runtime/shaders/cs_air.sc) evaluates shadowed direct sun and lamps, [cs_airsum.sc](../../Runtime/shaders/cs_airsum.sc) integrates them, and [fs_airover.sc](../../Runtime/shaders/fs_airover.sc) adds that light over the scene. The analytic sky haze is already present. If the integrated volume takes ownership of that haze, use a single composition of attenuated surface light plus in-scattering. Cross-fade to the far solution. With valid history the inspected code retains 90% of the previous cell. A simple step response retains about 35% after ten frames. That is a mathematical prediction, not a measured trail. Test a moving lamp and a hard cut. Reject incompatible history before adding more samples.

For scaling beyond one grid, compare [visibility-aware probe interpolation](https://research.nvidia.com/publication/2019-05_dynamic-diffuse-global-illumination-ray-traced-irradiance-fields) and [cascaded volumes and probe scheduling](https://research.nvidia.com/publication/2021-05_scaling-probe-based-real-time-dynamic-global-illumination-production). AQUA already has wall tests and camera-following volumes. Keep those as a control. Test a narrow doorway and a wall thinner than one probe interval before investing in a new representation.

### Checks for a first implementation

| Scene | Pass condition | Failure to watch for |
|---|---|---|
| Forest, diffuse sky only | Removing nearby crowns changes the samples beneath them more than those in an open clearing. Rotating the camera in place preserves the world-space result. | Black leaf cards, doubled darkening at roots, or a jump when a tree switches to an impostor |
| Walkway, fixed exposure | The ceiling gets warm light while the far floor stays sheltered. A thin wall blocks a bright source. | Leaks, seams at box edges, or a delayed flash when a room loads |
| Lake, moving clouds | A gray sphere, rough metal and water respond to the same passing cloud. | A blue reflection under gray sky, or two applications of haze |
| Wet street at night | The pool of light follows the lamp. The reflection fades smoothly as its source leaves the view. | Afterimages in fog, sudden loss of the reflection, or excessive bloom |

Keep the camera path, sun, exposure and saved quality settings fixed within each comparison. Measure steady GPU time, CPU grid build time, time until a changed tile is visible, peak memory and frame-time spikes separately. Repeat at 1080p on D3D11, Vulkan and OpenGL before selecting defaults. No runtime cost or frame-rate improvement is claimed in this study.

## Evidence and repeat procedure

[Tests.zip](Tests.zip) includes the standalone C++ test, its build script, measurement scripts, logs and additional PNGs. The four images in this report are lossless encodings of the RGB output. The console example above was tested through renderer settings. It was not entered through the Studio UI.

1. Use the local Windows Release build at `D:/Github/Engine/build/engine` with matching runtime headers, shaders, library and DetailTests objects. The script reads compiler and linker options from Ninja. It assumes the installed Visual Studio 18 Build Tools path and the repository path used here. The fog work in progress is required for case 6 and the `fogLight` field. A clean checkout of the base commit alone lacks those additions.
2. Extract the archive to a separate writable folder. In that folder, run `./probe.ps1` in PowerShell. It creates a hidden D3D11 window and writes RGBA files. Run `python stats.py` and `python boxes.py` there with NumPy and Pillow. Use an empty folder for each run to avoid mixing captures.
3. Check `measured.txt` against the console. The three match flags refer to coefficients, wall distances and center visibility. Check the two repeated room pairs. If a pair differs or looks identical to the global sky, allow the asynchronous light job more time and repeat.

**Capture conditions.** 1280 × 720, 32 renders per image, default runtime graphics, perspective, fixed exposure 1. Forest uses static level matrices, without a running weather or gameplay simulation. The eye-level camera looks from (0, 2, −3) to (0, 2, 20). The upper camera looks from (0, 7, −13) to (0, 3, 25). Case 0 is the saved level, 1–3 isolate single settings, 4 combines them, 5 also changes the sun, 6 adds direct light in fog, 7 repeats the baseline, and 8 uses the gentle settings. Cases 5–6 were exploratory and do not support the single-variable conclusions. The 390-placement test uses cases 0 and 8.

**Measurement details.** Percentiles use the full frame and the display-space proxy 0.2126 R + 0.7152 G + 0.0722 B. Patch coordinates in `boxes.py` use a top-left origin and exclude the upper endpoints. Ceiling, sheltered floor and column are room patches 1, 3 and 5. The rock and distant trees are walk patches 1 and 3. The second array in `stats.txt` gives mean, standard deviation, mean maximum channel difference and percent of pixels with a channel difference of at least four codes from case 0. Both repeated room pairs matched exactly. Repeated Forest baselines differed in 117 and 237 RGB channel values out of 2,764,800, with maximum differences of 8 and 9 respectively. The reported percentiles were stable to one decimal place.
