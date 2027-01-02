# Gameplay HUD

[Studio preview](studio.png) · [Exported forest scene](forest.png) · [Initial layout](initial.png) · [Updated layout](player.png)

In Studio, right-click empty space below the Hierarchy rows. Select **Game screen** and then **Gameplay HUD**. Expand the Canvas and select a child. Adjust anchors, offsets, color and size in the Inspector.

| Component | Use |
|---|---|
| RadialMeter | Heart, lightning, shield or no symbol. Use one segment for a continuous arc. |
| ProgressBar | Horizontal or vertical bar with reversible fill, a track and optional segments. |
| Crosshair | Set width, height, gap, thickness, center dot and outline independently. |
| Image | Set fade_left for a panel that fades at the left edge. |
| Text | Show a kept value such as `{score}`. |

The health and stamina meters read `health` and `stamina`. Set **full** to match the maximum your gameplay code uses. Set **value** for the design preview and the fallback if the number is absent. The warning color activates at or below **warning** times the maximum. A warning value of 0.2 means 20 percent. Set **filled_by** to another kept name for a custom meter. The components do not create or alter gameplay values.

To add armor, create a child of the HUD Canvas. Add **Screens → RadialMeter**. Set **icon** to Shield and **filled_by** to `shield`. Use bottom-left anchors, x 178, y -36 and a 60 by 60 size. Match **full** to the player's shield capacity. Set **value** to zero if the player starts without a shield.

The forest capture uses a temporary copy of Runtime/assets/Forest.level with a static floor and player start. The minimal scene in Scripts/TestGameplayHud.ps1 checks creation, saving, reopening, playing and exporting. The screen tests in Runtime/tests/features.cpp check the meter bindings, partial segments, warnings and clamping.
