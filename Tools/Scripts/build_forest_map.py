# build_forest_map.py - the forest hub's level (Walt, 2026-12-10: "I want the game to start in the
# forest"). /Game/Maps/L_Forest is a copy of the EasyBiomes poplar demo (1 km x 1 km landscape,
# ~1.4 million plants already generated and saved in it - nothing grows at runtime), with a
# PlayerStart on the ground near the middle and the game's own first-person game mode.
#
# Idempotent: re-run makes L_Forest afresh from the demo.
# Run: UnrealEditor-Cmd.exe <uproject> -run=pythonscript -script="<this file>" -unattended -nosplash
import math
import unreal

SRC = "/Game/EasyBiomes/Maps/EZ_Poplar_Demo_01"
DST = "/Game/Maps/L_Forest"
GAMEMODE = "/Game/FirstPerson/Blueprints/BP_FirstPersonGameMode.BP_FirstPersonGameMode_C"
OUT = "C:/Users/wpark/projects/sibelius-game/Saved/forest_build.txt"
log = []

eal = unreal.EditorAssetLibrary
if eal.does_asset_exist(DST):
    eal.delete_asset(DST)
ok = eal.duplicate_asset(SRC, DST) is not None
log.append(f"duplicated {SRC} -> {DST}: {ok}")

world = unreal.EditorLoadingAndSavingUtils.load_map(DST)
actors = unreal.EditorLevelLibrary.get_all_level_actors()

# The middle of the landscape, and the ground there (a trace down from high above).
land = next((a for a in actors if isinstance(a, unreal.Landscape)), None)
centre, extent = land.get_actor_bounds(False) if land else (unreal.Vector(0, 0, 0), unreal.Vector(0, 0, 0))
start = unreal.Vector(centre.x, centre.y, centre.z + extent.z + 5000.0)
end = unreal.Vector(centre.x, centre.y, centre.z - extent.z - 5000.0)
hit = unreal.SystemLibrary.line_trace_single(world, start, end, unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [], unreal.DrawDebugTrace.NONE, True)
ground = hit.to_tuple()[4] if hit else None
z = (ground.z if ground else centre.z) + 120.0
log.append(f"landscape centre {centre}, ground hit {ground is not None}, start z {z:.0f}")

# Better: on one of the kit's roads (they are kept clear of plants), facing along it. The middle
# of the landscape put the first look in a bush (2026-12-10).
start_at, start_yaw = unreal.Vector(centre.x, centre.y, z), 0.0
roads = [a for a in actors if "Road" in a.get_class().get_name()]
best = None
for r in roads:
    for sp in r.get_components_by_class(unreal.SplineComponent):
        length = sp.get_spline_length()
        if length > 3000.0 and (best is None or length > best[1]):
            best = (sp, length)
if best:
    sp, length = best
    p = sp.get_location_at_distance_along_spline(length * 0.5, unreal.SplineCoordinateSpace.WORLD)
    d = sp.get_direction_at_distance_along_spline(length * 0.5, unreal.SplineCoordinateSpace.WORLD)
    h = unreal.SystemLibrary.line_trace_single(world, unreal.Vector(p.x, p.y, p.z + 5000.0), unreal.Vector(p.x, p.y, p.z - 5000.0),
                                               unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [], unreal.DrawDebugTrace.NONE, True)
    gz = h.to_tuple()[4].z if h else p.z
    start_at, start_yaw = unreal.Vector(p.x, p.y, gz + 120.0), math.degrees(math.atan2(d.y, d.x))
    log.append(f"start on road {sp.get_owner().get_name()} ({length/100:.0f} m long) at {start_at}, yaw {start_yaw:.0f}")
for a in actors:
    if isinstance(a, unreal.PlayerStart):
        unreal.EditorLevelLibrary.destroy_actor(a)
ps = unreal.EditorLevelLibrary.spawn_actor_from_class(unreal.PlayerStart, start_at, unreal.Rotator(0, 0, start_yaw))
log.append(f"player start at {ps.get_actor_location()}")

ws = world.get_world_settings()
gm = unreal.load_class(None, GAMEMODE)
ws.set_editor_property("default_game_mode", gm)
log.append(f"game mode override: {gm}")

# Which streamed sublevels (the kit's lighting) come with it.
try:
    for lvl in unreal.EditorLevelUtils.get_levels(world):
        log.append(f"level: {lvl.get_path_name()}")
except Exception as e:
    log.append(f"levels: ? {e}")

unreal.EditorLoadingAndSavingUtils.save_current_level()
log.append("saved")
with open(OUT, "w", encoding="utf-8") as f:
    f.write("\n".join(str(x) for x in log))
