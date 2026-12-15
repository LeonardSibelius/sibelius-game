**15 December 2026 update**  See [Luna Cafe dinner with Isla](LUNA_CAFE_HANDOFF.md) for the optional dinner at the clock tower after the pier greeting.

**14 December 2026 update**  See [Eclipse nightclub handoff](ECLIPSE_CLUB_HANDOFF.md) for the open forest club, current route, gameplay and testing. The earlier waterfront nightclub entrance described below is now Luna Cafe.

# First Light • Sibelius waterfront • 13 December 2026

Walt wants the Unreal game to open on a waterfront, then point toward a playable nightclub, wrestling arena, existing house and AI powers. Isla and the hotel key are ideas for the narrative. This first test is a standalone waterfront. Preserve the forest and all existing levels. The browser project is separate.

Open /Game/Developers/wpark/Waterfront/L_FirstLight in the existing SibeliusGame UE 5.7 project. Look under Developers with Show Developers Content on. This is a local generated map with no Steam deployment or default-map changes. No purchased content was downloaded. Keep generated levels and cached vendor data out of public repos.

Build scripts run with UnrealEditor-Cmd.exe against SibeliusGame.uproject using -run=pythonscript -script=<absolute script path> -unattended -nop4 -nosound -nullrhi. Close the editor or leave this generated level unloaded before rebuilding. Build only with saved inputs. survey.py reads Downtown West into street.json. bounds.py reads asset dimensions and material slots into bounds.json. harbor_materials.py creates the shaders. build_harbor.py uses quay.py, streets.py and landmarks.py. Rebuilds replace actors tagged SibeliusHarborGenerated and generated materials in that one developer folder. Do not edit those actors by hand without removing the tag. Retain Tools, paid pack folders and unrelated uncommitted changes in the main checkout.

## Play and continue

Launch C:\Users\wpark\Documents\Codex\2026-12-11\i\outputs\Play-Waterfront.cmd with the UE editor installed. The preview uses the project first-person game mode in a separate user directory under LocalAppData\SibeliusFirstLight. Mouse to look, WASD to walk. Start on the west pier. Face inland under the string lights and walk beneath SIBELIUS. Turn left at the quay. The red marquee below the clock tower marks the future nightclub. Exit the preview with Alt+F4. The first launch can take several minutes while local shaders and meshes build.

The copy of the scripts in Tools\Scripts\Waterfront is for the next Unreal session. Run Rebuild.ps1 there only for regeneration. It makes missing survey files locally and accepts -Survey and -Materials to explicitly rebuild them. Local detailed outputs, logs and reference frames are under C:\Users\wpark\Documents\Codex\2026-12-11\i\Waterfront. The .umap and 18 materials in Content\Developers\wpark\Waterfront are already saved and immediately usable. No C++ rebuild was needed.

## Map notes

Coordinates are in cm. X runs along the quay toward the clock. Y points inland. Pier spawn (-6450,-4470,105), yaw 35. Turn to yaw 90 to walk ashore. Cross the sign at Y -550, then follow X increasing at Y approximately 120. Exchange tower center (76,1520). Promenade length about 340 m. The five piers have collision guards. The source for the buildings was the positive-Y side of the Downtown West demo. VOL16 Boats supplies the hulls and sails. Additional assets include Elven Architecture rock and tower sections, Modular Houses, Alexandra palms from Scene Banquet, and House Furniture planks. The illuminated tower, lighthouse, docks, signs, festoons, sky, water and evening lighting are built locally. Clouds and ripples move. The boats are moored, the clock is decorative and shop interiors are scenery.

First Light is a visual and walkability test. No ferry ride, character encounter, club interior, arena, quest or world travel is active in this map yet. Next priorities are Walt's review of the arrival, a conversation and golden key beat with Unreal Isla on the pier and an actual nightclub door. Keep the current forest, house, guides and progression intact. The existing EDBase uninitialized property diagnostic also appears here. Do not mistake this for a clean packaged QA pass.

## Validation and next pass

UE 5.7 commandlet saved 5,455 actors. Offscreen first-person runs in private profiles tested W from the pier facing 90 degrees and a separate W test along the promenade starting at (-6120,122,105) yaw 0. Both reached the intended areas. Walk, east and pan are the test folders. The outputs folder has Play-Waterfront.cmd, Waterfront-Sunset.png, Waterfront-Promenade.png, Waterfront-Landing.png and the silent camera sweep Waterfront.mp4. No Steam packaging or release. Only the separate test level was built.

Fix before opening the club: in walk.py skip the k=5 snack cart near the club entrance. In streets.py skip loose flowers near X -2490 Y 280 on the paving. Test the whole journey after opening the door. Retain a clear pedestrian lane. Future sessions should use the project copy of the scripts as the source of truth.

## The story: Walt, 13 December 2026

The waterfront exists because Walt wants the game to open somewhere scenic instead of the drab living room. Isla meets the player on the pier and gives them a golden key. The key belongs to the Sibelius Hotel on planet Grok, which is already the end of the game: after Nyra's Grok speech and the closing cards, G reveals the hotel (see docs/SIBELIUS_HOTEL.md; GrokEndingSubsystem). The player has to carry the key through the whole game, all the way to Grok, and use it at the Sibelius Hotel to get the final reward of the game. Walt suggested "perhaps a kiss from Isla or something". The reward is not settled.

Gaps this leaves today: the hotel is architecture only, with no door that takes a key and no interior; the key still needs a way to be carried, saved and shown to the player for the whole game (the saved grants such as Grok.HotelGenerated are the likely place); and since 2.10.0 the game starts in the forest, so where the waterfront sits relative to the forest and the house is still Walt's call.
## Built: the game begins at the waterfront (13 December 2026)

Walt: "the forest has a long path to the house after the game begins at the waterfront. the player needs a hint from Isla that the way to Grok is through the house. Begin the game at the waterfront."

- L_FirstLight is the boot map and the editor's startup map (Config/DefaultEngine.ini) and is cooked (Config/DefaultGame.ini). The map is still generated from paid packs and is gitignored: back up Content/Developers/wpark/Waterfront to E:. Close the editor before Rebuild.ps1.
- Everything Walt sees on the pier is spawned by code at run time (Source/SibeliusGame/Waterfront.h/.cpp), so a Rebuild.ps1 run never wipes it: UWaterfrontSubsystem spawns Isla, the forest gate and a signpost.
- Isla stands on the main pier (-6250,-4000) facing the spawn, playing MM_Idle_MH (the mannequin idle retargeted by Tools/Scripts/retarget_idle_mh.py; the output folder is gitignored, so re-run the script on a fresh checkout). [E] runs four lines with subtitles: who she is, the golden key (saved grant Waterfront.GoldenKey), "keep it with you all the way to Grok", and the hint: "The way to Grok is through the Sibelius house. Follow the promenade west to the forest path. The house is at the end of it." A gold banner and a GOLDEN KEY line under [M] status follow. Talking again gives a short reminder.
- Her blueprint names a dance, which made the agent scan adopt her (her chat took [E]); the code clears it. Her capsule is wider than her talk box and blocked [E]; her body ignores the Visibility channel now. Her mesh faces +Y like every MetaHuman, so her yaw is corrected as in WrestlingMat.cpp. She wears her usual grey top and shorts (she has no outfit asset).
- A FOREST PATH gate stands at the promenade's west end (-22250,600) with poplars behind it; a signpost by the SIBELIUS arch points to it. [E] at the gate travels to L_Forest with the arrival tag FromWaterfront, which ChoosePlayerStart turns into a spot 860 m along the poplar road (-207,33339), about 280 m of path from the house. [E] at the house door goes to Kaia's intro and the living room, as before.
- Mrs. Hall's opening memo waits for the living room (not on the pier or in the forest). The [O] back-to-office hint and key do nothing on the waterfront.
- Objective lines: "Isla is waiting for you on the pier. [E] to talk to her." / "Go west along the promenade to the forest path." / in the forest "Follow the path to the house. [E] at its door goes inside."

Still to do: the hotel door on Grok that takes the key, and the reward. Not yet in a packaged build.

## Isla speaks (15 December 2026)

Walt: "I would like to have Isla give a little speech at the waterfront, just a greeting and offering a key for Sibelius hotel room." And on the first line: "There you are Walt. sorry, this is my memoir after all."

> There you are, Walt. I'm Isla. I've been waiting for you. This golden key is yours... it opens a room at the Sibelius Hotel, far from here, on a planet called Grok. Keep it with you, the whole way. And when you finally open that door... I'll be there.

- ElevenLabs, voice "Ivanna - Expressive, Articulate and Bold" (her office voice), Eleven v3, Natural: `[warm] [soft] ... [pause] ... [pause] [intimate] ...`. Source Tools/Audio/dancer_pier_isla.mp3, 21.0 s. Licence: docs/DANCER_VOICE.md.
- The assets dancer_pier_isla and dancer_pier_isla_face live in Content/Audio/Dancers (gitignored, always cooked). Remake both with Tools/Scripts/voice_to_face.py.
- [E] starts it: the camera comes in to head and shoulders, the HUD goes dark except for the captions, she turns until her face is on the camera, the key is granted as she says "This golden key is yours", and [E] again skips to the end (the key is still given). It plays once per visit to the pier; then the written directions and the gold banner follow. Without the recording the same words run as captions only.
- The caption times (Cues in Waterfront.cpp) were measured on this take. A new take needs new times.
- To try another clip in the shot in a non-Shipping build: -LabPierVoice=<asset name>.
