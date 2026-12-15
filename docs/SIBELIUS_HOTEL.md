# Sibelius Hotel and the Sky Suite

## Local build, December 15, 2026

The hotel already streams when the player arrives on Grok. Walk from Nyra toward the front of the hotel. When the Sky Suite hint appears, press **K** with Isla's golden key. The player can visit before or after the memoir. **K** returns to the same spot and facing outside. **L** mutes or restores the piano. The room is a free walk, with the usual movement and look controls. The promenade, skyline and other towers are scenery beyond the balcony.

On Walt's computer, double-click `Play-Hotel-Suite.cmd` or `Play-Hotel-Tide.cmd` in `C:/Users/wpark/Documents/Codex/2026-12-11/i/outputs`. They use UE 5.7 and a separate profile in `%LOCALAPPDATA%/SibeliusHotelPreview`. Alt+F4 closes the preview. The room is local to the editor build. No distribution or Steam update has been made.

## What persists

- The key is the existing `Waterfront.GoldenKey` grant. The hotel checks it without consuming it. Dinner is optional.
- The second dinner question calls `UProgressionSubsystem::RememberLuna` immediately. One of `Luna.Lamp` and `Luna.Tide` is stored in the existing claimed grants. Repeating dinner replaces the answer. Old saves without an answer get the lamp. Older dinners cannot be reconstructed.
- The tide answer puts a globe on the pedestal and adds a loop of stereo surf beneath Luna's piano. Lamp gives a warm pool of light by the left column. The choice does not change powers or identity.

## Implementation

`UGrokEndingSubsystem::HotelShown` spawns one transient `AHotelSuite` in the same world above the hotel. It builds on first entry, hides and disables collision on exit, and stops the room audio. No new level travel or change to the vendor map. The lower hotel's architecture is unchanged. Furniture, piers and rails have simple collision. `ASibeliusHUD` shows the key hint outside and hands over to the suite card inside. The next memoir card waits while inside. Fresh Grok starts leave Mrs. Hall's first assignment for the house.

`Source/SibeliusGame/HotelSuite.cpp` uses local centimetres with +X facing the planet. The centre arch is at X 460. The rail is at X 1010. The wine table is at (681, 312). The lamp or globe is at (405, -330). The distant mountains, planet, aurora, meteor and valley lights are a local sky material. The towers, walkways, chandelier and balcony are 3D. No global lighting changes.

## Assets and capture

Keep the existing licensed packs and the generated hotel tile installed. Keep the vendor assets private. `/Game/SibeliusSuite` contains the finishes, sky, surf and a primary asset label for cooking 19 specific props. The piano is `/Game/Luna/LastTable`. If rebuilding assets, close other editor or preview processes first.

1. From `Tools/Scripts/Waterfront`, run `suite_materials.py` through the Unreal Python commandlet. It imports the sibling harbor material helpers and sets instanced mesh usage.
2. For a missing surf file, run `python suite_tide.py HarborTide.wav` using NumPy. Set the environment variable `SIB_TIDE` to the absolute WAV path. Run the script again through Unreal Python with `-AllowCommandletAudio -AudioMixer -muteaudio -nullrhi`.
3. Run `suite_assets.py` through Unreal Python after changing prop paths. Confirm the primary asset label and check the cooked files before any release.
4. Build `SibeliusGameEditor Win64 Development`. Use `/Game/Maps/L_Grok -game -SuitePreview` with a separate UserDir. Add `-SuiteTide` for surf, `-SuiteTour` for static angles or `-SuiteFilm` for the four camera moves. The shortcuts are development-only. Use realtime mode to check audio.

## Checks on this machine

The Development Editor build passed. Tests used isolated UserDir profiles and offscreen Unreal game runs. A copy of a pier save picked the harbor at Luna and then used K near the Grok hotel without a preview shortcut. Both the music and sea components started. The player walked to the guard rail at local X 963.5, returned with K and reentered. A fresh no-key profile stayed outside and displayed the pier hint. The lamp preview also passed a walk, mute, unmute, exit and reentry. This tests the levels separately. The full campaign and packaged game remain untested.

For the short film, use a fresh profile and the development capture flags `-SuitePreview -SuiteFilm -benchmark -fps=24 -Seconds=29 -LabShots=0.025 -LabShotsAfter=3 -ResX=1920 -ResY=1080 -RenderOffscreen -windowed -ForceRes`. The captured frames omit the HUD. The benchmark disables audio. The walkthrough adds the original Luna piano in the edit. The encoder is in the Codex workspace under `Hotel/encode.py`, expecting the capture in `Hotel/final` and its log in `Hotel/final/lab.log`.

## An evening with Isla

Isla waits by the left arch. **E** starts the scene from anywhere in the room. **1** accepts the balcony invitation and **2** says good night and returns outside. After the recorded toast she offers a slow dance or stargazing. The dance ends with a separate invitation to kiss. Either declining that invitation or skipping the dance leads to stargazing. Press **E** there to share the sunrise. **Backspace** gives back free movement. **K** leaves even during a performance. After coffee, Isla stays on the sofa and **E** reopens coffee. A new visit starts at night again.

The two preview launchers above now include Isla. They simulate the corresponding dinner answer. A normal visit with no dinner has its own welcome. The old `-SuiteFilm` and `-SuiteTour` flags intentionally keep the architectural tour empty.

- `SkyEvening.cpp` implements the camera, dialogue, choices, music levels and transitions as methods of AHotelSuite. `HotelSuite.cpp` owns entry, exit, input and the room. `Waterfront.cpp` adds suite-specific methods on AWaterfrontIsla. She is a new instance on Grok, using the original Isla Rowan MetaHuman. The pier interaction is disabled for this guest.
- The slow dance uses the standing loop, arm IK toward virtual shoulders, head tracking and a rotating couple in first person. The player's visible body is hidden during the sequence. There is no paired footwork or contact animation. The implied kiss closes her eyes and cuts to the lamp or sky. The room sky uses a private dynamic instance of M_Orbit with the new Morning parameter. Rebuild using suite_materials.py if that parameter is missing.
- Isla has 11 voiced lines. `EveningLine()` in `SkyEvening.cpp` selects the recording, subtitle and start delay together. It chooses the key, lamp or tide greeting from the cafe state and one of two responses to the player's morning memory. The two player options are fictional dialogue, with no player narration.
- The scene reuses the Luna recording and animation for the balcony toast. The other ten clips are `dancer_hotel_isla_*`. `SpeakAtDinner` starts a 2D voice and a matching single-play facial performance. `EndDinnerSpeech` releases the face when a line finishes or is interrupted. Voice and caption start together after the camera settles. Piano volume follows dialogue, dance and the L toggle. A missing recording leaves captions available. Toast and farewell use the sound duration plus a short hold unless the player advances.
- For voice sources and recovery see the hotel section of `docs/DANCER_VOICE.md`. The source MP3s and the ignored local Unreal assets are required for a complete handoff.
- Tested a copy of the Luna tide save with ordinary K entry on Grok, both audio layers, face and voice, declining the kiss, walking away and K during the toast. Also tested a lamp cutaway, the tide cutaway, both coffee options, stargazing without dancing, Backspace, reentry, and the early good night. Most runs use fixed frame timing. The real-time run is in Hotel/islaentry/lab.log. No Steam deployment, packaged build test or full campaign playthrough.
- To reproduce the voiced walkthrough in the Codex workspace, use `Hotel/voicedfilm` as the isolated UserDir with its own `lab.log`. Set `-SuitePreview -SuiteTide "-LabKeys=E@6,One@11.7,One@26.6,One@45,One@67" -benchmark -fps=24 -Seconds=74 "-LabShots=0.025" -LabShotsAfter=4 -LabUI -ResX=1280 -ResY=720`. Keep the decimal switch quoted in PowerShell. Run `python Hotel/encode_voiced.py` from the workspace. Fixed frame rate disables engine audio, so the encoder mixes the source clips at their logged cue frames with the Luna piano and tide. The earlier `An-Evening-with-Isla.mp4` predates this voice pass.
- Voice verification on 15 December 2026 passed all 11 cues in a rebuilt Development Editor. The Codex workspace script `Hotel/check_voice.py` checks the real-time logs in `Hotel/voicetide`, `Hotel/voicelamp` and `Hotel/voicekey` for the expected sequence, face=1 and audio=1. Key used an isolated copy of the pre-dinner pier save via K on Grok. Lamp included L twice during speech and Backspace during a repeated coffee. Tide included the full dance. These tests used a muted output device. The decoded 70-second preview and all-branch MP3 were checked separately. No package or Steam release.
