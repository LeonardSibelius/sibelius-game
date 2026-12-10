# build_forest_house.py - the house in the forest (Walt, 2026-12-10: "a house in the forest that you
# can do E when you approach it and you are taken to the Sibelius living room ... use the house
# exterior from whatever kit we made the Sibelius game from"). The living room is House Furniture;
# its demo has a whole house. This lifts that house (walls, roofs, porch, doors, windows, the
# furniture inside, its lamps) out of a copy of the demo into /Game/Maps/Forest/L_ForestHouse, and
# streams it into L_Forest a short walk from the start, front door facing the start, on the ground,
# with the forest's plants cleared from where it stands.
#
# Run after build_forest_map.py. Idempotent.
import math
import unreal

SRC = "/Game/HouseFurniture/Maps/Demo_01_Lumen"
TMP = "/Game/Maps/Forest/L_HouseSrc_tmp"
HOUSE = "/Game/Maps/Forest/L_ForestHouse"
FOREST = "/Game/Maps/L_Forest"
OUT = "C:/Users/wpark/projects/sibelius-game/Saved/forest_house.txt"
# The demo is a little street: houses with outside doors at x -3841, -2151/-1996 and -343. Only
# the middle one, the tall cream house (Walt: "a house in the forest"), is kept.
X0, X1, Y0, Y1 = -3200.0, -800.0, 8300.0, 13800.0
SKIP = ("Sky", "PostProcess", "Lightmass", "Landscape", "HeightFog", "DirectionalLight", "Road", "SideWalk",
        "WorldSettings", "Brush", "GameMode", "PlayerStart", "Atmosphere", "Volume", "Fence")
AHEAD_M, ASIDE_M = 40.0, 20.0     # from the start: along the road, then to its side
CLEAR_MARGIN = 500.0              # plants cleared this far round the house (cm)
log = []
eal = unreal.EditorAssetLibrary

def turn(v, yaw_deg, back=False):
    # v turned about Z by the yaw (UE: +yaw turns X toward Y); back=True undoes it.
    a = math.radians(-yaw_deg if back else yaw_deg)
    return unreal.Vector(v.x * math.cos(a) - v.y * math.sin(a), v.x * math.sin(a) + v.y * math.cos(a), v.z)

def trace_z(world, x, y, z_hint):
    h = unreal.SystemLibrary.line_trace_single(world, unreal.Vector(x, y, z_hint + 20000.0), unreal.Vector(x, y, z_hint - 20000.0),
                                               unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [], unreal.DrawDebugTrace.NONE, True)
    return h.to_tuple()[4].z if h else None

# 1. The house level: a copy of the whole demo with everything but the house deleted (moving
# actors between levels does nothing in a windowless editor - the level came out empty twice).
for p in (TMP, HOUSE):
    if eal.does_asset_exist(p):
        eal.delete_asset(p)
eal.duplicate_asset(SRC, HOUSE)
world = unreal.EditorLoadingAndSavingUtils.load_map(HOUSE)
kept, gone, lo, hi = 0, 0, None, None
door_floor = None
for a in unreal.EditorLevelLibrary.get_all_level_actors():
    c = a.get_class().get_name()
    if c == "WorldSettings":
        continue
    o, e = a.get_actor_bounds(False)
    flat_ground = e.z < 60.0 and (e.x > 1200.0 or e.y > 1200.0)   # the demo's ground and paving: a dark trench in the forest
    # One house's parts are small and near its floor; a few demo pieces reach 27 m down and 33 m up,
    # which lifted the whole house into the sky when its "foundation" was measured from them.
    sized = e.x <= 1200 and e.y <= 1200 and e.z <= 1200 and -800 <= o.z <= 2500
    keep = (not any(k in c for k in SKIP)) and not flat_ground and sized and X0 <= o.x <= X1 and Y0 <= o.y <= Y1
    if not keep:
        unreal.EditorLevelLibrary.destroy_actor(a)
        gone += 1
        continue
    kept += 1
    if "Door_Outside_B" in c:
        door_floor = o.z - e.z   # the front door's threshold: the ground the house stands on
    mn, mx = o - e, o + e
    lo = mn if lo is None else unreal.Vector(min(lo.x, mn.x), min(lo.y, mn.y), min(lo.z, mn.z))
    hi = mx if hi is None else unreal.Vector(max(hi.x, mx.x), max(hi.y, mx.y), max(hi.z, mx.z))
unreal.EditorLoadingAndSavingUtils.save_current_level()
log.append(f"made {HOUSE}: kept {kept}, deleted {gone}, bounds {lo} .. {hi}")

# The house in its own space: centre on the ground, front (the side with the doors, -Y) toward the start.
# Its ground: the front door's threshold (a cellar 10 m down, then stray pieces, put the "bottom"
# far below the floor and the house floated).
hc = unreal.Vector((lo.x + hi.x) * 0.5, (lo.y + hi.y) * 0.5, door_floor if door_floor is not None else 0.0)
log.append(f"front door threshold z {door_floor}")
half = unreal.Vector((hi.x - lo.x) * 0.5, (hi.y - lo.y) * 0.5, 0.0)

# 2. Into the forest.
world = unreal.EditorLoadingAndSavingUtils.load_map(FOREST)
actors = unreal.EditorLevelLibrary.get_all_level_actors()
for lvl in list(unreal.EditorLevelUtils.get_levels(world)):
    if "L_ForestHouse" in lvl.get_path_name():
        unreal.EditorLevelUtils.remove_level_from_world(lvl)   # first: the ground traces hit its roof
actors = [a for a in unreal.EditorLevelLibrary.get_all_level_actors() if a is not None]
ps = next(a for a in actors if isinstance(a, unreal.PlayerStart))
s_loc, s_yaw = ps.get_actor_location(), ps.get_actor_rotation().yaw
fwd = unreal.Vector(math.cos(math.radians(s_yaw)), math.sin(math.radians(s_yaw)), 0.0)
side = unreal.Vector(-fwd.y, fwd.x, 0.0)
spot = s_loc + fwd * (AHEAD_M * 100.0) + side * (ASIDE_M * 100.0)
to_start = unreal.Vector(s_loc.x - spot.x, s_loc.y - spot.y, 0.0)
yaw = math.degrees(math.atan2(to_start.x, -to_start.y))   # turns the house's -Y (front) toward the start
rot = unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw)   # (Python takes roll, pitch, yaw - positional put 72 into pitch and buried it)
# The ground under the house: sampled at its corners and middle; it sits on the highest so it never sinks.
zs = []
for fx, fy in ((-1, -1), (1, -1), (-1, 1), (1, 1), (0, 0)):
    corner = spot + turn(unreal.Vector(half.x * fx, half.y * fy, 0.0), yaw)
    z = trace_z(world, corner.x, corner.y, s_loc.z)
    if z is not None:
        zs.append(z)
ground = min(zs) if zs else s_loc.z - 120.0   # the lowest: the foundation never floats (higher ground just covers it)
log.append(f"house spot {spot}, yaw {yaw:.0f}, ground samples {[round(z) for z in zs]} -> {ground:.0f}")
loc = unreal.Vector(spot.x, spot.y, ground) - turn(hc, yaw)
xf = unreal.Transform(loc, rot, unreal.Vector(1.0, 1.0, 1.0))
unreal.EditorLevelUtils.add_level_to_world_with_transform(world, HOUSE, unreal.LevelStreamingAlwaysLoaded, xf)

# 3. Clear the plants where it stands.
corners = [spot + turn(unreal.Vector(half.x * fx + CLEAR_MARGIN * fx, half.y * fy + CLEAR_MARGIN * fy, 0.0), yaw)
           for fx, fy in ((-1, -1), (1, -1), (-1, 1), (1, 1))]
bmin = unreal.Vector(min(c.x for c in corners), min(c.y for c in corners), ground - 3000.0)
bmax = unreal.Vector(max(c.x for c in corners), max(c.y for c in corners), ground + 6000.0)
box = unreal.Box(bmin, bmax)
removed = 0
for a in actors:
    if a is None or "L_ForestHouse" in a.get_path_name():
        continue   # gone with an old house level, or the house itself
    for comp in a.get_components_by_class(unreal.InstancedStaticMeshComponent):
        try:
            idx = comp.get_instances_overlapping_box(box, True)
        except Exception:
            idx = []
        if idx:
            # Only those whose own spot is inside the footprint (the box test also catches big crowns).
            keep_out = []
            for i in idx:
                t = comp.get_instance_transform(i, True)
                p = t.translation
                local = turn(unreal.Vector(p.x - spot.x, p.y - spot.y, 0.0), yaw, back=True)
                if abs(local.x) <= half.x + CLEAR_MARGIN and abs(local.y) <= half.y + CLEAR_MARGIN:
                    keep_out.append(i)
            if keep_out:
                comp.remove_instances(sorted(keep_out, reverse=True))
                removed += len(keep_out)
log.append(f"plants cleared: {removed}")
unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
log.append("saved")
open(OUT, "w", encoding="utf-8").write(chr(10).join(str(x) for x in log))
