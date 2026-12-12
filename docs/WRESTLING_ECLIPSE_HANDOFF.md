# Eclipse wrestling handoff · December 11, 2026

## Start here

Walt wants the first-person wrestling in Leonard Sibelius to feel spectacular, physical and worth replaying. Prioritize the wrestlers, the struggle and the reversals. Leave the living-room social parody, TV game builder and office errands alone. The theater exterior was cleared in a separate pass. Keep it clear for future original films.

Working project is `C:\Users\wpark\projects\sibelius-game`, UE 5.7, Windows. Branch at handoff was `feat/npc-chat`, HEAD `3efc5ccf`. **The Eclipse work lives in the local working tree, including untracked files.** No commit, Steam update or packaged build was made. Work from this checkout. Inspect Git status including untracked assets before switching branches, cleaning or staging anything. Preserve unrelated edits.

## See and play the result

Local preview folder is `C:\Users\wpark\Documents\Codex\2026-12-11\i\outputs`. Open `Eclipse.mp4` for the 16-second 1080p30 cut, or `Eclipse-lockup.png` and `Eclipse-slam.png`. Double-click `Play-Eclipse.cmd` for a local playable match. Equivalent PowerShell from the repo root follows.

```powershell
$engine = 'C:\Program Files\Epic Games\UE_5.7\Engine'
$game = (Resolve-Path .\SibeliusGame.uproject).Path
$lab = '/Game/Developers/wpark/WrestleLab/L_WrestleLab'
& "$engine\Binaries\Win64\UnrealEditor.exe" $game $lab -game -windowed -ResX=1600 -ResY=900 -WrestlePlay -WrestleCloseCam -WrestlePair=0 -nosplash -nop4
```

The lab shows a ringside introduction and automatically puts you opposite Kaia after four seconds of match time. Hold W or left mouse to push, tap repeatedly to escape or maintain a pin, 1/2/3 select difficulty, E leaves a bout. Direct play opens with the hip throw then alternates. In AI City, aim at a wrestler and press X to enter. Add `-WrestleClassic` to compare the old presentation. The close tracking camera is a lab feature. The edited music and camera cuts are preview-only. The mat has in-game landing sounds.

## Implementation map

All C++ files below are under `Source/SibeliusGame`.

- **WrestleEclipse.cpp** is new. BuildEclipse sets up mat-owned geometry, a sky dome, three lights and a local camera-distance check for grading. AimEclipse orients the lights and eclipse. TickEclipse smooths the lead from Balance, detects a pelvis crossing below 37 cm and triggers a ripple and layered TableSounds. FitEclipseKit uses the baked body texture to mask an overlay on the existing training clothes. Colors follow slots. Pair 0 is Kaia in teal and Nyra in crimson, with Isla refereeing.
- **WrestlingMat.h and .cpp** hold the new state, activate Eclipse on scripted matches, apply the kit at spawn and run the lab camera and direct-play intro. **WrestlingMatch.cpp** exits TickMatch immediately when input changes phase, preventing a spectator animation from overwriting the player's ready pose.
- **WrestleBout.cpp** handles direct entry, clearer framing, reduced blur, hiding the player's obstructing body during a winning cover and using the existing cinematic HUD with controls. The game still uses its existing paired clips and strength system.
- **Tools/Scripts/Eclipse/** contains make_eclipse.py and five .usf snippets for sky, ink, canvas, kit and mask. **Content/Genesis/** contains the generated M_WrestleEclipse, M_WrestleCanvas and M_WrestleKit .uasset files. Keep both source and generated assets. The material graphs embed shader text. Editing .usf alone has no effect. The local lab map and MetaHuman content may be absent from a fresh clone.

## Build and test

Use the variables above. Run the first command for C++ changes. Run the last two only to regenerate the three materials after shader edits, with the editor closed. Regeneration replaces the graphs.

```powershell
& "$engine\Build\BatchFiles\Build.bat" SibeliusGameEditor Win64 Development "-Project=$game" -WaitMutex -MaxParallelActions=8
$script = (Resolve-Path .\Tools\Scripts\Eclipse\make_eclipse.py).Path
& "$engine\Binaries\Win64\UnrealEditor-Cmd.exe" $game -run=pythonscript "-script=$script" -unattended -nosplash -nop4 -nosound
```

For offscreen checks use the launch command with `-RenderOffscreen -unattended -nosound -benchmark -fps=30 -Seconds=17 -WrestleLog -WrestleShots=0.15`. Keep -WrestlePlay for the idle player losing. Replace it with `-WrestleKeys -WrestleThrow -WrestleLevel=0 -WrestleKick` for a simulated W-key win, or omit both modes to watch AI. Use -WrestleShots=0.03 for every frame. Run one capture at a time. Check `Saved\Screenshots\WindowsEditor` for existing Wrestle_*.png before starting. The older wrestle_lab.ps1 deletes matching frames and clears its output folder.

The editor build succeeded. Offscreen tests covered AI matches, multiple pairings, W-key entry and a throw, and an idle player losing. Verified the final handoff from spectator to player and the simplified HUD in screenshots. The reel predates the last HUD and transition fixes. Remaining test logs and screenshots are in the sibling `work\arena\ready` folder beside outputs. Original full-resolution frame sequences were cleaned up after export. A pre-existing EDBase property initialization error appears in the logs. No interactive audio review, packaged game or end-to-end AI City travel test was completed.

## Best next pass

1. Play the shortcut and the actual AI City entry. Check camera transitions, victory and defeat pins, E exit, restored HUD and flight away. Check for sky popping near 715 cm, clothing mask bleed, hair motion and hands or shoulders briefly filling the throw view.
2. Focus on the close-up. Give opponents readable exertion and anticipation through gaze, facial expression and breathing. Make one well-timed reversal feel rewarding before expanding the roster. These are proposed improvements, not shipped mechanics.
3. Show Walt a short before/after from real play. Keep the work local unless he asks to publish.

## Second pass · Claude, December 11, 2026 evening

Still uncommitted, same working tree. Preview: `Saved/ForestLab/Eclipse-moments.mp4` (win then loss, real frames, 30 fps) and `Eclipse-before-after.jpg`.

- **Big moments** (WrestleEclipse.cpp `EclipseMoment`, `EclipseCount`). Only the player's bout slows time; spectators never do. The slam gets a hit-stop (x0.12, 0.95 s). Each count of 1 and 2 ripples the mat with a low thock. The three slows time (x0.35, 2 s) and sets `Glory` +1 for his pin (a diamond ring in the eclipse, a warm aurora, gold rays wheeling from the mat seal) or -1 for hers (a red corona and aurora). Kick-outs and break-frees ripple and slow briefly. `-WrestleNoSlow` turns the slow motion off. The log line is `[Wrestle] eclipse moment`.
- **Eyes to the eclipse**: for about four seconds after either three, the view lifts from her to the eclipse (`EclipseDir()` matches the sky shader's sun axis) and comes back as she rises.
- **His own body**: in throws and get-ups it is hidden from his eyes while his chest, pelvis or calves are in the middle of the view (44° in, 58° out, held 0.5 s). It is also hidden while he looks up.
- **Hair**: the cyan and amber backlights lit strand hair white. They now use light channel 2 only (AI City uses 1). `RimLit()` adds channel 2 to every non-groom part of the wrestlers and the player. The key light still lights hair. Kaia's hair shows its true copper red now; the pink came from the lights.
- The shaders gained a `Glory` input. make_eclipse.py was rerun.

## Third pass · Claude, December 11, 2026 night

Preview: `Saved/ForestLab/Eclipse-faces.mp4` and `Eclipse-faces.jpg`. Still uncommitted.

- **Her face** (new WrestleFace.cpp). In his bout her face shows effort (furrowed brows, narrowed eyes, gritted teeth, a strained neck), pain (inner brows up, eyes half shut) and joy (a lopsided grin). These follow the lock-up balance, her push, throws, both pins and the three. Her grin, or her hurt, lasts about 6 s after the three so he sees it as she rises. She breathes harder after every fall, mouth opening on each breath, and blinks every 2 to 5 s. `-WrestleNoFace` turns it off.
- **How it reaches her face.** Her face's post-process graph (ABP_Face_PostProcess) copies the body's pose and curves (CopyPoseFromMesh with curves on), then RigLogic drives the face. So `UWrestleAnimInstance::SetFaceCurve` puts MetaHuman controls (`CTRL_expressions_*`) on her body's pose, and the face rig produces real joint-driven expressions. All 33 controls used exist on Kaia's face skeleton (logged at bout start). Setting the face's own blend shapes with SetMorphTarget barely moved her brows, even at full strength: MetaHuman expressions are mostly joints.
- **Outfit**: satin (roughness 0.6, metallic 0). At 0.36 and 0.22 it read as inflated rubber in the pin close-up. make_eclipse.py was rerun.
- **His own body** is now also hidden in throws when his thighs or upper arms fill the view (50° in, 62° out).

## Fourth pass · Claude, December 11, 2026 late

Preview: `Saved/ForestLab/Eclipse-eyes.mp4`. Still uncommitted.

- **Her eyes find his.** WrestleFace.cpp turns where he is (the player camera), measured in her face's own frame, into the rig's eyeLookUp/Down/Left/Right controls for each eye. She holds his gaze through the lock-up, both pins and her grin; when he beats her she looks down. Every 2 to 5 s she glances away for a third of a second (her face's forward and up come from the head bone's reference pose, +Y forward and +Z up). If he's more than 65° off to her side she doesn't strain round to look. Tested: eyeLookRight turns her eyes to her own right. The forced face LOD0 was dropped; she's at LOD0 close up anyway.
- **Lamps flash** on every slam, count and kick-out, up to 2.8× and fading over about half a second (WrestleEclipse.cpp, LampBase). Measured: the lower screen brightens from 64 to 114 on the slam.
- **Dip to black on the cut into first person** (0.2 s black, then 0.35 s up). Her placing teleport makes her groom rebuild for four frames, grey and then bald; Astra's and my first-pass videos both show it. Forcing groom LOD 0 at spawn didn't help. The dip hides it and makes the cut feel deliberate.

## Fifth pass · Claude, December 11, 2026 late

Preview: `Saved/ForestLab/Eclipse-lens.mp4` and `Eclipse-lens-before-after.jpg` (top row without the lens, bottom row with it). Still uncommitted.

- **A lens on her** (WrestleEclipse.cpp, on RingGrade, only in his bout). Depth of field focuses on her eyes (head bone plus her face's up and forward, from WrestleFace), following in log distance at rate 14 of real time. A 48 mm sensor gives a longer focal length at the same field of view, so the background really blurs. The f-stop is 2 at 55 cm and above and stops down as 1/distance² up close (capped at 11), so her whole face stays sharp right in his face. At the three the focus pulls out to 40 m with the look-up (`BoutSkyLift`, stored by WrestleBout). `-WrestleNoLens` turns it off.
- **Impact jolt**: on each slam and count, chromatic fringe (2.6), vignette (+0.32) and bloom (+0.45) follow the same flash as the lamps.

## Sixth pass · Claude, December 11, 2026 late

Preview: `Saved/ForestLab/Eclipse-motes.mp4` and `Eclipse-motes.jpg`. Still uncommitted.

- **Glowing motes**: 280 instances of the engine sphere (2 to 4.5 cm) in an InstancedStaticMeshComponent (`Motes`, WrestleEclipse.cpp). They swirl around the mat (80% one way) and rise from 8 to 328 cm, fading in at the floor and out at the top, and twinkle. Colors are amber and cyan, like the lamps. A slam blows them outward for a breath (the same flash as the lamps) and brightens them. At the three they turn gold (his pin) or red (hers) and rise 3.5× faster. They move on world time, so slow motion slows them. They fade out within 90 cm of the eye so none blots the lens. New material `M_WrestleMote` (make_eclipse.py plus eclipse_mote.usf): unlit, additive, drawn before depth of field (that's what turns them into lens bokeh), color from per-instance custom data 0 to 2. They're visible whenever the arena grade is on.
- **The dip to black** now holds for both 0.4 s and 14 frames before its 0.4 s fade. Her hair reset (the groom's TeleportDistance check, when her pose jumps from mid-match to idle in one frame) took longer than 0.2 s on faster frames.

## Seventh pass · Claude, December 11, 2026 night

Preview: `Saved/ForestLab/Eclipse-sweat.mp4` and `Eclipse-sweat-before-after.jpg` (left dry, right late in the bout). Still uncommitted.

- **Sweat** (WrestleFace.cpp `ShowSweat`): her skin glistens more as the bout goes on. It starts at 0.3 (she has already wrestled the match), builds at 0.012/s plus 0.05/s × max(effort, breathlessness), and never dries mid-bout. It drives the MetaHuman skin's own "Roughness Global Multiply Post-Bake" (1 → 0.45) and "Specular Global Multiply Post-Bake" (1 → 1.45) on her body and face through SetScalarParameterValueOnMaterials, only when the value moves by 0.01. Both are reset when the bout ends. `-WrestleNoSweat` turns it off. Her kit overlay is untouched.

## Eighth pass · Claude, December 11, 2026 night

Preview: `Saved/ForestLab/Eclipse-tell.mp4` (the losing lock-up at real speed, then her tell slowed 3×, close up) and `Eclipse-tell.jpg`. Still uncommitted.

- **Her tell before a surge** (Astra's "anticipation"). In the lock-up, through the last 0.7 s before each surge (`FoeNextSurge`), and at 0.7 strength before each buck under his pin, `FaceGather` rises. She draws a sharp breath (jaw opens, then shuts), her eyes lock on his with no glance away, and they narrow (eyeSquintInner, browDown). Her lips press (mouthLipsPress), her nostrils flare (noseNostrilDilate) and her jaw sets (jawClench). The bared-teeth stretch is held back until the surge itself, when her effort face takes over. All six new controls exist on Kaia's rig. FControl rows carry a fourth weight, Gather; rows that leave it out have 0.

## Ninth pass · Claude, December 11, 2026 night

Preview: `Saved/ForestLab/Eclipse-beams.mp4` (from the watchers' view into a win) and `Eclipse-beams.jpg`. Still uncommitted.

- **Searchlights** (WrestleEclipse.cpp `Beams`, `BeamLooks`): six beams rise from the rim (600 cm out, 30 cm up) into the aurora, alternating amber and cyan. Each sweeps on its own slow rhythm (±42° swing, 24 ± 9° lean inward). On slams and counts they flare with the lamps. At either three they swing together onto the eclipse (`EclipseDir()`), gold or red, then drift back over about 7 s. Each is the engine cone (/Engine/BasicShapes/Cone), placed from the mesh's own bounds so its tip sits at the foot whatever the pivot, 1000 cm long and 95 cm wide at the far end; the dome clips the rest. New material `M_WrestleBeam` (make_eclipse.py plus eclipse_beam.usf): unlit, additive, two-sided, drawn before depth of field. It fades up from the foot, softens at the silhouette and where the beam meets the dome or a body (DepthFade), and vanishes within 1.2 to 5 m of the eye. Parameters: Foot, Axis (vector), Length (scalar), Colour. Note: `near` is a reserved word in HLSL, and a VectorParameter reaches a Custom node as float3 (no .w).
- **Glossy mat tried and dropped**: at roughness 0.13 to 0.32, something overhead in the lab burned a white blob into the mat looking down on the slam. Halving the key lamp's specular didn't change it, so the source is something other than the key. The canvas is back at 0.48 rough and 0.24 specular.

## Tenth pass · Claude, December 11, 2026 night

Preview: `Saved/ForestLab/Eclipse-gold.mp4` and `Eclipse-gold.jpg`. Still uncommitted.

- **Lamps wash at the three** (WrestleEclipse.cpp, the lamp flash block; `LampTint[3]`, `bLampWash`): the three lamps on the wrestlers lerp toward gold (his pin) or red (hers) together with the searchlights, using the same rise and fade (`|Glory|` in, gone by GloryAge 7 s). The key goes 55% of the way, the rims 90%, and all three get up to 1.5x brighter. Their own colours are kept in `LampTint`, set in AimEclipse.
- **Camera flashes in the stands: tried and dropped** at Walt's word (they rendered, but tuning them to read in the wide views was costing too much). All of that code is removed.

## Eleventh pass · Claude, December 11, 2026 night

Preview: `Saved/ForestLab/Eclipse-breath.mp4` (an idle player losing, -WrestlePlay) and `Eclipse-breath.jpg` (left: breathing; right: gathering for a surge). Still uncommitted.

- **The arena breathes with her** (WrestleEclipse.cpp, the lamp block; `bLampBreath`): during his bout the two rim lamps rise and fall ±8% with her breath phase (`FaceBreath`, which quickens as the bout gets harder). As she gathers for a surge (`FaceGather`) they dim to about 70% and the key to 85%, then come back up as she pushes. Checked with a temporary log: room 1.08 to 0.92 with each breath, down to 0.70 at the gather, and back up after.

