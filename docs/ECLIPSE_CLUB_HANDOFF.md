# Eclipse • December 14, 2026

Local UE 5.7 work in sibelius-game on top of 2.14.0. No publishing or Steam work. The previous packaged executable in builds is unchanged. Use the source project in -game or the launchers in C:/Users/wpark/Documents/Codex/2026-12-11/i/outputs. Play-Eclipse.cmd starts inside. Play-Waterfront.cmd starts at the pier. Both use separate preview profiles.

## The walk
Talk to Isla on the pier. Go west to the forest gate. Use E. Follow the poplar road toward the house for roughly 65 meters. Turn left at the lights, go up the carpet and use E on the double doors. The club is optional. Continue down the road for the original house, intro and powers. The old waterfront marquee is now Luna Cafe scenery. The arena remains future work.

## In the room
Page Up or Page Down changes the troupe's dance. K starts a 32 beat round. Press K or L as the matching letters cross the gold line. H toggles the display. E at the back doors or Home returns to the forest outside Eclipse. Scores are per visit.

## Layout and rebuild
- Source/SibeliusGame/EclipseClub.cpp owns forest streaming, site transform, entrance, dancing cast, audio, moving lights and beat game. SibeliusGameGameMode consumes FromEclipse. Keep that arrival aligned with the landing.
- The grove is an additive level at 5049,29549,-1250 yaw -123.43 on L_Forest. The original forest asset remains untouched. Only the running game's local instance data changes.
- Content/Maps/Eclipse contains both maps, procedural materials and FirstLight, a 120 BPM original 64 second loop. Config/DefaultGame.ini includes the maps and content for the next cook. Keep the local content with the project when transferring. Paid forest and waterfront content may be gitignored.
- Tools/Scripts/Eclipse has generation scripts. score.py requires numpy in a normal Python installation. Generate FirstLight.wav before palette.py. Run palette.py in UnrealEditor-Cmd with -run=pythonscript -script=<absolute path> -nullrhi -AllowCommandletAudio -AudioMixer -unattended. Then room.py and grove.py in the same way, with -nosound instead of audio switches. The room and grove generators replace their tagged actors. Copy the maps before manual art changes. Do not rebuild the forest.
- Original waterfront backup and test logs in C:/Users/wpark/Documents/Codex/2026-12-11/i/EclipseClub. Use Tools/Scripts/Waterfront/walk.py for future regeneration. The one-time rebrand script already ran.

## Test notes
- Rebuilt SibeliusGameEditor Win64 Development with the installed UE 5.7. Ran offscreen -game with isolated UserDir folders, never on the live player save. This is an editor development preview. No clean Shipping cook or Steam upload.
- The forest test started in the road facing the club. W up the ramp then E reached the interior. Home brought the player out to the carpet looking toward the house sign. The left turn at the far end of the carpet continues up the road. This was a targeted test of the forest section.
- First dance now House. Isla, Elise and Aisling share the selected sequence. Nyra uses a separate looping move on the riser. 54 sequences registered. We tested switching dances but have not visually checked every clip for foot sliding, collisions or excursion from the floor. They now wear the Eclipse wrestling colours. No new crowd, lipsync, arena entrance, quest lock or save schema.
- The project logs pre-existing Etherion EDBase initialization and MM_Film_Footage_BG_01a material warnings. No changes to those plugins or film assets. The forest can take a while to load in editor play and renderer warnings may show during warm-up.
- The water and forest story can still be played without visiting Eclipse. Next design choice is where the onward road should branch to the wrestling venue. Preserve the original forest house, theatre and existing powers.
- Final run with audio rendering enabled and output muted confirmed the 64 second looping track had a live audio component inside and outside. Scripted K/L presses scored 3200/3200. E at the marked rear doors returned the player to the correct landing. Home was checked independently.
- Verified the waterfront spawn and used a test jump to its west gate. E led to the existing poplar road. Eclipse is visible ahead on the left on arrival. Follow the curve toward the lights. Holding W without steering cuts into the verge.
- Eclipse-Club.mp4 in outputs is a 14 second 1080p edit of real offscreen Unreal frames with HUD and loading screen omitted. The soundtrack is an excerpt of the same original track mixed into the edit. Eclipse-Forest.png shows the turn from the normal forest arrival. Eclipse-Rhythm.png shows the timing game.

## Shared wardrobe • 14 December 2026

The local UE 5.7 project uses the original /Game/Genesis/M_WrestleKit overlay across game worlds. WardrobeSubsystem.cpp matches the five agents by body asset, including the separate KaiaIntro mesh. Isla, Kaia and Elise have teal with gold trim. Nyra and Aisling have crimson with gold trim. WrestleEclipse.cpp still assigns opposing colours by slot at the mat. The match reuses the same overlay. Keep Genesis in the cook. The original material, textures and MetaHuman blueprints are untouched. Waterfront.cpp adds a soft local light to the pier greeting.

Tested the waterfront, the office, Eclipse, the intro and the wrestling lab. Pair 5 checks two teal agents against each other. The overlay covers the baked body fabric, with gray accents still visible on the shoulder straps. Previous video captures predate this change. See Isla-Waterfront.png and Eclipse-Costumes.png in the outputs folder for updated views. Rebuild the editor target after changing C++. The launchers read the project directly. Steam and the earlier packaged executable are unchanged.

## Forest evening

See [Forest evening](FOREST_EVENING_HANDOFF.md) for the updated road, sky and approach to the house. Earlier video and stills show the old daytime lighting.
