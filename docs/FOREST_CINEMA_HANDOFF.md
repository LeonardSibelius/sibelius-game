# Right of Way at the Sibelius Theatre

Handoff for Walt Parkman, December 11, 2026. UE 5.7, Windows. The next task is to finish and verify cinema playback. Walt asked to pause for his usage limit. Check the latest test below before changing code.

## What works

The three-minute original film and stereo score are complete. No new Higgsfield generation is needed. The last confirmed balance was 66 credits. No Steam upload, release, or change to the existing staged build was made.

The forest's Sibelius Theatre is about 55 m from the porch. Both exterior posters rendered correctly in the actual game. Enter the seating area and press **E** or the left gamepad face button (Xbox X) to watch or leave. **F** toggles full screen during projection. The idle screen, camera switch, exit, and reopening were observed. **Moving video must be confirmed before declaring success.** An open event, advancing clock, or successful build alone cannot establish playback.

## Files and current changes

Project root is `C:\Users\wpark\projects\sibelius-game`. Work is local and uncommitted. Preserve unrelated edits.

- [ForestCinema.h](../Source/SibeliusGame/ForestCinema.h) and [ForestCinema.cpp](../Source/SibeliusGame/ForestCinema.cpp) are new. A world subsystem watches the streamed L_ForestTheatre level. It spawns a transient camera actor with a world-space Slate screen, two signs, a UMediaPlayer, UMediaSoundComponent and UMediaTexture. The theater level and purchased kit are untouched.
- [SibeliusGameCharacter.cpp](../Source/SibeliusGame/SibeliusGameCharacter.cpp) defers DeliverOpeningTicket while the cinema is the camera target. The first test showed Mrs. Hall over the picture. Test B deferred her memo until exit. Also check entering with an already visible memo.
- [Movie](../Content/Movies/Right-of-Way.mp4) and [poster still](../Content/Movies/Right-of-Way.jpg) are new. The MP4 is 198,915,465 bytes, H.264, 1920 × 1080, 24 fps, 180 seconds, AAC stereo at 48 kHz. SHA256 `33CD9218630966503908A95311F388BDA6FBB9B0A1E6792C005EA77E6AD59CA7`. Git LFS covers MP4. Keep the unrelated Movies/kaia_intro.mp4 unchanged. Unreal stages Content/Movies by default and the project's DefaultGame.ini lists Movies as NonUFS.
- The original film project, edit scripts, and take log are in `C:\Users\wpark\Documents\Codex\2026-12-11\i\outputs\Film-01`. See Start-here.md there for the film history. This document supersedes its future game integration note.

## Tests and blocker

Test folders below are under `C:\Users\wpark\Documents\Codex\2026-12-11\i\work`. Each has run.log and Saved/Screenshots/WindowsEditor/Lab_*.png. All tests used a separate UserDir.

- CinemaStreet, Lab_00001.png shows the correct exterior posters. The yellow VSM warning is a development overlay.
- CinemaCheck used Electra. It found the local MP4, reported 180 seconds, advanced 13.426 seconds, and could stop and reopen. The world screen and fullscreen HUD were both black. The HUD measured a **2 × 2** media texture.
- CinemaB used WmfMedia. It selected video track 0 with one audio and one video track. The texture stayed at 2 × 2. The new 12-second startup watchdog returned control. A 190-second watchdog takes over after a real frame. Keep both protections.
- CinemaC is the current source. It selects ElectraPlayer and rebinds the texture in Opened. The editor target compiled successfully. The prior Shipping build passed before the memo and decoder revisions. Rebuild Shipping after the fix.

CinemaC initial results showed a bound player and active audio component, video track 0 after opening, but clock 0.000, queue 0, aspect 0.000 and a 2 × 2 surface through the first five seconds. The memo fired one second before E, so deferral alone cannot hide a notice already on screen. This test runs for 51 game seconds and exits automatically. Check the end of its log when resuming.

## Reproduce from the project root

Use a new test directory each time. Wait for the previous timed game to exit before relinking the editor module.

```powershell
$ue = 'C:\Program Files\Epic Games\UE_5.7\Engine'
$project = (Resolve-Path .\SibeliusGame.uproject).Path
& "$ue\Build\BatchFiles\Build.bat" SibeliusGameEditor Win64 Development "-Project=$project" -WaitMutex -NoHotReloadFromIDE
if ($LASTEXITCODE -ne 0) { throw 'Editor build failed' }
$test = "C:/Users/wpark/Documents/Codex/2026-12-11/i/work/Cinema-$(Get-Date -Format yyyyMMdd-HHmmss)"
New-Item -ItemType Directory -Path $test | Out-Null
$opts = @($project, '/Game/Maps/L_Forest', '-game', '-windowed', '-RenderOffscreen', '-ResX=1280', '-ResY=720', '-NoSplash', '-Unattended', '-NoP4', '-NoSteam', "-UserDir=$test/", "-abslog=$test/run.log", '-LabUI', '-LabShots=2', '-LabShotsAfter=9', '-LabAtAfter=7', '-LabAt=21927,11249,-1000', '-LabAim=-57,12', '-LabKeys=E@14,F@21,F@26,E@30,E@37,E@46', '-seconds=51')
Start-Process "$ue\Binaries\Win64\UnrealEditor.exe" -ArgumentList $opts -WindowStyle Hidden -Wait
Select-String -Path "$test/run.log" -Pattern 'LogForestCinema|CINEMATIC VIDEO|LogMrsHall: Display'
```

## Next session

1. Inspect CinemaC's log and successive screenshots. If the surface remains 2 × 2, compare a windowed test without -RenderOffscreen and check the player binding, sample queue, selected track and aspect ratio in Tick. Both independent display paths share the texture. If it reaches 1920 × 1080 but the world view stays black, compare the Slate image and HUD rendering paths. Avoid spending time on posters or regenerating the movie.
2. Once working, remove the temporary per-tick diagnostic at ForestCinema.cpp around line 191 and tidy the decoder line indentation. Test normal completion with only E@14 and at least 205 seconds, early exit, second viewing, full screen, sound, control restoration, and leaving the area. Confirm the memo stays off the film.
3. Build SibeliusGame Win64 Shipping. Stage to a separate folder, check the NonUFS manifest for both files, and test the packaged forest. Keep existing builds and saves intact. No publishing requested.


CinemaC update at handoff — the first screening reached the 12-second watchdog with no decoded video frames. The rebind did not resolve playback.

## Fixed · Claude, December 12, 2026 (just after midnight)

**Cause of the black screen:** the film's clock follows its sound. The UMediaSoundComponent auto-activates when the theatre streams in, minutes before anyone sits down, and by the time E is pressed it no longer pulls audio. The facade's clock stayed at 0, so Electra's decoded frames were never released to the texture (2 × 2, queue 0), while Electra's own position advanced. Proof: with the sound component unhooked, frames arrived at once (1920 × 1080, clock advancing).

**Fix** (ForestCinema.cpp): every screening calls `Sound->Deactivate(); Sound->Activate(true);` before opening, and StopFilm deactivates it. (USynthComponent::Stop is in AudioMixer, which the game module does not link; Deactivate/Activate do the same job.) The D3D12VideoDecodersElectra plugin is now enabled in the .uproject too (hardware H.264 under D3D12); it was not the cause, but it is the right decoder for this RHI.

Also: a memo card already on screen when the film starts is collapsed for the film and restored after (TuckedNotes); the temporary per-tick log is removed. Note Movies/kaia_intro.mp4 is High 4:4:4 (yuv444p), which Windows decoders cannot play, so it is no proof that video works.

**Verified** (offscreen and windowed lab, with sound): first frames 1920 × 1080 on the first and a second screening; moving pictures in successive screenshots; full screen on and off; the memo off the picture; the poster and controls back after leaving.

