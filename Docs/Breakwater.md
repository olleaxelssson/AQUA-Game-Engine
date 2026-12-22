# Breakwater

Run Play Breakwater.aqua for an offline match or Edit Breakwater.aqua for Studio. Both use the local Studio build. Choose Deploy or press Enter. The first side to win three rounds takes the match.

Clear all guards, or stand in the cyan zone at A, hold E for two uninterrupted seconds and survive until the upload finishes. The yellow A on the north-up radar marks the objective. Red dots are guards with a clear line of sight to you. The opening guard watches the center lane. Try the left route around the stacked containers after dealing with him.

| Action | Control |
|---|---|
| Move and look | WASD and mouse |
| Walk slowly | Shift |
| Fire and aim | Left and right mouse |
| Vesper carbine and Kestrel sidearm | 1 and 2 |
| Reload | R |
| Start upload | Hold E |
| Pause and release mouse | P |
| Return to Studio | F1 |

## Build your own arena

1. Choose New project and Tactical FPS in Studio. The template creates an editable port and project-wide rules. You can also use Tools > Match Designer in an existing project. Save a separate project first if you want to keep its original Play mode.
2. Open Tools > Match Designer. Arena lists markers. Click one to focus it, then use the viewport and Inspector. The add buttons create objects at the origin. Use ordinary scene duplication, deletion and undo. Keep the bracketed name prefix on markers.
3. Place one [Start], one [Site] and 1 to 12 [Guard] objects. Start yaw sets facing. The Site's X and Z size controls its capture area. The start and guards become invisible markers during play. The site remains visible.
4. Use Fixed non-trigger boxes for solid cover and ordinary objects without physics for decoration. The mode uses a flat Y=0 floor, box bounds and yaw rotations. Stay within 40 metres of the origin on each horizontal axis. Leave roughly a metre of clearance for paths. Use Validate to check the half-metre navigation grid.
5. In Rules tune round length, score target, upload time, player health, guard reaction and damage, volume and sensitivity. In Loadout tune both weapons. Head hits deal triple damage. Test match previews current settings. F1 returns to the editable scene.
6. Click Save match to save the active scene and match.settings. The ordinary scene save alone does not save rules. If using another level, make it the startup scene with Studio's File menu.

The shooter is a Studio play mode with local AI, a single objective and two built-in weapon models. It does not simulate jumping, terrain, network players or dynamic physics bodies. Scripts/TestShooter.ps1 runs an isolated project creation and play test with simulated input and round checks.
