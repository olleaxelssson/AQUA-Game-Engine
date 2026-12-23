# Flux Run • Course and music tools

Open **Play Flux Run.aqua** to race or **Edit Flux Run.aqua** to change the game. They are in the folder `Engine-My-Games`, beside the engine, and use AQUA.exe in the engine folder. A project archive contains the editable data and requires the updated Studio executable.

## Race

Select a course with Left and Right. Press Enter. Use WASD or the arrow keys to roll. Collect the gold cores and reach the checkered line. A moving red barrier follows the thin red line across the road.

| Marker | Effect |
| --- | --- |
| Blue orb | Absorbs one barrier hit while the shield timer is active. It cannot stop a fall. |
| Green pad | Increases the maximum speed for a short time. |
| Cyan line with two beacons | Saves the marble position, collected cores, consumed items and remaining power-up time for this run. |

After a crash, press **C** to continue from the last checkpoint. The timer keeps the time you spent before the crash and adds a two-second penalty. The moving barriers follow the updated clock. Press **R** for a full retry. Press **P** to pause, **M** for the menu or **F1** for Studio. Checkpoints last for the current run. They do not persist when you change courses or quit.

## Build a course

1. Open **Tools → Campaign and sound → Course**. Select a level. The level opens in a scene tab.
2. Select a component in the list to focus the camera. Set its properties in the Inspector. To place a new component, pan the camera to the target location and click **+ Sweeper**, **+ Shield**, **+ Boost** or **+ Checkpoint**. Adjust its position with Move. Keep each trigger at marble height. The level needs a dynamic player, a finish trigger and a floor.
3. For a sweeper, set its horizontal travel on either side of the starting point. Set the period for a full cycle and the phase for its starting position in that cycle. Use **Animate** or drag the time slider to inspect the path. **Reset** returns to the authored poses and enables the transform gizmo again.
4. For a shield, set the duration. For a boost, set both duration and speed multiplier. For a checkpoint, set the time penalty. Checkpoint order follows increasing Z. Place checkpoints away from hazards.
5. Click **Save level**. Press Play to test. F1 returns to the editor.

**Populate from gates** creates a layout for an unmodified Flux Run course with at least six core gates. It adds two sweepers, two shields, two boosts and two checkpoints. It is unavailable when these components are already present. The thin rail and checkpoint beacons are decorative objects. Move them with their corresponding components when changing the layout.

## Compose music

Open **Tools → Campaign and sound → Music**. Enable Background music. Select a track and click Listen. Select a note in each column of the 16-step melody grid. Click a selected note again to make a rest. The melody plays over a four-bar chord progression. Adjust tempo, key, lead, bass, drums and music volume. The Sound tab controls sound effects separately.

| Course | Track | BPM |
| --- | --- | ---: |
| Neon Rise | Afterglow | 120 |
| Solar Rift | Solar Drive | 132 |
| Glacial Drift | Cold Circuit | 112 |
| Violet Orbit | Orbital | 144 |

Assign a track or Off to each course under Course soundtrack. Click **Save campaign** to store music and assignments in game.campaign. Tracks can be shared across levels. Changing a shared track changes it for all those levels. **Export loop** and **Export soundtrack** write 44.1 kHz, 16-bit mono WAV files under Assets/Audio. The game synthesizes music from the saved score.

## Compatibility and checks

Studio reads earlier levels and campaigns. Components added in this release use LEVEL11. Campaign music uses FLUX2. Older builds cannot load these formats. Keep a backup before saving an older project with this version.

Run Scripts/TestDirector.ps1 to verify authoring, checkpoint recovery, music export and the complete campaign in an isolated folder. Scripts/TestCampaign.ps1, TestCourse.ps1 and TestStudio.ps1 cover the pre-existing workflows.
