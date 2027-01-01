# How the most popular games handle graphics
### Research report 4 · What the best-selling and most-played games render, how they render it, and what AQUA can take from them · January 2027

**Scope.**
- **Which games:** the top of Wikipedia's *List of best-selling video games* (checked 1 January 2027), plus live-service games that are "popular" by players rather than copies (Fortnite, Counter-Strike 2). I also included the three games your engine brief names as the target style: **Uncharted, RDR2 and GTA**.
- **Sources:** the studios' own talks (SIGGRAPH *Advances in Real-Time Rendering*, GDC), their research papers, official announcements, and Adrian Courrèges' frame-by-frame study of GTA V.
- **Limits:** every engine here is proprietary. Where a detail comes from a third party's analysis rather than the studio, the report says so. Where nothing public exists, for example GTA VI's renderer, the report doesn't guess.

---

## Summary
1. **The biggest hits are rarely the most technically advanced.**
   - Tetris, Minecraft, Wii Sports, Mario Kart, Terraria and Stardew Valley lead on sales with simple rendering. They win on art direction, readability and running on everything.
   - The technical leaders in the top 50 (GTA V, RDR2, Cyberpunk 2077, Call of Duty) pair their technology with very strong art direction and technical art.
2. **Rockstar's renderers are deferred, have large streaming systems, and put atmosphere first.**
   - GTA V (2013): a deferred pipeline with 5 render targets, 4 shadow cascades in one atlas, a low-resolution environment cubemap each frame, planar reflections for water, and seamless streaming.
   - RDR2 (2018): a unified system for sky, clouds, fog and volumetric light.
   - Both received ray-traced upgrades years later on mature raster bases (GTA V Enhanced, 2025).
3. **Naughty Dog's look comes as much from technical art as from the renderer.** Their SIGGRAPH talks on Uncharted 4 and The Last of Us Part II are about HDR colour LUTs, mip fog, micro-shadowing, wetness and moss shading, and a pivot-based wind system in the vertex shader. Artists author these features, and they are cheap to run.
4. **Shooters at 60+ FPS choose forward or clustered rendering, and precompute heavily.**
   - Doom Eternal uses clustered light and decal binning.
   - Call of Duty invests in precomputed lighting, ground-truth AO (GTAO), and software variable-rate shading.
   - Counter-Strike 2 uses forward rendering on D3D11 and Vulkan.
5. **Temporal reconstruction is everywhere.** TAA, then temporal upscaling (TSR in Fortnite, FSR and DLSS in Source 2 and Cyberpunk), and denoising for ray tracing (DLSS Ray Reconstruction in Cyberpunk). Reports 1 and 2 already put TAAU and upscalers on AQUA's list. This confirms that priority.
6. **Ray tracing arrives as a later layer.** GTA V Enhanced, The Witcher 3's next-gen update, Minecraft RTX and Cyberpunk's Overdrive mode all added RT to renderers that were already complete and tuned for raster. For a one-person engine, that's the right order too.
7. **For AQUA, the highest-value lessons are:**
   - Rockstar's integrated atmosphere: AQUA already has volumetric air in a 3D texture, clouds and fog, so the task is to unify them.
   - Naughty Dog's cheap, artist-driven shader features: wetness, wind, LUT grading, mip fog.
   - A reflection strategy: AQUA has mirrors but I found no reflection probes or SSR.
   - GTAO in place of plain SSAO.
   - Clustered lights for night-time and interior scenes.

---

# Part I: The games

## 1. Overview
Sales figures are from Wikipedia's list, checked 1 January 2027. Engine and API details are from the sources named in each section.

| Game (rank by sales) | Engine | Pipeline, as documented | Signature techniques | Main source |
|---|---|---|---|---|
| **Minecraft** (425 M) | Java: own OpenGL renderer. Bedrock: **RenderDragon** (DirectX on Windows, Metal, Vulkan on Switch, GNM on PlayStation, GL ES on Android) | Forward. Deferred PBR path in Bedrock's *Vibrant Visuals* mode | Chunk meshes. DXR 1.1 ray tracing (RTX). Vibrant Visuals: directional light, PBR textures, pixel-aligned shadows, atmospheric sky | Minecraft Wiki (RenderDragon, Vibrant Visuals) |
| **GTA V** (235 M) | RAGE | **Deferred**, HDR. PC 2015: D3D11. *Enhanced* 2025: DirectX 12 with RT | Realtime 128² environment cubemap converted to a dual-paraboloid map. 4 CSM cascades in a 1024×4096 atlas. Planar reflection for water. SSAO. SSS. Low-poly LOD meshes. Streaming. Enhanced: RT GI and reflections, a second bounce added in a 2025 update | Courrèges, *GTA V Graphics Study* (3 parts). News coverage of Enhanced |
| **Red Dead Redemption 2** (89 M) | RAGE | Deferred, PBR. PC: Vulkan and D3D12 | A unified atmosphere: sky, clouds, fog and volumetrics as one system | Bauer, SIGGRAPH 2019 Advances |
| **PUBG** (80 M) | Unreal Engine 4 | UE4 deferred | Large maps with Unreal's streaming | (Public engine choice) |
| **Skyrim / Fallout 4** (65 M / 35 M) | Creation Engine | Deferred (Fallout 4) | Cell-based world streaming | (Public engine information) |
| **The Witcher 3** (65 M) | REDengine 3 | Deferred. 2022 next-gen update added RT GI, reflections and shadows | RT retrofit years after launch | Third-party analyses of the update |
| **Call of Duty** (BO3 43 M, MW 2019 41 M) | IW engine (Activision) | Forward+, heavy precomputation | **GTAO** (ground-truth AO). **Software variable-rate shading** (MW 2019). **Precomputed lighting** advances. Physically based multi-layer materials | Activision research papers. SIGGRAPH 2020 Advances (Drobot; Sloan & Silvennoinen) |
| **Cyberpunk 2077** (40 M) | REDengine 4 | Deferred, RT. *Overdrive*: path tracing | ReSTIR direct lighting and GI, radiance caching, DLSS Ray Reconstruction | ReSTIR course 2023 (Kozlowski). GDC 2024 NVIDIA session |
| **Zelda: Breath of the Wild** (36 M) | Nintendo in-house | Stylised, runs on Wii U and Switch-class hardware | Art direction that holds up on low-power hardware | (Little public rendering detail) |
| **Elden Ring** (30 M) | FromSoftware in-house | — | Art direction, atmosphere | (Little public rendering detail) |
| **Fortnite** (live service) | **Unreal Engine 5** (5.1 since Dec 2022) | Deferred, virtualised geometry and shadows | **Nanite**, **Lumen** (dynamic GI and reflections), **Virtual Shadow Maps**, **TSR** (temporal upscaling) | Epic/Fortnite announcement, Dec 2022 |
| **Counter-Strike 2** (live service) | Source 2 | **Forward**. D3D11 by default on Windows, Vulkan on Linux and Steam Deck | FSR upscaling. Volumetric smoke | Valve Developer Community (Source 2) |
| **Uncharted 4 / TLOU Part II** (target style) | Naughty Dog in-house | Deferred lighting (per the SIGGRAPH 2016 talk coverage) | *Technical art*: HDR colour LUTs, mip fog, BRDF micro-shadowing, moss and wetness shading, glass. Procedural vertex animation (pivot-based wind, hair, cloth). Separate water renderer | SIGGRAPH 2016 *Technical Art of Uncharted 4*. SIGGRAPH 2020 *Technical Art of TLOU Part II* |
| **Doom Eternal** (technical reference) | id Tech 7 | **Forward**, clustered. Vulkan on PC | **Hybrid binning** of lights and decals (clusters, built on the GPU). Geometry caches. Gore system. Very high frame rates | Geffroy, Gneiting, Wang, SIGGRAPH 2020 Advances |

GTA VI (2026, 32.5 M) is already in the top 30. Rockstar hasn't published a technical breakdown, so it isn't analysed here.

## 2. GTA V: one frame, taken apart
Courrèges captured a frame of the PC version (D3D11). These passes matter most for a game like the one AQUA targets:

| Pass | What it does | Cost/size noted | Lesson |
|---|---|---|---|
| **Environment cubemap** | Each frame, 6 faces of 128×128 HDR, about 30 draws each, scenery only (no cars or characters). Converted to a dual-paraboloid map | Small | Dynamic reflections **don't need to be accurate**: low-resolution and scenery-only is enough for car paint |
| **Culling and LOD** | Frustum culling, occlusion, low-poly versions | — | Streaming and LOD are the base of everything else |
| **G-buffer** | 5 render targets: diffuse, normal, specular, irradiance and more | About 15 % of the frame | Deferred rendering suits many lights and decals in a city |
| **Shadows** | 4 cascades in one 1024×4096 texture, about 1,000 draws | — | Four cascades and one atlas, the same approach AQUA uses (AQUA has 3) |
| **Planar reflection** | Water reflection from a second, simplified render | — | Water gets its own reflection path |
| **SSAO** | Half-resolution AO | — | A standard part of the frame |
| **Subsurface scattering** | Screen-space skin and foliage | — | Characters need it to look alive |
| **Water, atmosphere, transparents** | Separate passes after lighting | — | Water is a system of its own |
| **Post** | Tone mapping with eye adaptation, bloom, FXAA, lens distortion, DOF, lens flares, anamorphic streaks | — | Cinematic camera effects are part of the look |
| **Streaming and "no loading screens"** | Transitions (like the character-switch zoom) hide streaming | 256 MB RAM + 256 MB VRAM on PS3 | Presentation can hide streaming |

## 3. RDR2: atmosphere as one system
Fabian Bauer's SIGGRAPH 2019 talk title describes the approach: *a complete and integrated solution* for sky, clouds, fog and volumetric effects.
- **The key idea is that every kind of participating medium shares one lighting model.** Sky, clouds, height fog, local fog and god rays all do, so they never disagree at their borders. The result is what gives RDR2 its look at dawn and dusk.
- **The techniques usually associated with this approach,** which need confirming in the talk slides before you copy them:
  - raymarched volumetric clouds
  - a camera-aligned volume texture for fog and light scattering
  - temporal reprojection, so each frame only updates part of the work
  - sharing the sun's shadow and the cloud shadows across all of them

## 4. Naughty Dog: technical art as the main lever
From the abstracts of *The Technical Art of Uncharted 4* (SIGGRAPH 2016) and *The Technical Art of The Last of Us Part II* (SIGGRAPH 2020):
- **Colour:** HDR colour LUTs for grading, authored per scene.
- **Distance:** mip fog, where distant surfaces sample lower mips tinted by fog. This softens detail with distance cheaply.
- **Materials:**
  - BRDF micro-shadowing (cavities from the AO map darken the specular too)
  - moss shading (by world-up direction)
  - wetness shading (darker albedo, lower roughness, puddles)
  - glass
- **Motion in the vertex shader:**
  - a global pivot-based wind system (each vertex knows the pivot of its branch)
  - character and particle interaction with foliage
  - hair and cloth animation
  - morph-target wind, skinned morph targets
  - keyframed and ambient shader animation
- **A separate water renderer.**

Each of these is cheap at runtime and authored by artists. Together they produce much of the look people associate with Uncharted.

## 5. Shooters: frame rate first
- **Doom Eternal:**
  - forward rendering with **clustered** lights and decals (hybrid binning built on the GPU), so many small lights and decals cost little
  - Vulkan only on PC
  - the same pipeline on every platform
- **Call of Duty:**
  - **GTAO** gives AO close to ray-traced reference at screen-space cost, plus a matching specular occlusion term
  - **software VRS** (MW 2019) shades less in low-contrast regions without needing hardware VRS
  - **precomputed lighting** (baked GI, probes) for the static world, with dynamic objects lit from probes
- **Counter-Strike 2:** forward rendering on D3D11 (Vulkan on Linux and Steam Deck), FSR for upscaling. Source 2 uses deferred rendering only in some games (Dota 2, Deadlock).

## 6. Unreal Engine 5 in Fortnite
Fortnite moved to UE 5.1 in December 2022 with:
- **Nanite:** virtualised geometry
- **Lumen:** dynamic GI and reflections, software or hardware RT
- **Virtual Shadow Maps:** very high-resolution shadows, cached per page
- **TSR:** temporal super resolution

The engine is built around GPU-driven rendering, software rasterisation of small triangles, and caching everything that didn't change. That's the opposite of a one-person engine's budget, but one idea transfers: **cache shadows and only redraw what changed** (report 1, step 10).

## 7. Minecraft: reach over fidelity
- **Two engines:**
  - Java Edition's OpenGL renderer.
  - Bedrock's RenderDragon, one engine over DirectX, Metal, Vulkan, GNM and OpenGL ES. It gives the same game on phones, consoles and PCs.
- **Features added on top, by hardware tier:** DXR ray tracing on capable PCs, and *Vibrant Visuals* (deferred PBR, directional shadows, atmospheric sky) as a mode.
- **The lesson:** scalability tiers are a design choice that started on day one.

## 8. Path tracing at the top end: Cyberpunk 2077
*RT: Overdrive* path-traces direct and indirect light with **ReSTIR**: reuse of light samples across neighbouring pixels and frames, plus radiance caching and DLSS Ray Reconstruction for denoising. It's the upper bound of today's real-time rendering. It depends on vendor technology and very high-end GPUs, and it came after years of work on the raster renderer.

---

# Part II: Patterns

| # | Pattern | Seen in | Why it matters for AQUA |
|---|---|---|---|
| 1 | **Art direction and technical art beat raw features** | Minecraft, Zelda, Elden Ring, Naughty Dog | A cinematic look comes from colour grading, atmosphere, materials and wind as much as from GI |
| 2 | **Deferred for cities and many lights, forward for speed and MSAA** | GTA V, RDR2 (deferred). Doom, CoD, CS2 (forward, clustered) | AQUA is forward. Clustered forward (report 1, step 14) gives most of deferred's benefit for lights without a G-buffer |
| 3 | **Streaming is hidden by design** | GTA V transitions, UE World Partition, Rockstar | Report 3's plan is the engine half. Level design and transitions are the other half |
| 4 | **Temporal everything** | Every modern title | TAAU and then FSR/DLSS (reports 1 and 2) are the right priority |
| 5 | **Precomputed plus dynamic lighting** | CoD, GTA V (irradiance in the G-buffer), RDR2 | Bake what doesn't move (probes, AO), compute what does (sun, characters) |
| 6 | **Scalability tiers from day one** | Minecraft, CS2, Fortnite | Decide Low, Medium and High feature sets early. AQUA already has presets, and the Polygon report found Low slower than High in one case, so test each tier |
| 7 | **RT added later on a finished raster base** | GTA V Enhanced, Witcher 3, Minecraft, Cyberpunk | Don't start with RT. D3D12 makes it possible later (report 2) |
| 8 | **Atmosphere as one system** | RDR2 | AQUA's separate air, fog, clouds and shafts passes should share one lighting model |
| 9 | **Cheap reflections are enough** | GTA V (128² cubemap, scenery only) | A low-resolution probe system goes a long way before SSR or RT |

---

# Part III: What this means for AQUA

## 9. What AQUA already has, compared with these games
Found in `Runtime/src` and `Runtime/shaders` (file names are AQUA's):

| Feature | AQUA | Closest reference |
|---|---|---|
| Forward metallic-roughness shading | yes (`fs_lit`) | Doom, CS2 (forward) |
| Cascaded sun shadows | 3 cascades, Donut's stable planar setup | GTA V: 4 |
| Contact shadows | yes | — |
| Ambient occlusion | SSAO (`fs_ssao`), `horizon.hpp` | CoD GTAO |
| Volumetric air | compute into a 3D RGBA16F texture (`cs_air`, `cs_airsum`) | RDR2-style volume |
| Clouds, sky, fog, light shafts | `fs_cloud`, `fs_deepclouds`, `fs_sky`, `fs_mist`, `fs_shafts` | RDR2 (as one system) |
| Water, rivers, surf | `fs_water`, `fs_river`, `fs_breaker` | GTA V, Naughty Dog (own renderers) |
| Mirrors and monitors | planar rendering | GTA V planar water |
| Wind and grass | `wind.sh`, `sway.sh`, `vs_grass`, GPU plants | Naughty Dog pivot wind |
| Impostors, LOD | yes | GTA V low-poly LOD |
| Wet ground | `fs_groundwet` | Naughty Dog wetness |
| Eye adaptation, bloom, DOF, motion blur, FXAA, TAA, CAS | yes | GTA V post |
| Outdoor bounce light, area lights | yes | — |
| **Reflection probes / SSR** | **none found by name search** | GTA V cubemap |
| **Clustered lights** | **no** | Doom, CoD |
| **Colour grading LUT** | unclear (name search inconclusive) | Naughty Dog |
| **Skin SSS** | only a skin shadow program | GTA V SSS |

## 10. Recommendations, ordered by value for the milestone and the target style
Each one fits the measure-first rules of reports 1–3.

1. **Reflection probes, GTA V style.**
   - A few baked (or low-rate realtime) 128–256² cubemap probes per area, blended by distance, used for specular on every surface. Only the sky reflects today.
   - Optionally, one realtime probe near the player at low resolution (scenery only), as GTA V does, for wet streets and cars.
   - **Test:** a wet street and a glossy floor show their surroundings. GPU time within a set budget.
2. **Colour-grading LUT, Naughty Dog style.**
   - A 3D LUT (32³) applied in the tone-mapping pass, authored per area or per time of day. Artists grade a screenshot in any image editor, and AQUA bakes the LUT from it.
   - Almost free at runtime, and the biggest single lever for a cinematic look.
3. **Unify the atmosphere, RDR2 style.**
   - Make AQUA's air volume, fog, clouds and shafts share one lighting model: the same sun colour and shadow, the same phase function, and cloud shadows applied to fog and ground.
   - Add temporal reprojection to the volume, so each frame updates only part of it.
   - This gives a Red Dead look from parts AQUA already has.
4. **GTAO in place of SSAO, CoD style.**
   - The Activision paper gives the formulation, including specular occlusion.
   - Same cost class as SSAO, closer to reference, and better micro-shadowing on characters and rocks.
   - Check the paper's licence and notes before copying any code. Implementing from the paper is safe.
5. **Technical-art shader features, Naughty Dog style.**
   - Extend wetness from the ground to all materials.
   - Add moss and dust by world-up direction.
   - Move wind to pivot-based (pivots baked per vertex at import).
   - Add mip fog.
   - Each is a small shader change, with the authoring settings exposed in Studio.
6. **Skin subsurface scattering** for the characters: a screen-space separable SSS pass restricted to skin pixels (a stencil or material ID). Close-ups in cinematics need it.
7. **Clustered lights, Doom style** (report 1, step 14), when night or interior scenes have many lamps.
8. **Scalability tiers:** define Low, Medium and High feature sets explicitly, and benchmark each on the report 1 routes.
9. **Later:** ray tracing (GI or reflections) through D3D12, as GTA V Enhanced and The Witcher 3 did. It comes after the native D3D12 backend (report 2, phase 3).

## 11. What not to copy
- **Nanite, Lumen, Virtual Shadow Maps:** they need large teams. Your own rules already exclude virtual geometry unless profiling justifies it.
- **Path tracing, Cyberpunk style:** it needs top-end hardware and vendor denoisers, and it came after years of raster work.
- **A full deferred rewrite, just because GTA V and RDR2 are deferred:** AQUA's forward renderer, plus clustered lights and probes, gets most of the visual benefit. The earlier reports found AQUA's costs are in foliage pixels, which deferred rendering doesn't fix.

---

## Separate from this report: traversal prototype
Before you asked for this report, I'd started on climbing and cover for the milestone. The compiled and tested code is saved in `traversal-prototype/`:
- `traversal.hpp`: ledge finding, shimmy along a ledge, cover-edge finding and sliding, motion warping.
- `test.cpp`: tests against a box world (all pass).

It isn't part of this report, and you can ignore it until you get to the milestone.

---

## References
- Wikipedia, *List of best-selling video games* (checked 1 Jan 2027). https://en.wikipedia.org/wiki/List_of_best-selling_video_games
- Adrian Courrèges, *GTA V – Graphics Study*, parts 1–3 (2015). https://www.adriancourreges.com/blog/2015/11/02/gta-v-graphics-study/
- Fabian Bauer (Rockstar), *Creating the Atmospheric World of Red Dead Redemption 2: A Complete and Integrated Solution*, SIGGRAPH 2019 Advances in Real-Time Rendering. https://advances.realtimerendering.com/s2019/index.htm
- Waylon Brinck, Andrew Maximov (Naughty Dog), *The Technical Art of Uncharted 4*, SIGGRAPH 2016. https://www.advances.realtimerendering.com/other/2016/naughty_dog/index.html
- Waylon Brinck, Steven Tang (Naughty Dog), *The Technical Art of The Last of Us Part II*, SIGGRAPH 2020 Advances. https://advances.realtimerendering.com/s2020/
- Jean Geffroy, Axel Gneiting, Yixin Wang (id Software), *Rendering the Hellscape of Doom Eternal*, SIGGRAPH 2020 Advances. https://advances.realtimerendering.com/s2020/RenderingDoomEternal.pdf
- Michal Drobot (Infinity Ward), *Software-Based Variable Rate Shading in Call of Duty: Modern Warfare*. Peter-Pike Sloan, Ari Silvennoinen (Activision), *Precomputed Lighting Advances in Call of Duty: Modern Warfare*. Both SIGGRAPH 2020 Advances.
- Jorge Jimenez et al. (Activision), *Practical Realtime Strategies for Accurate Indirect Occlusion* (GTAO). https://www.activision.com/cdn/research/PracticalRealtimeStrategiesTRfinal.pdf
- Pawel Kozlowski (NVIDIA), *Cyberpunk 2077 – Ray Tracing: Overdrive ReSTIR Integration*, ReSTIR course 2023. https://intro-to-restir.cwyman.org/presentations/2023ReSTIR_Course_Cyberpunk_2077_Integration.pdf. GDC 2024, *RT: Overdrive in Cyberpunk 2077 Ultimate Edition*. https://www.nvidia.com/en-us/on-demand/session/gdc24-gdc1002/
- Epic Games / Fortnite, *The Next Generation of Fortnite Battle Royale is Powered by Unreal Engine 5.1* (Dec 2022). https://www.fortnite.com/news/drop-into-the-next-generation-of-fortnite-battle-royale-powered-by-unreal-engine-5-1
- Valve Developer Community, *Source 2*. https://developer.valvesoftware.com/wiki/Source_2
- Minecraft Wiki, *RenderDragon* and *Vibrant Visuals*. https://minecraft.wiki/w/RenderDragon · https://minecraft.wiki/w/Vibrant_Visuals
- Tom's Hardware (Feb 2025) and TweakTown (Jun 2025) on GTA V Enhanced ray tracing.
