# Efficient NPC navigation and behaviour in AAA open worlds
### Research report 8 · How open-world games move thousands of NPCs cheaply, what is known about GTA VI, and what AQUA should build · January 2027

**Sources.** Studio talks (Hitman: Absolution crowds, Assassin's Creed Unity's AI recycling, Marvel's Spider-Man postmortem, F.E.A.R., Halo 2), *Game AI Pro* chapters (free online), research papers (HPA*, ORCA), open-source libraries (Recast & Detour, RVO2), and a Take-Two patent. I also read AQUA's `navigation.hpp`, `navigation.cpp` and `brain.hpp` and the crowd measurements in `Docs/Performance-start`.

**What's known about GTA VI.**
- **Rockstar has published no technical description** of GTA VI's NPC AI.
- **There is a patent:** Take-Two holds **US 11684855 B2, *System and method for virtual navigation in a gaming environment***, filed April 2019 and granted June 2023. Its summary describes pathfinding using **a coarse graph of nodes representing the virtual world**.
- Outlets have linked this and other Rockstar-credited patents to GTA VI. **A patent isn't proof that a technique shipped,** and Rockstar hasn't confirmed it.
- This report treats GTA VI as *consistent with* the industry patterns below, not as a documented case. Any article that lists GTA VI's NPC counts or internals is speculating.

---

## Summary: how open worlds make NPCs cheap
1. **Not every NPC is a full AI.** Games use **AI level of detail.** Assassin's Creed Unity (GDC 2015) kept a limit of **40 "real" AIs and 120 high-detail models** while showing **10,000 crowd NPCs on screen**, by recycling: cheap "bulk" members are promoted to full AIs when the player gets close, and demoted again. Hitman: Absolution's dense crowds are another documented example (GDC Europe 2012).
2. **Navigation is hierarchical.** A coarse graph plans the long way (roads, districts, a node graph like the patent describes, HPA*), and a fine navmesh does the last metres. Nobody runs A* over a whole city at fine resolution.
3. **Crowds steer locally, not with full pathfinding.** Flow fields (Supreme Commander 2, *Game AI Pro*), velocity obstacles (ORCA/RVO2) and context steering avoid each other cheaply. Only the agents that need a new route call the pathfinder.
4. **Traffic and pedestrians follow authored lanes.** Road and sidewalk networks, crossings and "vignettes" (little scenes) placed with tools (Spider-Man used Houdini for traffic, vignettes and crimes). The NPC follows a lane, and only leaves it when something happens.
5. **Behaviour is decided rarely and executed cheaply.** Behaviour trees (Halo 2), planning (F.E.A.R.'s three states and a plan), utility scores or smart objects decide *what* to do a few times a second at most. Moving and animating is what runs every frame.
6. **Everything is budgeted and sliced.** Path requests go into a queue solved within a time budget. Senses are checked in rotation. Far NPCs update every few frames or only advance a schedule.

**For AQUA.** You have navigation (a Recast-style walk map searched cell by cell, with links, jumps and climbs), brains (decision trees), senses, avoidance and cost zones. What's missing for efficiency is:
- AI level of detail
- a path request queue with a budget
- a coarse graph above the cell map for large levels
- lanes for ambient pedestrians

I wrote and tested a small, standalone **prototype of AI LOD plus a time-sliced path queue** (`ai-budget-prototype/`). In its test, 1,000 NPCs cost about 92 updates per step instead of 1,000, flat from step to step.

---

# Part I: How it's done

## 1. AI level of detail
| Tier | What runs | Typical rate | Where |
|---|---|---|---|
| **Full** | senses, decisions, pathfinding, avoidance, full animation, physics | every frame or step | near the player, in combat, scripted |
| **Reduced** | decisions less often, simple steering, animation at a lower rate | every few steps | visible, mid range |
| **Ambient / bulk** | follows a lane or schedule, position only, cheap mesh or impostor | rarely | far, or part of a crowd |
| **Dormant** | only a schedule time advances, no object exists | — | outside the simulation radius |

- **Assassin's Creed Unity** (François Cournoyer, *Massive Crowd on Assassin's Creed Unity: AI Recycling*, GDC 2015): a pool of full NPCs, thousands of cheap "bulk" members, and AI LOD decided by distance. Full AIs are **recycled**: when one leaves the player's area, it's reused for an NPC that enters it. The result was 10,000 NPCs on screen with 40 real AIs.
- **Hitman: Absolution** (Kasper Fauerby, *Crowds in Hitman: Absolution*, GDC Europe 2012): very dense crowds that the player can interact with and influence. The slides note the approach greatly simplified the AI code itself, but took a lot of work to implement and optimise.
- **Rules that make it work:**
  - **Promotion must be invisible:** same position, same animation phase, same identity.
  - **Cap the Full tier** (nearest wins), so a crowded street can't blow the budget.
  - **Spread each tier's updates evenly across steps** (the id modulo the period), so cost doesn't spike every Nth frame.

## 2. Hierarchical navigation
- **The fine level: navmesh.** **Recast & Detour** (Mikko Mononen, **zlib licence**) is the industry-standard open-source toolset. Recast voxelises level geometry into a walkable navmesh. Detour does pathfinding on its polygons, plus tiled meshes (for streaming) and a crowd module. Polygons cover big open areas with few nodes, so searches are much smaller than on a grid.
- **The coarse level:**
  - **HPA*** (Botea, Müller, Schaeffer, 2004) splits a grid into clusters, precomputes paths between cluster entrances, plans at the cluster level first, and refines only the part being walked.
  - Open worlds use **road graphs and district graphs** the same way. The Take-Two patent's summary (pathfinding on a coarse graph of nodes that represents the world) is consistent with this pattern.
- **Streaming:** navmesh tiles load with world cells (report 3), and off-mesh links connect tiles.

## 3. Crowds and local avoidance
- **Flow fields** (Elijah Emerson, *Crowd Pathfinding and Steering Using Flow Field Tiles*, *Game AI Pro*, Supreme Commander 2): one field per goal, computed once, lets any number of agents follow it. Tiles keep it local. Ideal for many agents going to the same place.
- **ORCA / RVO2** (van den Berg et al., UNC; the **RVO2 library** is open source): each agent picks a collision-free velocity assuming others do their share. Smooth, reciprocal avoidance in dense crowds.
- **Context steering** (Andrew Fray, *Game AI Pro 2*, chapter 18): each behaviour writes interest and danger into a small ring of directions, and the agent picks the best free direction. Simple, stable and cheap. A good fit for third-person NPCs.

## 4. Lanes, schedules and vignettes
- **Ambient life follows authored data, not free pathfinding:** sidewalk and road lanes, crossings, spawn points, benches and doors as "smart objects" with their own animations, daily schedules (home, work, bar).
- **Marvel's Spider-Man** (GDC 2019 technical postmortem; David Santiago's Houdini talk) describes pedestrians, traffic, street vignettes and random crimes as a system that grew into an interactive part of the city, authored with Houdini tools.
- **The trick:** an NPC on a lane needs no path search, only "next lane segment". Pathfinding is reserved for when something breaks the routine (a threat, a player interaction).

## 5. Decision making
| Method | Famous use | Cost profile |
|---|---|---|
| **Behaviour tree** | Halo 2 (Damian Isla, GDC 2005) | Cheap to evaluate. Designers can author them |
| **Goal-oriented planning (GOAP)** | F.E.A.R. (Jeff Orkin, *Three States and a Plan*, GDC 2006): an FSM with three states, and A* planning over actions | More expensive per decision, so plan rarely. Emergent-looking behaviour |
| **Utility scoring** | common in open worlds | Score options, pick the best. Cheap, tunable |
| **Smart objects** | The Sims and ambient NPCs everywhere | Behaviour lives in the world object, and the NPC just uses it |

**The common efficiency rule:** decide at a few hertz, or on events (saw the player, heard a shot), never every frame. Movement and animation carry the behaviour in between.

## 6. Budgets and slicing
- **Path requests** go to a **queue** solved within a time budget per frame, highest priority first (combat before ambient). The agent keeps its old route or waits, and a delay of a few frames is invisible.
- **Senses** (sight raycasts) are checked in rotation, a few agents per frame. Sight to the player is checked more often than sight to other NPCs.
- **Animation** updates at lower rates far away (see report 7 on attention).

---

# Part II: AQUA today
From `Runtime/include/engine/navigation.hpp`, `src/navigation.cpp`, `include/engine/brain.hpp` and `Docs/Performance-start`:

| Area | AQUA | Comment |
|---|---|---|
| Walkable area | `WalkMap`: **Recast's method** (solid spans, headroom, distance to walls), own code, **searches square cells directly, without polygons** (0.25 m cells by default) | Accurate. Search cost grows with the *area* of the level, and a 100 × 100 m area is 160,000 cells |
| Routes | `WalkMap::route` with links, jumps and climbs (`Route::Way`), cost zones (mud, water, roads), `reached()` for whole-map reachability in one search | Rich. No hierarchy, no request queue |
| Special moves | `Leaps` component: gaps, ledges, drops, with clips | Good base for traversal NPCs |
| Avoidance | `Agent` with `avoid`: steering around others, waiting behind those at the goal | Exists |
| Decisions | `Brain`: trees in `.brain` files with tasks (attack, patrol, take cover and more). `Senses` fill `Minds` | A behaviour tree, authored in Studio |
| Measured cost | 200 fighters with Senses and Brain: **4.4 ms per step**. 400: 15 ms. The first cause found was `position()` rebuilding matrices; reading positions once made a trial flock about 14× faster, and a grid 1.5× more | Crowds of 100+ need the fixes in that report and AI LOD |

---

# Part III: What to build, in order
Each step keeps the engine building and adds a test. The milestone needs little of this; it matters for populated areas.

1. **The fixes AQUA's own report already found:**
   - Share positions once per step instead of calling `position()` per query.
   - Make sight checks cheaper.
   - Even out time slices.
   - Then add a spatial grid for neighbour queries.

   **Test:** the 200-fighter case from `Docs/Performance-start` drops well below 4.4 ms.
2. **AI level of detail** (the prototype's `Scheduler`):
   - Full, Reduced, Ambient and Dormant tiers by distance, visibility and engagement, with a Full cap and updates spread evenly.
   - `Brain`, `Senses` and `Agent` run only for agents the scheduler returns.
   - Animation and skinning for Ambient agents at a lower rate, or as impostors far away.

   **Test:** 1,000 NPCs in a test level, with step time and its spread recorded. No visible pop when an NPC changes tier, checked in a recorded video.
3. **A path request queue** (the prototype's `PathQueue`):
   - `Agent` and `Brain` call it instead of `WalkMap::route`.
   - One pending request per agent (a new goal replaces the old), priority by tier, a budget per step.

   **Test:** many agents re-routing at once (an explosion, a door closing) never exceed the budget, and all get routes within a few steps.
4. **A coarse graph above `WalkMap`** (HPA* style):
   - Cluster the cells (for example 16 × 16), find entrances on cluster borders, precompute costs between entrances within a cluster, and plan on that graph first.
   - Refine inside the current and next cluster only.
   - Or switch to **Recast & Detour** (zlib, fits AQUA's licence rule), which gives polygons, tiles, streaming and a crowd module.

   **Test:** route time on a large level falls by an order of magnitude with the same routes, within a tolerance.
5. **Navigation tiles streamed with regions** (report 3): each region carries its walk map part, and links join neighbours.
6. **Lanes and smart objects for ambient life.** A Studio tool to draw sidewalk and road lanes and to place benches and doors with their animations. Ambient NPCs follow lanes with no path search, and switch to the navmesh only when their routine breaks.
7. **Context steering for NPC movement** (Fray): replace or complement the current `steer` with interest and danger rings. It handles walls, other agents and goals in one stable step.
8. **Decisions on events and at a low rate.** Make `Brain` evaluation event-driven (new sense, task finished, damage) with a maximum rate per tier, instead of every step.

**Licences:** Recast & Detour is zlib, RVO2 is open source (check its current licence file before use), and HPA*, flow fields and context steering are published techniques you can implement from the papers.

---

## Prototype included
`ai-budget-prototype/ai_budget.hpp` and `test.cpp` (standalone C++20, compiled and run here, all tests pass):
- **`Scheduler`:** assigns tiers, caps Full at 40 (as in Assassin's Creed Unity's numbers), and spreads updates so cost per step is flat. In the test, 1,000 agents need 91–93 updates per step instead of 1,000.
- **`PathQueue`:** one request per agent, priority order, time budget, always at least one solved per step. In the test, with 200 µs per route and a 1 ms budget, 4 were solved in the first step, the top-priority request first.

---

## References
- Take-Two Interactive, **US 11684855 B2**, *System and method for virtual navigation in a gaming environment* (filed 2019, granted 2023). https://patents.google.com/patent/US11684855B2/en, summary at https://capedge.com/company/946581/patents/11684855
- François Cournoyer (Ubisoft), *Massive Crowd on Assassin's Creed Unity: AI Recycling*, GDC 2015. https://www.gdcvault.com/play/1022411/Massive-Crowd-on-Assassin-s
- Kasper Fauerby (IO Interactive), *Crowds in Hitman: Absolution*, GDC Europe 2012. https://media.gdcvault.com/gdceurope2012/Presentations/Programming/Kasper_Fauerby_Programming_CrowdsInHitman.pdf
- Insomniac Games, *Marvel's Spider-Man: A Technical Postmortem*, GDC 2019. https://www.gdcvault.com/play/1026496/-Marvel-s-Spider-Man. David Santiago, *Marvel's Spider-Man, meet Houdini*, GDC 2019. https://www.youtube.com/watch?v=D0ERCi9mMZg
- Recast & Detour (Mikko Mononen and contributors, zlib). https://github.com/recastnavigation/recastnavigation
- A. Botea, M. Müller, J. Schaeffer, *Near Optimal Hierarchical Path-Finding* (HPA*), 2004. http://webdocs.cs.ualberta.ca/~mmueller/ps/2004/hpastar.pdf
- Elijah Emerson, *Crowd Pathfinding and Steering Using Flow Field Tiles*, Game AI Pro, ch. 23. http://www.gameaipro.com/GameAIPro/GameAIPro_Chapter23_Crowd_Pathfinding_and_Steering_Using_Flow_Field_Tiles.pdf
- J. van den Berg et al., ORCA and the RVO2 library (UNC). https://gamma.cs.unc.edu/RVO2/ · https://github.com/snape/RVO2
- Andrew Fray, *Context Steering: Behavior-Driven Steering at the Macro Scale*, Game AI Pro 2, ch. 18. https://www.gameaipro.com/GameAIPro2/GameAIPro2_Chapter18_Context_Steering_Behavior-Driven_Steering_at_the_Macro_Scale.pdf
- Jeff Orkin, *Three States and a Plan: The A.I. of F.E.A.R.*, GDC 2006. https://www.gamedevs.org/uploads/three-states-plan-ai-of-fear.pdf
- Damian Isla, *Handling Complexity in the Halo 2 AI*, GDC 2005. https://www.gamedeveloper.com/programming/gdc-2005-proceeding-handling-complexity-in-the-i-halo-2-i-ai
- AQUA: `Runtime/include/engine/navigation.hpp`, `Runtime/src/navigation.cpp`, `Runtime/include/engine/brain.hpp`, `Docs/Performance-start/README.md`.
