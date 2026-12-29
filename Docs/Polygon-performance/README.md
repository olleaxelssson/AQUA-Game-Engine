# Polygon performance: what makes AQUA faster

Measured 2026-12-29 on commit `5c3902b`. No engine code is changed. All prototypes ran in a separate copy of the renderer (`build/polygon-lab`, sources in [Probes](Probes)).

**Labels.** *Measured*: a run on this computer. *Ceiling*: a measured run that removes the work completely, so no real change can gain more. *Estimate*: a calculation, with its basis. *Vendor*: a number from a company about its own product.

## Status

**Items 1 and 2 are in the engine since 2026-12-29** (log entry 187). The measured result is a little better than the prototype: Forest on Low went from 125 to 201 FPS and Canopy from 159 to 192 FPS, at 1080p with Direct3D 11. The work changed three statements below:

- Conservative depth needs no patch of `shaderc` and no extra compile step. `fs_farpass.sc` passes the name on to the HLSL compiler. It works on Direct3D 11, Direct3D 12 and Vulkan. OpenGL has no gain from this part.
- Item 2 is now measured on all four APIs: −14 to −16 % at eye height, but about −4 % on OpenGL.
- In the color pass, the place of the early `discard` changes the time by up to .7 ms (Direct3D 11, 60 m).

**Item 3 is in the engine since 2026-12-29** (log entry 188), both steps at once. 25,600 boxes went from 142 to 236 FPS, or −2.8 ms, where the estimate was 4.0–4.4 ms for a frame. Its "Later" part, instance data that stays on the card, is not built.

**Item 4 is in the engine since 2026-12-29** (log entry 189), for games that run: −3 to −6 % GPU time in forests at eye height, as measured before. The report did not say that the "far" map starts at only 15 m, so a late shadow of a moving thing would show. The engine now draws the map in each frame when something moves there or when the view turns fast.

The rest of this report describes the engine **before** these changes.

## 1. Conclusions

1. **Forests are limited by the graphics card, and mostly by pixels.** At 1080p the Forest scene draws about 25 million pixels for a picture of 2 million. The processor needs 1.5 ms of a 6.5 ms frame.
2. **Scenes with many separate objects are limited by the processor.** With 25,600 boxes the card needs 1.7 ms and the processor 6.2–6.8 ms.
3. **Low graphics settings are slower than high ones in most scenes.** "Ambient occlusion: Off" also removes the depth prepass. In Forest at 1080p, the Low values run at 121 FPS and the high ones at 155. With the prepass kept, Low reaches **158 FPS**. This is the best gain for the least work.
4. **Four small changes to how distant trees are drawn give 14 % less GPU time in Forest and 16 % in Canopy**, with a picture that looks the same (PSNR 59 to 60 dB). They depend on each other: near-to-far order alone gives nothing.
5. **Together, 3 and 4 take Forest on Low from 121 to 190 FPS (+57 %)**, measured with the normal render thread.
6. **A new architecture is not the next step.** Mesh shaders, a visibility buffer and GPU occlusion culling attack costs that are small here. A perfect occlusion test, measured, gave 0–3 %.

| Do | What | Gain at 1080p | Kind | Effort |
| --- | --- | --- | --- | --- |
| 1 | Keep the prepass when AO is off | Forest on Low −1.97 ms: 121 → 158 FPS | Measured | Hours |
| 2 | Impostor package (4 parts) | Forest −.93 ms (−14 %), Canopy −.95 ms (−16 %) | Measured | 2–4 days |
| 3 | Keep batch memory, then a parallel object loop | Boxes −.84 ms (−13 %), then about −1.5 ms more | Measured, then estimate | 1 day, then 3–5 days |
| 4 | Far sun shadow every second frame | Forest −.19 ms (−3 %) | Measured | 1–2 days |
| 5 | Temporal upscaling | Forest −1.4 ms (−20 %) at 67 % size, before the cost of a better filter | Measured, in part | 2–4 weeks |

Effort is an estimate for one developer who knows the renderer, tests included.

## 2. The engine as it is

| Subject | Found in the project |
| --- | --- |
| API | bgfx (API 178) with its own render thread. Direct3D 11 is the default. Vulkan, OpenGL and Direct3D 12 can be chosen (`Runtime/host/graphics_api.hpp:8`) |
| Platform | Windows x64 only (`Docs/Export.md`). **The project states no minimum hardware and no target FPS** |
| Test computer | i5-13400F, RTX 3050 OEM 8 GB, driver 610.60, Windows 11 |
| Content | Low-poly levels: outdoor levels with terrain plants (Forest, Canopy), and levels of some hundred separate objects (Breakwater) |

### The path of one frame

| Step | Where (`Runtime/src/lighting.cpp`) | What happens |
| --- | --- | --- |
| Gather | `gather`, 1520 | Scans every object in every frame. Two parallel scans, then **one serial loop** (1726) that picks the detail level and puts a copy of each object in a batch |
| Plants | `pickOnCard`, 2090; `pickPlants`, 765 | A compute shader tests each plant against the view, picks mesh or impostor, and fills indirect draws |
| Sun shadows | `drawShadows`, 4078 | 3 cascades of 1024², all drawn again in every frame |
| Depth prepass | `drawColor`, 4439, called at 5448 | All opaque objects, depth only. **Only when AO is on** |
| AO | same frame graph | Half size, with blur |
| Color | `drawColor` | Forward shading, no depth write, `LEQUAL` test, RGBA16F |
| Rest | `FrameGraph`, 5317 | Water, decals, bloom, tone mapping, FXAA |

**Already in place:** indirect instancing, meshoptimizer detail levels, octahedral impostors, position-only shadow indices, frustum culling, software occlusion culling on the processor, early depth rejection in the color pass of impostors, dynamic picture size with temporal edges, wait counters. `reusePlants` and `reuseSun` exist but are off by default.

**Not in place:** face culling, persistent instance data, multi-draw, GPU occlusion culling, motion vectors.

## 3. Baseline

*Measured.* Normal render thread, no frame limit, hidden window, 500 frames, medians. Forest has 10,000 plants. "Foot" is eye height; 60 is a camera height in metres.

| Scene | Size | FPS | Frame ms | p95 | GPU ms | Processor ms | Limit |
| --- | --- | ---: | ---: | ---: | ---: | ---: | --- |
| Forest, foot | 1280×720 | 251 | 3.99 | 4.74 | 3.96 | 1.60 | GPU |
| Forest, foot | 1920×1080 | 147–155 | 6.46–6.81 | 6.7–7.9 | 6.44–6.75 | 1.54 | GPU |
| Forest, foot | 2560×1440 | 95 | 10.54 | 11.65 | 10.50 | 1.63 | GPU |
| Forest, foot | 3840×2160 | 49 | 20.53 | 23.33 | 20.46 | 1.55 | GPU |
| Forest, moving camera | 1920×1080 | 148 | 6.75 | 7.19 | 6.74 | 1.52 | GPU |
| Canopy (a real game) | 1920×1080 | 157 | 6.38 | 6.72 | 6.35 | .97 | GPU |
| Breakwater (a real game), 60 | 1920×1080 | 1,167 | .86 | 1.08 | .85 | .22 | GPU |
| Crowd, 400 animated | 1920×1080 | 733 | 1.36 | 1.64 | 1.36 | .33 | GPU |
| 25,600 boxes | 1920×1080 | 147–160 | 6.25–6.81 | 7.7–8.1 | 1.73 | 6.2–6.8 | **Processor** |
| Wall that hides boxes | 1920×1080 | 143 | 7.00 | 8.67 | 2.27 | 6.98 | **Processor** |

A range shows the results of separate runs. Drawing only: scripts, physics and sound of the games did not run.

### The graphics APIs

*Measured*, Forest, foot, 1080p, two runs each: Vulkan 6.32 ms, Direct3D 11 6.44–6.49 ms, Direct3D 12 **7.78–7.81 ms**. OpenGL did not run in the lab. Vulkan got smaller plant shaders in `5c3902b`; Direct3D did not.

## 4. Where the time goes

### Forest: pixels first, then geometry

GPU ms of each pass at 1080p (*measured*). The two columns are different camera heights:

| Pass | Foot | 60 m |
| --- | ---: | ---: |
| Sun cascades 1 / 2 / 3 | .45 / .19 / .49 | .25 / .01 / .22 |
| Depth prepass | 2.07 | 1.58 |
| AO and depth copy | .24 | .21 |
| Color | 2.59 | 3.23 |
| Post effects, water, copies | .66 | not totalled |

I then switched parts off to find the stage (*ceilings*, foot, 1080p, 6.42 ms):

| Removed | Change | Meaning |
| --- | ---: | --- |
| All pixels of the prepass, color pass and sun | −3.20 ms (50 %) | Rasterization, pixel shaders, depth and bandwidth |
| Also the geometry in view | −1.43 ms more (22 %) | Vertex work, triangle setup |
| Also the geometry in the sun shadows | −.16 ms more (2 %) | |
| What is left | 1.63 ms (25 %) | Full-screen passes, clears, plant selection |

Passes overlap on the card, so these parts are a guide and not an exact sum.

- **Impostors** cost 1.5 ms at eye height (23 %) and 3.2 ms at 60 m (50 %).
- **Overdraw** is the main waste: 12.5 pixel shader runs for each pixel of the picture. In the prepass, each impostor writes its own depth. The card then cannot reject hidden pixels early.
- **Bandwidth** is not the first limit at 1080p: a color format of half the size changed the time by −.10 ms, within noise. I did not measure memory traffic directly.
- **Memory size** is not a limit in these scenes.
- **Triangles** are not the first limit, but not free: 5.1 million enter the card and 8.6 million vertices are shaded. Trees are separate leaf cards, so better indexing cannot help much (12,188 triangles need at least 15,888 positions).

### Boxes: one serial loop

Processor ms of `gather` (*measured*, frame 6.66 ms):

| Part | ms |
| --- | ---: |
| Prepare | .67 |
| Parallel scan | .63 |
| **Serial loop over objects** | **2.73** |
| Put visible objects in batches | 1.11 |
| Everything else | 1.5 |

The render thread waits for this thread for 6.3 ms of each frame.

## 5. Roadmap

Ordered by gain for the effort.

### 1. Keep the depth prepass when AO is off

`lighting.cpp:5273` sets `post.ssao = false` when the player selects AO "Off", and the prepass runs only inside `if (post.ssao)`. Without it, hidden tree pixels get full lighting.

*Measured*, GPU ms at 1080p, all values "Low":

| Scene | Low now | Low with prepass | Change |
| --- | ---: | ---: | ---: |
| Forest, foot | 8.27 | 6.30 | −24 % |
| Forest, 60 m | 7.03 | 6.01 | −14 % |
| Crowd | 1.67 | 1.27 | −24 % |
| Wall | 2.12 | 1.85 | −13 % |
| Breakwater | .88 | .77 | −13 % |
| Boxes | 1.33 | 1.43 | **+7 %** |

- **How:** give the prepass its own condition. The AO pass, its blur and the contact shadows stay off.
- **Not yet counted:** the prototype still ran the AO pass (.1–.17 ms), so a real version should be a little faster than this table.
- **Risk:** wireframe and orthographic views must stay without a prepass. Simple scenes lose about .1 ms.
- **Quality:** no visible change. **Hardware:** all. **Depends on:** nothing.

### 2. Impostor package

| Part | What it does | Alone, foot / 60 m |
| --- | --- | ---: |
| A. Conservative depth | The shader promises that its depth is never nearer than the card's own. The card can then reject hidden pixels early. This is already true: `vs_impostor.sc` puts the card in front of the object | −.55 / −.06 ms |
| B. Trim | The card covers the box of the object, not its sphere | −.2 ms / part of the sum |
| C. Early rejection | The color pass tests the known depth before it reads textures, not after | −.10 / −.24 ms |
| D. Near to far | The prepass draws near objects first, in a sequential bgfx view | 0 alone, **−.20 with A** / −.02 |

*Measured* for all four together:

| Scene | Before | After | Change |
| --- | ---: | ---: | ---: |
| Forest, foot, 720p | 4.34 | 3.80 | −12.3 % |
| Forest, foot, 1080p | 6.46 | 5.53 | −14.4 % |
| Forest, foot, 1440p | 9.82 | 8.41 | −14.5 % |
| Forest, foot, 4K | 19.45 | 17.05 | −11.5 % |
| Forest, 30 m, 1080p | 6.96 | 6.33 | −9.0 % |
| Forest, 60 m, 1080p | 6.28 | 5.84 | −6.9 % |
| Forest, moving camera, 1080p | 6.49 | 5.56 | −14.4 % |
| Canopy, foot, 1080p | 6.09 | 5.14 | −15.6 % |

Changes are medians of paired samples, so they can differ a little from the difference between the columns.

![Before on the left, after on the right. Eye height above, 60 m below.](Same-picture.jpg)

- **Quality:** PSNR 59–62 dB at eye height, 51 dB at 60 m. At most .07 % of pixels change by more than 16 of 255. The change comes from the trim and from parts with equal depth.
- **Risk:** the shader compiler of bgfx has no option for conservative depth. I made the shader with Microsoft's compiler (`Probes/ge.py`). A real version needs a small patch to `shaderc`, or this extra step in `compile.ps1`. Start with B and C, which need neither.
- **Hardware:** conservative depth needs shader model 5 (Direct3D 11) or GLSL `depth_greater`. **I tested it on Direct3D 11 only.** Without it the other parts still work.
- **Depends on:** D needs A.

### 3. Faster object loop on the processor

*Measured*, boxes, 1080p:

| Step | Frame ms | Change |
| --- | ---: | ---: |
| Now | 6.48 | |
| Remember the last batch | 6.48 | 0 |
| Also keep the memory of batches between frames | 5.64 | −13 % |
| Also skip the texture size measurement | 5.38 | −17 % (*ceiling*: that work is needed) |

- **First step:** `gather` clears its maps in each frame (1524), so it allocates and copies all instance data again. Keep the memory.
- **Second step (*estimate*):** split the serial loop into parts, each with its own batches, and join them. From about 2.3 ms to .6–.9 ms, so −1.5 ms, on the 6 fast cores. Basis: the scan beside it is parallel already. Expect 4.0–4.4 ms, or 230–250 FPS. I did not build this.
- **Later:** instance data that stays on the card and changes only for moved objects. This also removes most of "prepare" and "put in batches". It is a large change, because many features read these lists.
- **Risk:** the order of batches decides between surfaces with equal depth. Keep it fixed.
- **Gain in Forest and Canopy: none**, because the card is the limit there.

### 4. Far sun shadow every second frame

- *Ceiling* (no third cascade): −.48 ms in Forest, −.57 ms in Canopy. *Measured* every second frame: −.20 ms, and −.19 to −.20 ms on top of item 2.
- **How:** keep the matrix of the old frame with its shadow map. `reuseSun` already has a part of this.
- **Quality:** the test camera stood still. Far shadows of moving things can lag one frame. **I did not check this with a moving camera.** Long frames also do not get shorter: p95 stayed the same.
- **Better, later:** a far cascade that scrolls and draws only the new edge, as Insomniac did [5]. It works badly with trees that move in the wind.
- **Option:** simpler meshes in the far cascade: −.10 ms more, but 2.8 % of pixels change visibly. Not recommended as a default.

### 5. Temporal upscaling

The engine already draws at 77, 67 or 50 % and joins frames. *Measured*, Forest, foot, 1080p:

| Drawn size | GPU ms | Change |
| --- | ---: | ---: |
| 100 % | 6.77 | |
| 77 % | 6.11–6.27 | −7 to −10 % |
| 67 % | 5.18–5.45 | −20 to −23 % |
| 50 % | 4.32–4.41 | −35 % |

The present filter costs .54 ms and replaces FXAA (.23 ms). It has no motion vectors, so the picture is softer (PSNR 26–27 dB against full size).

- **DLSS** works with Direct3D 11 on RTX cards. NVIDIA gives .6–1.45 ms at 1080p on an RTX 3060, depending on the model [9] (*vendor*). At 1080p on this card that can take most of the gain. It pays more at 1440p and 4K.
- **FSR 2** has a Direct3D 11 version and runs on all cards.
- **Needed first:** motion vectors for the camera, animation, wind and impostors. This is most of the work.
- **Quality:** thin leaves are the hardest case for every upscaler.

### Smaller items

| Item | Gain | Note |
| --- | --- | --- |
| Cheaper lighting for small impostors | *Ceiling* about −1.2 ms at 60 m, −.2 ms at eye height. *Estimate*: a third of it | Try after item 2. The look can change |
| R11G11B10F color at 1440p and above | −1.2 ms at 4K (*measured, but in a disturbed run; repeat it*) | No alpha channel: check what uses it first |
| Coarser plant meshes (`detail` 1.5) | −.54 ms (−8 %) | A quality setting, not a free gain. PSNR 34–36 dB |
| Vulkan as the default | about −2 % in Forest | Too little to accept new driver risks |
| Find why Direct3D 12 is 20 % slower | 0 for the default | Until then, do not recommend it to players |

## 6. Order of work

```
1 prepass without AO ──► 2B trim, 2C rejection ──► 2A conservative depth ──► 2D near to far
3 keep batch memory ──► 3 parallel loop ──► persistent instances ──► (GPU-driven objects)
4 far shadow: any time after 2
5 motion vectors ──► upscaler
```

Item 1 comes first because 2A, 2C and 2D need the prepass. Without item 1, players with AO off get almost nothing from item 2.

Combined results, *measured* at 1080p:

| Scene | Now | After | |
| --- | ---: | ---: | --- |
| Forest on Low, items 1 + 2 | 121 FPS | 190 FPS | Render thread, frame time |
| Canopy, items 2 + 4 | 6.09 ms | 4.96 ms | GPU time, −18.9 % |

## 7. Rejected

| Technique | Why |
| --- | --- |
| GPU occlusion culling (two-phase HZB) | I gave the renderer a perfect answer about hidden plants. 0–496 of the 1,100–2,900 plants in view were hidden, and no near mesh. Gain: about 0 in Forest, −3 % in Canopy at no cost. A real test costs time. Look again for towns and indoor levels |
| Face culling | −.3 to −.4 ms, but 12–22 % of pixels change visibly: leaves and trunks have holes in both directions. Only possible per mesh, for closed meshes |
| Position-only vertex stream | −.04 ms, within noise |
| Near-to-far order alone | 0. Useful only with 2A |
| Shader compiler `-O3` | 7 % **slower** here. AMD and Intel not tested |
| Exact surface from the known depth for impostors | No more gain than 2C, and a worse picture |
| Vertex cache order, coarser meshes at 2 px, skins with indices | Rejected with measurements in [the triangle study](../Triangle-rendering/README.md) |
| Mesh shaders | Need Vulkan or Direct3D 12; bgfx has no API for them. Another team got +21 % on an RTX 3050 laptop with tessellation [3]. Here the geometry in view is about 1.4 ms of 6.4, so 20–30 % of it is .3–.4 ms (*estimate*) for a new graphics layer |
| Visibility buffer | Helps when triangles are near 1 pixel: 10.3 → 4.3 ms in Hable's test, but slower than forward with large triangles [1]. Our depth prepass already gives a part of this gain. All material types would need a second path |
| Virtual geometry as in Nanite | Its authors say that leaves and grass do not simplify well this way [2]. That is our content |
| Software rasterizer | Same reason, and it needs 64-bit atomics that Direct3D 11 does not have |
| Variable rate shading | Direct3D 12 and Vulkan only, and bgfx sets it for a whole view. Microsoft reports up to 14 % for the Gears games [6] |
| Another graphics library (NVRHI, Diligent) | Months of work and no FPS by itself. Look again when a game needs mesh shaders or ray tracing |
| Frame generation | Does not make the game respond faster, and DLSS frame generation does not run on RTX 30 cards |

### When a larger change is right

Move to GPU-driven objects when a real game has more than about 10,000 separate objects in view and item 3 is not enough. Move to a visibility buffer when triangle counts grow about ten times. Both limits are my judgement, not measurements.

## 8. Reliability

**Method.** Variants take turns in blocks of 10–12 frames in the same process, with a GPU fence after each frame. Results are medians of paired differences. A control that repeats the original gave 0.0 % in the later runs and up to ±.12 ms in the first ones.

**Problems in the data:**

- Another benchmark used the card in some early runs. The first 30 m, 60 m, 110 m and 4K runs, and one run at line 132 of `results.txt`, have high p95 values. I repeated the important ones. The 4K base was 26.7 ms when disturbed and 19.5–20.5 ms when clean.
- In the first runs of drawn size (line 150), switching the size each few frames disturbed the history. Use the separate runs in section 5.
- In the run at line 252, a new patch was not applied. That run measured older code.
- Clock speeds were not fixed: 1890–2040 MHz in Forest, 1755 MHz in light scenes.
- The Triangle-rendering study gave 57 FPS at 4K; this one gives 49. The scene and camera were not the same.

**Not confirmed:**

- Other cards. All numbers are from one NVIDIA card. AMD, Intel and integrated graphics can differ, mostly for item 2A.
- Item 2 on Vulkan, OpenGL and Direct3D 12, and as a video: I compared still pictures.
- FPS of full games with scripts and physics. Earlier work found at most .16 ms for a simulation step.
- Levels with many lamps, indoor levels, and Highland, Slipline, Emberline, Firstlight and Flux Run.
- Memory traffic, because no vendor profiler was used.
- The DLSS times: I read them from a table whose rows were hard to match to models.
- The parallel loop in item 3, and the real cost of an upscaler in AQUA.
- Sources marked † were read as a summary or in part, not in full. The claim about each one is limited to what I could see.

### Repeat the measurements

1. Build the engine in `build/engine`.
2. Copy `Probes` to `build/polygon-lab`, and `Runtime/shaders` to `build/polygon-lab/shaders`.
3. In `build/polygon-lab`, change the shader files to Unix line endings (`sed -i 's/\r$//' shaders/*.s[ch]`), then run `patch -l -p0 < shaders.diff`. Compile the changed shaders with `sc.sh`, then run `ge.py`.
4. Run `python patch.py`, then `build.cmd`.
5. Run `bash run.sh forest foot 1920x1080 16 base ge,trim,imp=1,seq,near`.

For the FPS baseline, set `THREAD=1 FRAMES=500` and use one round with `base` only.

The paths in the probes belong to this computer.

## 9. Sources

1. J. Hable, *Visibility Buffer Rendering with Material Graphs*. http://filmicworlds.com/blog/visibility-buffer-rendering-with-material-graphs/ †
2. B. Karis, *Nanite: A Deep Dive*, SIGGRAPH 2021. https://advances.realtimerendering.com/s2021/Karis_Nanite_SIGGRAPH_Advances_2021_final.pdf
3. J. Unterguggenberger, *Mesh shaders for tessellation*. https://johannesugb.github.io/gpu-programming/mesh-shaders-for-tessellation †
4. U. Haar, S. Aaltonen, *GPU-Driven Rendering Pipelines*, SIGGRAPH 2015. https://advances.realtimerendering.com/s2015/aaltonenhaar_siggraph2015_combined_final_footer_220dpi.pdf. Culling of parts of meshes removed 20–40 % of triangles in the view and 30–80 % in shadows, but less than 10 % of geometry time in the view.
5. M. Acton, *CSM Scrolling*, SIGGRAPH 2012. https://advances.realtimerendering.com/s2012/insomniac/Acton-CSM_Scrolling(Siggraph2012).pdf
6. Microsoft, *Gears and VRS Tier 2*. https://devblogs.microsoft.com/directx/gears-vrs-tier2/
7. M. Pettineo, *To Early-Z, or Not To Early-Z*: why depth written by a shader stops early rejection. https://therealmjp.github.io/posts/to-earlyz-or-not-to-earlyz †
8. J. McLaren, *Adventures with Deferred Texturing in Horizon Forbidden West*: visibility for leaves. https://d3d3g8mu99pzk9.cloudfront.net/JamesMcLaren/AdventuresWithDeferred_McLaren_James.pptx
9. NVIDIA, *DLSS Programming Guide*, version 310.6 (*vendor*). Part of https://github.com/NVIDIA/DLSS †
10. C. Burns, W. Hunt, *The Visibility Buffer*, JCGT 2013. https://jcgt.org/published/0002/02/04/paper.pdf
11. A. Kapoulkine, *Meshlet size tradeoffs* and *Triangle backface culling*. https://zeux.io/2023/01/16/meshlet-size-tradeoffs/ and https://zeux.io/2023/04/28/triangle-backface-culling/ †
12. AMD, *RDNA Performance Guide* (*vendor*). https://gpuopen.com/learn/rdna-performance-guide/ †
13. bgfx, source code of the main branch. https://github.com/bkaradzic/bgfx
14. B. Wronski, *Precision of small float formats*. https://bartwronski.com/2017/04/02/small-float-formats-r11g11b10f-precision/ †
15. J. Dybisz, *Shadows Optimizations in Cyberpunk 2077*, SIGGRAPH 2021 Talks. https://history.siggraph.org/wp-content/uploads/2022/06/2021-Talks-Dybisz_Shadows-Optimizations-in-Cyberpunk-2077.pdf

Earlier measurements in this project: [Triangle-rendering](../Triangle-rendering/README.md), [Performance-start](../Performance-start/README.md), [Distance-detail](../Distance-detail.md).
