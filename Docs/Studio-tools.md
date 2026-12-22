# Studio tools

Start AQUA.exe from D:\Github\Engine. Open Settings in the project library or on the editor toolbar.

| Task | Control |
| --- | --- |
| Resize text, buttons and spacing | Settings → UI scale. Select 80%, 100%, 125% or 150%, or drag the slider. Press Ctrl+0 to restore 100%. Studio.scale stores the preference across projects. |
| Change graphics API | Select the renderer in Settings. Close Studio and launch it again. Studio.renderer stores the choice. Use AQUA.exe --d3d11 to override it if the driver fails. |
| Adjust the view | Settings controls the field of view, clipping planes and VSync. Use View to look from above, the front or the right. All views use perspective. Press F to center the selection. |
| Arrange panels | Drag tabs and panel borders. Use Ctrl+Space to maximize or restore the viewport. Tools → Reset layout restores the default dock positions. Use Ctrl+K to find commands on narrow screens. |
| Organize objects | Create a Group. Drag an object onto it in the hierarchy, or select the parent under Body and parent. The object stays where it is. To take it out, drag it below the last row or select Root. An object with a physics body cannot have a parent. If you add an object to a prefab, click Apply, or it is gone when the scene opens again. Expand and collapse branches with the arrow. Use the eye to change visibility. These edits change the saved objects and support Undo. |
| Transform an object | Use Q, W, E and R for selection, movement, rotation and scaling. Switch between Local and World for movement and rotation. Scale uses local axes. Use the three dots beside Snap to edit increments. |
| Browse assets | Switch between Grid and List in Content. Drag a model into the viewport. Right-click a file and select Inspect dependencies. Tools → Asset inspector shows pending loads, failures and reload controls. |
| Choose a startup level | Save a level in the open project. Use File → Set as startup scene. The choice changes the .aqua-proj file. |
| Edit surfaces | Expand Material → PBR maps. Choose or drop a normal, packed metallic/roughness, occlusion or emission image. Edit the strengths and emissive color. The packed map uses green for roughness and blue for metallic. Save the scene to save linked material changes. |
| Edit lights and post-processing | Expand Lighting for sun, shadows, additional lights and the HDR environment. Rendering controls exposure, bloom, FXAA and ambient occlusion. Console → Profiler shows timing information. |
| Set collisions | Under Body and parent, give a root mesh a static or dynamic body. Select its collision shape. Set its layer and its 16-bit collision mask. Enable Trigger on static bodies for overlap events. Only static bodies support triggers. |
| Debug physics | Press Play. Open Tools → Physics debugger. Cast a ray from the camera toward the center of the view. Choose a layer or all layers. Rays ignore triggers. Select a dynamic body to apply a custom impulse. Pause and Step to inspect contact and trigger events. |
| Drive and edit traffic | Stop scene simulation. Open Tools → Highland driving. Use W/S to drive, A/D to steer and Space to brake. Edit daylight, trees, shadows and colors. Expand AI traffic to change a vehicle speed. This pauses driving. Press Drive to resume. The AI can adjust the speed again. |

For the Developer menu, walk mode, fog and the cutscene editor, see [Studio-developer.md](Studio-developer.md).

## Save and return

Use **Save road** before switching projects or quitting. Highland saves its own Highland.scene in the active project folder, or the engine folder when no project is open. Back to Studio returns to the level tabs. The driving workspace runs the existing procedural road and traffic simulation. Road geometry and vehicles are not ordinary .level objects.

Use **Save** for level changes. UI scale and the renderer preference persist independently. Post-processing and fog are saved in the level. Camera settings and VSync are session controls. Low-level systems such as jobs, GPU allocation and frame-graph scheduling run automatically.

## Verification

Scripts/TestStudio.ps1 exercises the editor in an isolated folder. It checks scale after relaunch, a Highland save and return, ray hits, contacts, and prior project, asset, tab and editing workflows. The core suite covers the runtime and graphics backends. Screenshots of Highland after entering from a level were inspected on Direct3D 11, Vulkan and OpenGL. The UI was checked at 1280 × 720 and 960 × 600. At high scale on small displays, scroll or widen panels to reach all controls.
