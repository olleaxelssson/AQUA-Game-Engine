# Studio editor UI research and implementation

## What the editor needs to make easy

A scene edit passes through several different contexts. A developer opens a project, identifies an object, manipulates it, checks the result in simulation, and diagnoses anything unexpected. Each transition can lose information. The important questions are which scene and object are active, what a control will change, whether the change is saved, and how to get back to the previous view.

This review compared published editor documentation with Studio's working interface and scripted workflows. It establishes design precedents and verifies implementation behavior. Measuring whether people actually work faster would require a user study.

## Research and design decisions

| Workflow | Evidence | Studio decision and tradeoff |
| --- | --- | --- |
| Start or resume work | [Unity Hub project management](https://docs.unity.com/en-us/hub/project-manage) separates registering an existing project from removing its list entry. | Keep project creation, adding an existing folder and recent projects together. Search names and directories, since different checkouts can share a project name. Preserve the existing context menu and file-safe removal behavior. The library remains optional. |
| Locate an object | [Unreal Outliner](https://dev.epicgames.com/documentation/en-us/unreal-engine/outliner-in-unreal-engine) supports narrowing the actor list through text search. | Filter scene names as the user types. Keep original indices so filtering never rewrites an object's parent or identity. Show visible and selected counts separately. Double-click frames an object. Since hidden rows break the meaning of a contiguous range, clear the filter before Shift-selecting. Ctrl selection still works across searches. |
| Organize the workspace | [Unreal Editor interface](https://dev.epicgames.com/documentation/unreal-engine/unreal-editor-interface) separates the main toolbar, viewport, object list and details, and provides temporary access to content. | Move file and history actions out of the object list. Keep Content docked because Studio supports dragging an asset directly into the scene or a material field. Hide secondary information such as asset type when a narrow pane would truncate filenames. |
| Discover commands | [Blender default keymap](https://docs.blender.org/manual/en/latest/interface/keymap/blender_default.html) makes menu search a first-class keyboard action. [Godot EditorInterface](https://docs.godotengine.org/en/4.6/classes/class_editorinterface.html) exposes the command palette to editor integrations. | Provide a visible Commands button and Ctrl+K. Search common actions by label, see shortcuts and run with Enter. Only offer relevant actions during simulation. Keep native file dialogs and existing save guards. Search currently uses case-insensitive substrings, so it remains predictable but needs part of the command name. |
| Inspect the scene at scale | [Godot's distraction-free mode](https://docs.godotengine.org/en/4.6/classes/class_editorinterface.html) hides side docks to enlarge the central workspace. | Ctrl+Space temporarily hides the docked workspace. Keep Play, Stop, Restore, save status and FPS available. Preserve the dock tree and use the larger work rectangle for rendering and input. Reset layout is a separate, explicit action. |
| Add behaviour to an object | Unity's Inspector shows one card for each component and one Add Component button with search, which also makes a new script. | One header for each component with a menu, one searchable list for components, scripts and bodies, and a new script from the typed name. Scene-wide lighting and rendering are in their own SCENE part. The components are the last sections, and the button stays at the bottom. |
| Manipulate geometry | [Unity scene tools](https://docs.unity3d.com/kr/6000.0/ScriptReference/Tools-current.html) expose the current view or transformation tool. | Highlight the active tool and show Q/W/E/R on hover. Keep Snap visible and put its three increments in a popup. Distinguish transform axes with red, green and blue marks plus axis names on hover. Preserve positive scale bounds and uniform sphere scaling. |
| Detect and recover from problems | [Nielsen Norman Group's usability heuristics](https://media.nngroup.com/media/articles/attachments/Heuristic_Summary1_Letter-compressed.pdf#page=1) emphasize visible state, recognition of choices, and ways to recover. | Display edit, play and pause as words, alongside the active scene's modification state. Disable unavailable history controls. Separate warnings and errors with an Issues filter while retaining full log history. Long log messages wrap in a narrow pane. |

## Walkthrough

1. Launch AQUA.exe. Create a sample project or continue without one. A project can be reopened through Projects after unsaved tabs are handled.
2. Enter **plinth** in Find object. Double-click the result, then clear the field with X. Verify that the Inspector still shows the same object. Filtering does not deselect hidden objects. Check the selection count before cloning or deleting.
3. Press **Ctrl+K**, type **rot** and press **Enter**. Press **W** for Move. Use the three dots beside Snap to edit increments. Holding Ctrl during a drag inverts snapping.
4. Press **Ctrl+Space** to expand the view. Press it again or click Restore. Use Play, Pause, Step and Stop for simulation. Inspect the mode text in the lower left.
5. Click the number of messages in Console to hide them and see only warnings and errors. Click it again to see them. On a smaller window, hover an asset to read the full path and type.

## Look and arrangement since 2026-12-28

Olle chose the colors of a Unity 2020 concept picture and the arrangement of four pictures of Unity. The colors come from its pixels: black bars (`000000`), tab bars `141516`, panels `2b2c2f`, fields `1a1b1c`, buttons and lists `3e3d41`, and the accent `258fe1`. They are the theme **Graphite** with the accent **Azure**, which is the default. The other themes stay.

- The first row has the menus, Save and history, Play, Pause and Step in the middle, and the search at the right. The second row has the workspaces.
- The Hierarchy is at the left of the 3D view, and the Inspector is at the right over the whole height. Below are Project (Content before) and Console as tabs.
- Project shows large pictures, with a tree of the folders at the left when there is room.
- A strip beside the 3D view opens the tools that people use most.
- What is chosen is grey. The accent marks values, ticks and the tab in use. Sliders are a line with a knob, and their number has a field of its own.
- A saved layout from before this change goes to `Studio.layout.ini.old`, because its panels have other places.

## Engineering and validation

Studio/main.cpp owns scene data, panel drawing and the render rectangle. Studio/workspace.inl groups the shared style, vector artwork, workspace bars and command dispatch within the existing editor class. The UI uses Dear ImGui and the existing bgfx renderer. No additional runtime library, image assets, project schema changes or renderer changes were needed.

Scripts/TestStudio.ps1 uses a disposable project and the input schedule in Studio/check.hpp. The complete scripted edit sequence ran on Direct3D 11. It exercised the existing project lifecycle, history, asset operations, tabs, simulation and save checks. Additional checkpoints verified Rotate after a keyboard command search, a larger viewport after a mouse command, restoration via Ctrl+Space, and a 14 → 1 → 14 row count after filtering and clearing. Vulkan loaded the saved level and OpenGL ran simulation in separate smoke checks.

Visual checks at 1280 × 720 and 960 × 600 exposed a narrow Content pane where file types crowded out filenames. The revised pane drops the type column when space runs out and offers the full information on hover. The compact top bar shortens Commands to Find. Screenshot-mode FPS is synthetic and provides no benchmark.

Native Windows file pickers, high-DPI scaling, non-ASCII case folding, custom saved dock layouts and accessibility with assistive technology still need manual evaluation. A useful next usability study would measure time and errors for locating one nested object, distinguishing an unsaved scene from simulation state, and returning to a custom layout after inspection.
