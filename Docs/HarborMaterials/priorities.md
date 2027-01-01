# How the 13 documents affected this pass

The immediate target is Saint-Barthélemy at native resolution. The source documents describe possible changes across different projects. Their proposed platform decisions, sample code, story events and future milestones do not authorize a platform removal or changes to the game narrative.

| Document | Decision for this build |
|---|---|
| AQUA-Frame-Optimization (1).md | Start with a repeatable camera and time individual passes. Added CPU submission and p99 output to the benchmark. The harbor pass did not scale with pixel count on D3D11, so resolution scaling would have been a poor first experiment. |
| AQUA-Engine-GPU-Architectures.md | Move repeated binding work out of the draw loop. Keep the existing renderer and resource ownership. No new graphics abstraction was needed to measure this. |
| AQUA-Beautiful-Worlds-Performance.md | Keep the skyline, surface detail and art direction. Skip small rigid parts only when the existing occlusion grid can reject them. Verify counts as well as images. |
| AQUA-D3D12-Optimization.md | Implemented the pipeline disk cache in the existing bgfx callback with bounded slots and corruption checks. Kept other backends selectable. Changing the SDK or presentation queue would confound this comparison. |
| AQUA-Streaming-Without-Hitches.md | Treat area entry and steady-state rendering separately. Exclude loading from the harbor numbers. A sector-crossing test is needed before setting upload budgets or changing physics registration. |
| AQUA-Popular-Games-Graphics.md | Reflection probes and grading change the rendered image. Preserve the current lighting and materials for the comparison. |
| AQUA-Fake-Realism.md | Protect contact, grounding and silhouettes. No new camera, audio or visibility tricks to conceal changes. |
| AQUA-Interior-Mapping.md | Window interiors are an additional material cost. They need a facade-specific budget and close-up comparison before enabling them on the harbor. |
| AQUA-NPC-Navigation-AI.md | Crowd scheduling and path request limits address simulation. The renderer test has no active AI. Use a populated walking route to evaluate them. |
| AQUA-Scripting-Languages.md | Keep C++ and the existing gameplay layer. Another scripting language would not remove material submissions. |
| AQUA-Emotional-Storytelling.md | Dialogue resumption and camera transitions require live gameplay tests outside this fixed simulation. |
| Gustavia-Baseline-Story.md | The warehouse and waterfront scenes suggest future camera routes. Story beats are design inputs and were not inserted into the game. |
| Gustavia-World-Bible.md | Named characters, jobs and district transitions are useful for a later streaming and NPC stress test. No content or quest changes in this renderer pass. |

The most useful next comparison is the same route with only the handle cache enabled, and then only small-object rejection. That isolates the two contributions. The current A/B measures their combined cost.
