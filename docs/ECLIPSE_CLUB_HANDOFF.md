# Eclipse • December 14, 2026

Local UE 5.7 work in sibelius-game on top of 2.14.0. No publishing or Steam work. The previous packaged executable in builds is unchanged. Use the source project in -game or the launchers in C:/Users/wpark/Documents/Codex/2026-12-11/i/outputs. Play-Eclipse.cmd starts inside. Play-Waterfront.cmd starts at the pier. Both use separate preview profiles.

## Deep house in Eclipse • December 14, 2026

Start with [Play-Eclipse.cmd](C:/Users/wpark/Documents/Codex/2026-12-11/i/outputs/Play-Eclipse.cmd). The music starts on its own. B opens the booth anywhere in the club between rounds. At the front of the DJ stage use E. Up and Down select a track, Enter cues it, and B closes the booth. Page Up and Page Down still change choreography independently. H hides the ordinary display. K begins a round.

The six 64-second masters play at 120 BPM. Each new track comes in eight seconds before the end, for a rotation of 5 minutes 36 seconds. Requests start on a free bar and blend over four seconds. A request during a transition waits for that transition to finish. Choosing the current title cues it again from the beginning. At the forest approach, gain and filter cutoff rise with proximity. Beyond about 33 meters the radio releases its buffers.

- Content/Data/EclipseDJ has all six PCM masters, about 74 MB. Include the folder on transfers. DefaultGame.ini already stages Data as loose files. Keep the five assets in Content/Maps/Eclipse/Deck with the maps.
- The five WSOS tracks are listed in the [publisher's manifest](https://wsos.app/media/music/LICENSES.json) under [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/). See Content/Data/EclipseDJ/CC0.json for individual URLs, hashes and edits. The sixth is the game's own First Light. The 72-second MP3 in outputs is an accelerated tour of the playlist with a manual cue every 12 seconds. The tracks themselves run at game tempo.
- Source/SibeliusGame/EclipseMix.h contains the stereo crossfader and sample clock. EclipseClub.cpp connects the persistent game instance radio, forest attenuation, stage input, HUD, groove, and material parameters. The fallback for a missing or malformed master is the original FirstLight asset. For muted automation use -nosound for a game-time simulation. Use -AudioMixer -muteaudio to test the real audio callback.
- For a rebuild, use a scratch copy of Tools/Scripts/Eclipse/mix.py with the original five m4a files, the publisher's LICENSES.json and FirstLight.wav from score.py. Run with numpy, scipy and ffmpeg on PATH. Copy the resulting EclipseDJ directory under Content/Data. Run deck_lights.py via the Unreal Python commandlet after palette.py only if regenerating shader assets. Leave the originals intact. Check those assets and loose WAVs when testing the next packaged build.

UE 5.7 Win64 Development Editor built. The live mixer test (output muted) cued Cobalt Hallway from B and finished the blend at 8 seconds. In the forest run, the filter opened from 265 to 627 Hz, then E loaded Eclipse with the track already at 11.54 s. A second simulated-clock run opened the on-stage booth with E, scored hits, and mixed automatically at 56–64 seconds. The standalone C++ test exercised the full six-track cycle and a request during a blend. No sample reached the limiter in the sampler. See [booth screenshot](C:/Users/wpark/Documents/Codex/2026-12-11/i/outputs/Eclipse-DJ.png) and [music sampler](C:/Users/wpark/Documents/Codex/2026-12-11/i/outputs/Eclipse-Deep-House.mp3). Listen on real speakers for device latency and confirm final sound balance on the next playthrough. No new Steam package. Separate forest log warning about Scorpio Theatre material MM_Film_Footage_BG_01a on SM6. This is outside Eclipse and remains unchanged.

## The walk
Talk to Isla on the pier. Go west to the forest gate. Use E. Follow the poplar road toward the house for roughly 65 meters. Turn left at the lights, go up the carpet and use E on the double doors. The club is optional. Continue down the road for the original house, intro and powers. The old waterfront marquee is now Luna Cafe scenery. Follow the Crown Arena sign for wrestling. See CROWN_ARENA_HANDOFF.md.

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
