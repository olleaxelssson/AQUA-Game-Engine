# Interior mapping: rooms behind every window
### Research report 9 · The "fake rooms" effect in Marvel's Spider-Man: what it's called, how it works, how to build it in AQUA, and what it costs

**It's called _interior mapping_.** Joost van Dongen invented the technique in 2007 during his thesis research and published it at CGI 2008. It's also called **fake interiors**, **parallax interiors** or **interior cubemaps**; Unreal ships a material function called `InteriorCubemap`.

Insomniac hasn't published how Spider-Man's windows are made. Van Dongen himself wrote in 2018 that, from the footage, they are "very likely" interior mapping. The evidence: the rooms have correct perspective and real depth, yet you see a *different* room when you look at the same window from another corner of the building, and sometimes a wall that reaches past the building's corner. Only a shader trick behaves like that.

**Deliverables** (in `interior-mapping/`):
- `interior.hpp` and `test.cpp`: a C++ reference of the shader math, **compiled and tested here** (all tests pass). It also renders the preview image below.
- `interior.hlsli`: the HLSL version for D3D12.
- `fs_interior.sc`: the bgfx version for AQUA today.

**Both shaders are line-by-line ports of the tested C++, but I couldn't compile them here:** there's no DXC or shaderc in this sandbox.

![Preview rendered by the C++ reference](interior-mapping/facade.png)

*Preview from the tested C++ reference: a facade of 8 × 5 rooms seen from the street, below and to the left. Each window shows a box room in perspective: ceilings, right-hand walls, back walls and floors depending on the angle. Dark rooms have their lights off. The thin lines are a test pattern in atlas space that shows the projection. A real atlas would hold painted or rendered rooms.*

---

## Summary
- **What it does:** each window is a flat quad. Its pixel shader shoots the view ray into an **imaginary box room** behind the glass, finds which wall, floor or ceiling the ray hits, and colours the pixel from a texture. **No interior geometry, no extra draws, no extra triangles.**
- **Variants:**
  1. **Procedural planes** (van Dongen 2008): separate textures for walls, floor and ceiling.
  2. **Cubemap per room type** (Unreal's `InteriorCubemap`).
  3. **Pre-projected 2D atlas** (Andrew Willmott's *SimCity* approach, as described by Andrew Gotow): each room is a single perspective picture in an atlas tile. It's the cheapest to sample, easy for artists to author, and "only slightly worse than full cubemaps".
- **Recommendation for AQUA:** the **atlas** variant, with random room choice per window, random lights on and off, optional curtains, and a distance fade.
- **Cost:** about the price of one extra ordinary material on the window pixels: a few dozen ALU operations and one texture sample per pixel. **That's an estimate; measure it** with the plan in §6. Memory: one atlas, about 5 MB (2048² BC7 with mips) for 16 room types. The geometry alternative would cost thousands of draws and millions of triangles for a city block.

---

## 1. How it works
The window's surface is at depth 0. Behind it, rooms repeat on a grid along the facade, each a box of *width × storey height × depth*.

1. **Facade position → room.** Divide the facade position (in metres) by the room size. The integer part is the **room index**, and the fractional part is where the pixel is inside that room's front opening.
2. **View ray in tangent space.** Take the direction from the camera to the pixel, expressed in the facade's own frame (x along the facade, y up, z out of the building), and scale it by the room size and depth. The room is now a unit box: [0,1] × [0,1] × [−1,0].
3. **Ray against box.** For each axis, the ray can only reach one of the two planes (the one it's moving towards). Compute the distance to each of those three planes and take the smallest. That plane is the face you see, and the hit point is where you see it.
4. **Sample.**
   - **Planes:** use the hit point's other two coordinates as the texture coordinates of that face.
   - **Cubemap:** use the direction from the room centre to the hit point.
   - **Pre-projected atlas:** project the hit point back onto a picture taken from the window's centre axis. A point *(x, y, z)* lands at `0.5 + (xy − 0.5) · c / (c − z)`, where *c* is the distance of the camera the tile was authored with.
5. **Variation:** hash the room index to pick an atlas tile, decide lights on or off, and add curtains or blinds.

The C++ reference (`interior.hpp`) does exactly these steps, and `test.cpp` checks them:
- straight in → back wall, centre of the tile
- steep sideways → side wall
- steep down → floor
- the next room over → the same local position with the room index + 1
- the front-edge projection → the expected tile edge

## 2. The three variants compared
| Variant | Texture cost per pixel | Memory per room type | Authoring | Quality |
|---|---|---|---|---|
| Procedural planes (van Dongen) | 1 sample (from one of 3–5 textures, chosen by face) | 3–5 textures | Texture walls, floor and ceiling separately | Correct perspective. Rooms look alike without extra layers |
| Cubemap (Unreal `InteriorCubemap`) | 1 cube sample | 6 faces | Render or paint a cube per room | Full rooms with furniture painted in. Cubemaps cost more memory |
| **Pre-projected atlas** (SimCity / Gotow) | **1 sample** | **1 tile** in a shared atlas | **One perspective render per room** | Slightly worse than cubemaps at grazing angles. Many room types in one texture |

**Extra layers studios add:**
- a **curtain or blind layer** at the glass (alpha texture)
- a **furniture card** at mid-depth: a second ray-plane test, one more sample
- **glass reflection** blended by the Fresnel term (from reflection probes, report 4)
- **dirt on glass**
- **night emissive** by lit rooms

## 3. Building it in AQUA
**Shaders.**
- `interior.hlsli` (for the D3D12 plan) and `fs_interior.sc` (bgfx now) contain the function.
- The vertex shader must output the facade position in metres (the mesh's UVs, authored so that 1 unit is 1 m, or the world position projected onto the tangent frame) and the view vector in tangent space. AQUA already computes MikkTSpace tangents (`computeTangents` in `assets.cpp`), so the tangent frame is available.

**Material option.** Add an "Interior" block to `Material`:
- atlas texture
- room size
- depth
- projection (*f*)
- tiles per row
- seed
- lit share
- fade distances

Add one more program to the `lighting.cpp` program table (`program(root, "interior", ...)`): one extra PSO per variant on D3D12 (report 2, §3). Windows are a separate material slot on building meshes, so only window pixels pay for it.

**Mip selection at room borders (important).** `frac()` makes the texture coordinate jump at every room border. The GPU then computes a huge derivative there and samples the smallest mip, which draws a visible line around each window. **Fix:** sample with explicit gradients taken from the *continuous* facade position (`SampleGrad` / `texture2DGrad` with `ddx(cell)`, as both shaders do).

**Distance fade.** Beyond a set distance, blend to the atlas's average colour. Parallax at a few pixels per window only shimmers. This also removes the TAA flicker that fine interiors cause far away.

**Night.** Rooms with lights on write emissive. The hash decides which, and changes slowly over time (for example by the in-game hour, using AQUA's time of day) so the city "lives".

**Baking the atlas in AQUA.**
- AQUA can already render a camera into a texture (monitors and mirrors).
- A Studio tool can bake each tile:
  1. Build a room as a small level (box, furniture, lights).
  2. Place a camera on the window's centre axis at distance *c* = 1/*f* room-depths in front of the window, with a field of view so that the window exactly fills the frame.
  3. Render it into one tile.
- Sixteen rooms give a 4 × 4 atlas.

**Motion vectors and TAA.** The interior is a surface effect on the window quad, so the velocity is the quad's. The parallax inside moves slightly differently from the surface, which can cause mild ghosting on fast camera moves. It's usually not visible at street distances. If it is, mark window pixels as *reactive* for the upscaler (report 1, step 12).

## 4. Performance
**Per window pixel** (estimate from the shader: count the operations, then measure):

| Work | Approximate amount |
|---|---|
| Room index and local position | 2 divides (or multiplies by precomputed reciprocals), floor, frac |
| Ray scale | 3 divides or multiplies |
| Ray against box | 3 selects, up to 3 divides, 2 min |
| Projection | 1 divide, 2 multiply-adds |
| Hash and tile | about 6 integer ops |
| Texture | **1 `SampleGrad`** (2 with curtains, 3 with a furniture card) |
| Total | **a few dozen ALU ops + 1–3 samples**, on the order of a simple PBR material, and the interior is unlit (its lighting is baked into the atlas) |

**Rough size of the cost at 1440p (estimate, not measured).**
- If windows cover 20 % of a street view, that's about 740,000 pixels.
- At about 40 ALU ops each, that's about 30 million operations.
- A mid-range GPU like the RTX 3050 in your earlier reports has around 9 TFLOPS peak.
- **The ALU part is therefore well under a tenth of a millisecond.** The texture sample and its memory traffic usually dominate. Because the atlas is shared and small, it stays in cache well.
- **Expect tens to low hundreds of microseconds for a typical street view,** and verify with the plan in §6.

**Compared with the alternatives:**

| Approach | GPU | CPU and draws | Memory | Verdict |
|---|---|---|---|---|
| Flat window texture | cheapest (1 sample) | 0 extra | tiny | looks painted on |
| **Interior mapping (atlas)** | + tens of ALU ops per window pixel | **0 extra draws** | one atlas (~5 MB) | **the standard choice** |
| Real interiors (modelled rooms) | full shading, overdraw, **shadow casting** | **hundreds to thousands of draws per block** | meshes, textures, streaming | only for rooms the player can enter |

**Where it can go wrong:**
- **Large windows very close to the camera:** many pixels, but it's still cheaper than real geometry.
- **Cubemap variant with many room types:** memory grows 6× per type.
- **Shimmer in the distance:** fix with the distance fade, which also saves the work.

## 5. Tests
| Test | Pass when |
|---|---|
| `test.cpp` (the C++ reference) | All checks pass. Already done here |
| Shader matches the reference | A test scene renders a facade from three fixed cameras. Compare against the reference image, within a tolerance |
| No seams at room borders | A close-up at a grazing angle shows no line at window borders (checks the `SampleGrad` fix) |
| Variation | Adjacent windows use different tiles. The same window shows the same room from every angle |
| Distance fade | No flicker beyond the fade distance in a slow camera pan (TAA on) |

## 6. Measuring the cost in AQUA
1. Build a street test level: two facades, about 400 windows, camera at street level.
2. **A/B on the same route** (report 1, step 3):
   - **A:** windows with a flat texture.
   - **B:** windows with interior mapping.
   - Record GPU time per view with the frame-stats recorder and the bgfx view stats.
3. **Pass:** B − A under **0.1 ms at 1440p** on the RTX 3050, no new hitches (one extra PSO, built during warm-up), and no change in draw count.

---

## References
- Joost van Dongen, *Interior Mapping: A new technique for rendering realistic buildings*, CGI 2008. https://www.proun-game.com/Oogst3D/CODING/InteriorMapping/InteriorMapping.pdf
- Joost van Dongen, *Interior Mapping: rendering real rooms without geometry* (on Spider-Man, 2018). http://joostdevblog.blogspot.com/2018/09/interior-mapping-real-rooms-without.html. Also on Game Developer: https://www.gamedeveloper.com/programming/interior-mapping-rendering-real-rooms-without-geometry
- Andrew Gotow, *Interior Mapping – Part 2* (pre-projected atlas, after Andrew Willmott's *From AAA to Indie: Graphics R&D*). https://andrewgotow.com/2018/09/09/interior-mapping-part-2/
- Alan Zucconi, *Shader Showcase Saturday #9: Interior Mapping*. https://www.alanzucconi.com/2018/09/10/shader-showcase-9/
- Unreal Engine `InteriorCubemap` material function, as described in: http://antondoe.blogspot.com/2018/07/build-fake-interior-shader-for-cheap.html
- Polycount discussion of Spider-Man's windows. https://polycount.com/discussion/204601/interior-mapping-in-spider-man-ps4
