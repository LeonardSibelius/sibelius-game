# Luna Café • 15 December 2026

Optional dinner with Isla in First Light. Local UE 5.7 Development Editor build only. No map re-bake or Steam change.

## Play

- Start at the pier in L_FirstLight. Speak to Isla with E and accept the golden key. An existing save with Waterfront.GoldenKey works as well. Follow the lights toward the clock tower on the left as you come ashore. Face the red TABLE FOR TWO doors and press E. You can also skip dinner and take the road west.
- Choose a shared main with 1 or 2. Press E to continue. Pick the light or the sound of the harbor with 1 or 2. Press E for a toast, coffee and finally the promenade. Space toggles the wide shot. Backspace leaves early. The meal can be repeated. The meal choice stays at dinner. The lamp or tide answer also sets the atmosphere of the Sky Suite on Grok.
- On Walt's PC the preview launchers are in C:/Users/wpark/Documents/Codex/2026-12-11/i/outputs. Play-Waterfront.cmd starts at the pier. Play-Luna-Cafe.cmd uses a separate local profile and the development-only -LabLuna shortcut at the door. Both require a built SibeliusGameEditor.

## Implementation

- Source/SibeliusGame/Waterfront.cpp spawns ALunaCafe and passes the actual pier Isla. The invitation is text following the existing speech. TakeSeat, DinnerLook and ReturnToPier move and restore her, switch body animation and drive glances, smiles and blinks.
- LunaCafe.cpp builds the room on the first visit, above the doors in the Exchange at (76,554,615). The window faces the real harbor. The player stays at the door with input suspended while the first-person table camera owns the view. Leave restores control and the previous camera. SibeliusHUD.cpp switches to the dinner card for this camera only.
- The scene is seated. Every Isla line has recorded audio, MetaHuman lip sync and captions. Player replies remain selectable text. There is no free walking or physical eating yet. The hotel now remembers the lamp or tide using the existing grant set. Its balcony scene reuses the Luna toast and face performance. See SIBELIUS_HOTEL.md.
- Keep the local RestaurantScene, Scene_Banquet, Isla MetaHuman and waterfront assets. Config/DefaultGame.ini adds cook roots. The seated loop lives in the already cooked Idle directory. Check the Shipping cook, menu input, music levels and both exits before deploying.

## Fully voiced dinner

There are ten recordings including the original name reveal. A single visit plays seven. Pick either meal and either answer independently. The fish and chicken lines follow the meal. The lamp and tide lines, including their matching coffee endings, follow the hotel answer. The toast and the name reveal are shared. The hotel answer saves one of `Luna.Lamp` and `Luna.Tide` in progression. A repeat visit can change it. Neither answer changes identity or powers. See SIBELIUS_HOTEL.md.

LunaCafe.cpp maps each course to one recording in DinnerRecording. QueueLine cancels the last performance and lowers the piano. UpdateLine starts a single clip after the camera settles, then restores idle and music. Answering early interrupts speech. Wide view keeps the performance running. E during the reveal skips to the coffee response. Backspace leaves at any time. Waterfront.cpp uses the same seated Isla and restores her face on return to the pier. The reveal has timed caption cues for the original 13.48 s take. Retime those if replacing it.

The source MP3s are in Tools/Audio. The voice ledger in DANCER_VOICE.md identifies each take. The two source takes are from 2026-12-15 17:54:22 UTC, Eleven v3 Ivanna. The quieter coffee ending has shortened pauses and 2.5 dB of gain. All nine new faces passed the local MetaHuman Animator test with 75 to 79 moving mouth curves each. The name reveal retains its 78-curve solve.

Content/Audio/Dancers is ignored by Git and already included in the cook. On a fresh checkout with the project assets and dancer_power_isla_face available, rebuild all ten pairs from the project root with Unreal closed. The importer also accepts a single stem for a retake. Check the Unreal log for the per-line results and ###VOICEFACE### OK.

~~~powershell
$env:SIB_VOICE = (Get-ChildItem 'Tools/Audio/dancer_luna_isla*.mp3').BaseName -join ','
$script = (Resolve-Path 'Tools/Scripts/voice_to_face.py').Path
$game = (Resolve-Path 'SibeliusGame.uproject').Path
& 'C:/Program Files/Epic Games/UE_5.7/Engine/Binaries/Win64/UnrealEditor-Cmd.exe' $game -run=pythonscript "-script=$script" -AllowCommandletAudio -AllowCommandletRendering -unattended -nop4 -nopause -nosplash -stdout
~~~

## Asset recovery

The seated loop is ignored by Git. Rebuild it with the project retargeted MM_Idle_MH and Isla body present. LastTable.uasset is new local content. The score script creates the original 80.64 s stereo loop. The importer looks for its WAV alongside the script and keeps an existing imported sound. Run the commands below from the project in PowerShell if rebuilding missing assets. Use Python with NumPy for synthesis and the Unreal Python commandlet for import.

~~~powershell
$exe = 'C:/Program Files/Epic Games/UE_5.7/Engine/Binaries/Win64/UnrealEditor-Cmd.exe'
$game = (Resolve-Path 'SibeliusGame.uproject').Path
$src = (Resolve-Path 'Tools/Scripts/Waterfront').Path
$audio = New-Item -ItemType Directory -Path 'Saved/LunaAudio' -Force
& $exe $game -run=pythonscript "-script=$src/luna_seat.py" -unattended -nop4 -nosound -nullrhi
python "$src/luna_score.py" "$audio/LastTable.wav"
Copy-Item -LiteralPath "$src/luna_import.py" -Destination $audio.FullName
& $exe $game -run=pythonscript "-script=$audio/luna_import.py" -unattended -nop4 -AllowCommandletAudio -AudioMixer -muteaudio -nullrhi
~~~

## Verification

The local i/Luna/pier profile earned the golden key. Using copies of its save without the shortcut confirmed admission. A fresh profile was directed to meet Isla. The dinnerqa profile runs in real time with the audio mixer enabled and muted. It covers fish with the lamp, chicken with the tide, rapid changes, skipping the reveal, leaving and returning.

The current preview in outputs is Luna-Dinner-Voiced.mp4. It shows the chicken and harbor branch. Benchmark capture disables game audio. The preview mixes in the seven matching voice files at their logged frames over Last Table. Luna-Cafe.mp4 and Isla-Luna-Cafe.mp4 are earlier studies. Check levels in the packaged game before release.

## Packaged build, 15 December 2026

2.17.0 was packaged chat off with 43 new checks for the cafe (package_v210.ps1). The Shipping game was played off-screen with throwaway saves: the locked door without the key, fish with the lamp to the end, chicken with the tide, the wide view, skipping the reveal, Backspace, dining twice, and walking away afterwards. All worked. By measurement the voice lines sit between -18 and -20 LUFS and Last Table at -17.7 LUFS before its 0.12 duck, about 18 dB under her. The mix has not been heard in the packaged game.
