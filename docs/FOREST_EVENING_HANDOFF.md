# The forest at twilight • 14 December 2026

Walt wants continuity from the sunset pier to Eclipse, and a welcoming house farther down the existing path. Keep the house story and the two films. This pass sets one time of evening for the exterior. The transition to full night and a separate wrestling arena are future work.

## Implementation
- Source/SibeliusGame/ForestEvening.h and .cpp define a transient actor spawned by EclipseClub.cpp on L_Forest only. It adjusts the EB_LightingDaytime components in the running world. The existing L_Forest, house and EasyBiomes files on disk are unchanged. No regeneration of the forest.
- The sky material is Content/Maps/Eclipse/M_ForestDusk.uasset. Keep this asset and Tools/Scripts/Eclipse/forest_sky.py. The generator uses paint.py and the noise function from Tools/Scripts/Waterfront/harbor_materials.py. To rebuild it run UE 5.7 UnrealEditor-Cmd on SibeliusGame.uproject with -run=pythonscript -script=<absolute path to forest_sky.py> -unattended -nop4 -nosound -nullrhi. Existing cook directories include Maps/Eclipse and Genesis.
- The road coordinates come from the Eclipse survey. Keep lanterns clear of the gate, carpet and door. They have no collision. Fireflies reuse M_WrestleMote with custom colour data per instance. The film theatre and house stream as before.
- Start the waterfront launcher for the full journey or Play-Forest-Evening.cmd for the house. The launchers are under C:/Users/wpark/Documents/Codex/2026-12-11/i/outputs and use preview profiles. Steam and the packaged 2.14.0 game are unchanged.
- For renders use UnrealEditor-Cmd with the project path and /Game/Maps/L_Forest -game -RenderOffscreen -benchmark -fps=30 -Seconds=19 -LabShots=1 -LabShotsAfter=1 -ForestTour -nosound -unattended with a fresh -UserDir. The opt-in tour in LabShotsSubsystem.cpp steps through the road, club and house. It does nothing during normal play.

## Build and checks

UE 5.7 SibeliusGameEditor Win64 Development built successfully. Tested offscreen with isolated profiles at 1920 by 1080. Checked the approach, club entrance, forest road, house and steps. The lights and all 493 animated fireflies are cosmetic. The lamps do not change the collision or interaction code. No changes to time of day inside the club or house. The material generator also enables the instanced shader on M_Iron, M_Gold, M_Room and M_Bulb so lanterns and sky can be drawn correctly. Preserve the five material assets together. Run forest_sky.py after recreating the palette.

The existing forest load can log a virtual shadow map light limit warning, an EDBase warning and a fallback for the theatre material MM_Film_Footage_BG_01a. No new cook or performance tests on lower spec hardware yet. Inspect the hub at lower settings before release. A static photo cannot show the firefly pulses or slow cloud movement. The file ForestEvening/inspect_forest.py in the Codex session directory was for read-only lighting diagnostics. Project generators and C++ are the source of truth.

## Brighter foliage pass
Walt wants to see the plants away from the lamps. ForestEvening.cpp now holds exposure at 1.45 EV instead of 1.65. The higher, cooler fill and skylight bring out the greens in open shade. Keep the amber lanterns, fog and sunset. Built the UE editor target and checked the road, Eclipse and the house at 1080p. Compare-Forest.html in outputs uses the matching Twilight-*.png and Afterglow-*.png captures. Keep those files together. The later Afterglow views are current.
