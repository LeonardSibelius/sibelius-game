# where_is_house.py - where the forest's house actually stands (debug, 2026-12-10).
import unreal
world = unreal.EditorLoadingAndSavingUtils.load_map("/Game/Maps/L_Forest")
out = []
for s in unreal.GameplayStatics.get_streaming_level(world, "L_ForestHouse"), :
    try:
        out.append(f"streaming {s} transform {s.get_editor_property('level_transform') if s else None}")
    except Exception as e:
        out.append(f"streaming ? {e}")
for a in unreal.EditorLevelLibrary.get_all_level_actors():
    if "Door_Outside" in a.get_class().get_name() or a.get_class().get_name() == "ForestHouseEntrance":
        out.append(f"{a.get_name()} at {a.get_actor_location()}")
ps = [a for a in unreal.EditorLevelLibrary.get_all_level_actors() if isinstance(a, unreal.PlayerStart)]
out.append(f"start {ps[0].get_actor_location() if ps else None}")
open("C:/Users/wpark/projects/sibelius-game/Saved/where_house.txt", "w").write(chr(10).join(out))
