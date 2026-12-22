# AQUA development prompt

Continue developing AQUA Engine on main. Call the editor AQUA in user-facing text and autocomplete suggestions. Keep existing technical paths. Inspect the working tree and preserve unrelated changes. Read the project guide, roadmap and current implementation. Extend the shared scene and component systems used by AQUA and Player. Check existing work before adding a new system.

Complete these milestones in order.

1. Reusable physics materials. Share friction and restitution between colliders. Preserve the current values for old scenes. Test a ramp and a bouncing ball.
2. Screen-space LOD groups. Add editable thresholds, hysteresis, mesh and impostor choices and a preview. Keep existing distance settings compatible. Check large and small objects at different fields of view. Compare frame times, FPS, draw calls and triangles along the same 10,000-tree forest path.
3. Particles. Add emission, lifetime, color, size, velocity, gravity, looping and a particle budget. Test smoke and sparks.
4. Navigation. Add walkable surfaces, agents, obstacles and links. Test a route with a blocked doorway and an alternate path.
5. Configurable joints and ragdolls. Reuse Jolt and the existing joints. Add per-axis limits and drives. Test a constrained mechanism and a character switching from animation to physics.
6. Component-based UI. Add a canvas, layout anchors, text, images, buttons, sliders and toggles. Connect actions to gameplay. Test an in-game settings menu at multiple resolutions with mouse and keyboard.

For each milestone, include Inspector controls, undo and redo, scene and prefab round trips, a playable example, and regression tests. Check that the same level behaves consistently in AQUA and the exported Player. Run the relevant builds and tests. Record results, tradeoffs and any unverified behavior before moving on.
