# Flux Run

Run **Play Flux Run.aqua** from the engine folder. To edit the saved game, run **Edit Flux Run.aqua**. The project is in **Projects/Flux Run**. Use the updated build of Studio for campaign support.

## Play

Select a course with Left and Right. Press Enter or click Start Run. Use WASD or the arrow keys to roll. The clock starts on your first movement. Collect each gold core and cross the checkered line. A red fence or a fall ends the run.

| Course | Cores | Route |
| --- | ---: | --- |
| Neon Rise | 6 | City towers and the original slalom |
| Solar Rift | 7 | A right-side start between basalt cliffs |
| Glacial Drift | 8 | Alternating lanes through ice spires |
| Violet Orbit | 9 | Tighter gates and the fastest player setting |

Press P to pause or resume, R to retry, M to return to the menu and F1 to return to the editor. After a successful run, press Enter to load the next course. You can start at any course. Best times last for the current project session. Use the sound button on the main menu to mute or unmute.

## Edit the campaign

1. Open **Tools → Campaign and sound**. Select **Levels**. Use **Open** to edit a course in a scene tab. Save scene changes with Ctrl+S.
2. Select a course template to create another level. Studio writes a new file under Levels and adds it to the list. You can also add a saved level from inside the project. Give each stage a name. Use Up and Down to change the order. Remove only removes an entry from the list.
3. Select **Menu** to change the title, tagline and accent. Select **Start with menu** to enable the menu. **Preview menu** tests the current draft. F1 returns to the editor.
4. Select **Sound**. Set the master volume. For each event, choose a synthesized sound, adjust pitch and gain, then click Preview. Choose Silent to disable an event. **Export WAVs** writes active effects to a new folder under Assets/Audio. The game synthesizes the effects from its settings. You do not need to export them to play.
5. Click **Save campaign** to store the order, menu and sound settings in game.campaign. This is separate from saving a level. Save before closing or switching projects. The launcher starts at the first entry. Play in the editor selects the current listed course.

## Edit a level

Select Pilot in the hierarchy. Choose Cruise, Arcade or Pro, or adjust Speed and Response. Select a core or fence and change its transform. Move the decorative stripes with the barrier. To create a collectible, add a box, select Pickup in the Inspector and set an emissive color. A course requires a static floor, one dynamic Player and a Finish. Keep gameplay objects at the scene root. The camera follows positive Z.

Scripts/TestCampaign.ps1 creates a campaign through the editor, exports its sounds, reloads it and plays all four courses. Scripts/TestCourse.ps1 covers a single course. Scripts/TestStudio.ps1 checks the existing editor workflows.

See [Course and music tools](Flux-Run-Director.md) for moving obstacles, power-ups, checkpoint controls and music.
