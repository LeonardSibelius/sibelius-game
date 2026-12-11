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
YARD_Z = -30.0                    # the demo's ground: floor 60 cm, walls' foot -59 cm
FLOOR_UP, WALL_DOWN = 90.0, 29.0  # floor above the yard; walls below it
CLEAR_MARGIN = 500.0
# The game starts here (Walt, 2026-12-10: "make the player start closer to the house ... sees the house
# clearly at start"): this far out from the front door, facing it, down a lane cleared of trees.
START_OUT = 2000.0
LANE_NEAR, LANE_FAR = 250.0, 700.0   # the lane's half-width at the start and at the house (8.4 m wide)
LANE_TALL_CM = 150.0                 # in the lane, anything taller goes
START_CLEAR, START_TALL_CM = 400.0, 50.0   # round the start, anything taller than this (no fern in the face)              # trees and bushes cleared this far round the house (cm)
SMALL_MARGIN = 40.0               # grass, ferns, flowers: right up to the walls (Walt, 2026-12-10: "polish" - the
                                  # 5 m margin for everything left a bare dirt yard round the house)
TALL_CM = 250.0                   # a plant this tall or more is a tree or bush
STEP_OUT, STEP_HALF = 550.0, 160.0   # the doorstep kept clear: this far out from the door, this wide each side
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
door_loc = None
for a in unreal.EditorLevelLibrary.get_all_level_actors():
    c = a.get_class().get_name()
    if c == "WorldSettings":
        continue
    o, e = a.get_actor_bounds(False)
    flat_ground = e.z < 60.0 and (e.x > 1200.0 or e.y > 1200.0)   # the demo's ground and paving: a dark trench in the forest
    # One house's parts are small and near its floor; a few demo pieces reach 27 m down and 33 m up,
    # which lifted the whole house into the sky when its "foundation" was measured from them.
    sized = e.x <= 1200 and e.y <= 1200 and e.z <= 1200 and -800 <= o.z <= 2500
    meshes = " ".join(m.static_mesh.get_name() for m in a.get_components_by_class(unreal.StaticMeshComponent) if m.static_mesh)
    # Not the demo's car (Walt, 2026-12-10: "the car is sunk into the ground") nor its yard fence: a house
    # alone in the woods, nothing to sit wrongly on the hills round it.
    # Nor its lawn tiles and driveway (SM_Road_02, SM_DriveWay_01): flat sheets at the yard's height that
    # float over a hollow or cut into a rise.
    flat_yard = e.z < 5.0 and o.z < 20.0 and (e.x > 100.0 or e.y > 100.0)
    yard_thing = ("SM_Car_" in meshes or "Fence" in meshes or "SM_Road" in meshes or "DriveWay" in meshes
                  or "SideWalk" in meshes or "Hedge" in meshes or flat_yard or a.get_actor_label().startswith("Car"))
    keep = (not any(k in c for k in SKIP)) and not flat_ground and sized and not yard_thing and X0 <= o.x <= X1 and Y0 <= o.y <= Y1
    if not keep:
        unreal.EditorLevelLibrary.destroy_actor(a)
        gone += 1
        continue
    kept += 1
    if "Door_Outside_B" in c:
        door_floor = o.z - e.z   # the front door's threshold: the ground the house stands on
        door_loc = o
    mn, mx = o - e, o + e
    lo = mn if lo is None else unreal.Vector(min(lo.x, mn.x), min(lo.y, mn.y), min(lo.z, mn.z))
    hi = mx if hi is None else unreal.Vector(max(hi.x, mx.x), max(hi.y, mx.y), max(hi.z, mx.z))
unreal.EditorLoadingAndSavingUtils.save_current_level()
log.append(f"made {HOUSE}: kept {kept}, deleted {gone}, bounds {lo} .. {hi}")

# The house in its own space: centre on the ground, front (the side with the doors, -Y) toward the start.
# Its ground: the front door's threshold (a cellar 10 m down, then stray pieces, put the "bottom"
# far below the floor and the house floated).
# Its ground: the demo's YARD (Walt, 2026-12-10: "the house is sunk into the ground ... the living room
# floor is dirt and grass"). The floor (z 60) stands 90 cm above the yard (z -30: the porch steps' foot,
# the plants' roots); the walls reach 29 cm below it. Setting the floor on the ground buried it all.
hc = unreal.Vector((lo.x + hi.x) * 0.5, (lo.y + hi.y) * 0.5, YARD_Z)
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
# The plot is chosen from the ROAD start (build_forest_map.py); this script then moves the start up to the
# house and notes the road spot on it, so a second run still searches from the road.
for t in ps.get_editor_property("tags"):
    if str(t).startswith("Road:"):
        rx, ry, rz, ryaw = (float(v) for v in str(t)[5:].split(","))
        s_loc, s_yaw = unreal.Vector(rx, ry, rz), ryaw
road_tag = unreal.Name(f"Road:{s_loc.x:.1f},{s_loc.y:.1f},{s_loc.z:.1f},{s_yaw:.2f}")
fwd = unreal.Vector(math.cos(math.radians(s_yaw)), math.sin(math.radians(s_yaw)), 0.0)
side = unreal.Vector(-fwd.y, fwd.x, 0.0)
# Turn it so the front door's outward side faces the start (the door is off the house's middle).
out_local = unreal.Vector(door_loc.x - hc.x, door_loc.y - hc.y, 0.0) if door_loc else unreal.Vector(0.0, -1.0, 0.0)
door_xy = unreal.Vector(door_loc.x - hc.x, door_loc.y - hc.y, 0.0) if door_loc else unreal.Vector(0.0, -half.y, 0.0)
ol = math.hypot(out_local.x, out_local.y) or 1.0
step_local = unreal.Vector(door_xy.x + out_local.x / ol * 400.0, door_xy.y + out_local.y / ol * 400.0, 0.0)   # the porch steps' foot
# The ground only: trees and plants are ignored by the traces (one stood under the door and lifted it).
not_ground = [a for a in actors if not isinstance(a, unreal.LandscapeProxy)]

def ground_z(x, y):
    h = unreal.SystemLibrary.line_trace_single(world, unreal.Vector(x, y, s_loc.z + 20000.0), unreal.Vector(x, y, s_loc.z - 20000.0),
                                               unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, not_ground, unreal.DrawDebugTrace.NONE, True)
    return h.to_tuple()[4].z if h else None

# The flattest plot near the road (Walt, 2026-12-10: the first plot's slope buried the front door under
# a hill): every spot 25-70 m ahead and 16-40 m to either side, scored by how far its ground rises and
# falls under the house; the nearer the first plot (40 ahead, 20 aside) the better on a near-tie.
best = None
for ahead in range(20, 151, 10):
    for aside in (16, 24, 32, 40, 48, 56, -16, -24, -32, -40, -48, -56):
        sp = s_loc + fwd * (ahead * 100.0) + side * (aside * 100.0)
        ts = unreal.Vector(s_loc.x - sp.x, s_loc.y - sp.y, 0.0)
        yw = math.degrees(math.atan2(ts.y, ts.x) - math.atan2(out_local.y, out_local.x))
        zs = []
        for fx in (-1.0, -0.5, 0.0, 0.5, 1.0):
            for fy in (-1.0, -0.5, 0.0, 0.5, 1.0):
                c = sp + turn(unreal.Vector(half.x * fx, half.y * fy, 0.0), yw)
                z = ground_z(c.x, c.y)
                if z is not None:
                    zs.append(z)
        stp = sp + turn(step_local, yw)
        zstep = ground_z(stp.x, stp.y)
        if len(zs) < 25 or zstep is None:
            continue
        # The yard height: the steps' foot on the ground if it can be, but the floor 10 cm over the
        # highest ground under the house and the walls' foot no higher than its lowest.
        lo_ok, hi_ok = max(zs) - (FLOOR_UP - 10.0), min(zs) + WALL_DOWN
        fits = lo_ok <= hi_ok
        ref = min(max(zstep, lo_ok), hi_ok) if fits else lo_ok
        score = (0.0 if fits else 1000.0 + (lo_ok - hi_ok)) + (max(zs) - min(zs)) + 2.0 * abs(ref - zstep)             + 1.0 * math.hypot(ahead - AHEAD_M, aside - ASIDE_M)
        if best is None or score < best[0]:
            best = (score, sp, yw, ref, zs, ahead, aside, zstep, fits)
score, spot, yaw, ground, zs, ahead, aside, zstep, fits = best
rot = unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw)   # (Python takes roll, pitch, yaw - positional put 72 into pitch and buried it)
log.append(f"house spot {spot} ({ahead} m ahead, {aside} m aside), yaw {yaw:.0f}, ground under it {round(min(zs))}..{round(max(zs))}, "
           f"steps' foot ground {zstep:.0f}, yard set at {ground:.0f} (floor {ground + FLOOR_UP:.0f}), fits {fits}")
loc = unreal.Vector(spot.x, spot.y, ground) - turn(hc, yaw)
xf = unreal.Transform(loc, rot, unreal.Vector(1.0, 1.0, 1.0))
unreal.EditorLevelUtils.add_level_to_world_with_transform(world, HOUSE, unreal.LevelStreamingAlwaysLoaded, xf)

# The way in: the E-spot on the front doorstep (AForestHouseEntrance), facing out.
for a in unreal.EditorLevelLibrary.get_all_level_actors():
    if a is not None and a.get_class().get_name() == "ForestHouseEntrance":
        unreal.EditorLevelLibrary.destroy_actor(a)
gz = None   # the start's ground, once moved
entrance_cls = unreal.load_class(None, "/Script/SibeliusGame.ForestHouseEntrance")
if door_loc and entrance_cls:
    door_w = loc + turn(unreal.Vector(door_loc.x, door_loc.y, door_floor), yaw)
    out_w = turn(out_local, yaw)
    n = math.hypot(out_w.x, out_w.y) or 1.0
    # The actor stands where Home arrives, 2 m out, facing the forest; its [E] box reaches back to the door.
    at = unreal.Vector(door_w.x + out_w.x / n * 200.0, door_w.y + out_w.y / n * 200.0, door_w.z + 100.0)
    ent = unreal.EditorLevelLibrary.spawn_actor_from_class(entrance_cls, at, unreal.Rotator(roll=0.0, pitch=0.0, yaw=math.degrees(math.atan2(out_w.y, out_w.x))))
    log.append(f"entrance at {at} (door {door_w})")
    lab = unreal.Vector(at.x + out_w.x / n * 300.0, at.y + out_w.y / n * 300.0, zstep + 120.0)
    log.append(f"LAB -LabAt={lab.x:.0f},{lab.y:.0f},{lab.z:.0f} -LabAim={math.degrees(math.atan2(-out_w.y, -out_w.x)):.0f},-5")
    # The start: 20 m out from the door on the ground, facing the house.
    start_xy = unreal.Vector(door_w.x + out_w.x / n * START_OUT, door_w.y + out_w.y / n * START_OUT, 0.0)
    gz = ground_z(start_xy.x, start_xy.y)
    face = math.degrees(math.atan2(-out_w.y, -out_w.x))
    if gz is not None:
        ps.set_actor_location_and_rotation(unreal.Vector(start_xy.x, start_xy.y, gz + 100.0),
                                           unreal.Rotator(roll=0.0, pitch=0.0, yaw=face), False, True)
        ps.set_editor_property("tags", [road_tag])
        lane_from, lane_to = start_xy, unreal.Vector(door_w.x, door_w.y, 0.0)
        log.append(f"start moved to {start_xy.x:.0f},{start_xy.y:.0f},{gz + 100.0:.0f} facing {face:.0f} (road start was {s_loc})")

# 3. Clear the plants where it stands.
corners = [spot + turn(unreal.Vector(half.x * fx + CLEAR_MARGIN * fx, half.y * fy + CLEAR_MARGIN * fy, 0.0), yaw)
           for fx, fy in ((-1, -1), (1, -1), (-1, 1), (1, 1))]
bmin = unreal.Vector(min(c.x for c in corners), min(c.y for c in corners), ground - 3000.0)
bmax = unreal.Vector(max(c.x for c in corners), max(c.y for c in corners), ground + 6000.0)
box = unreal.Box(bmin, bmax)
removed = 0
tall_n = 0
lane_n = 0
if door_loc and gz is not None:
    lane_u = unreal.Vector(lane_to.x - lane_from.x, lane_to.y - lane_from.y, 0.0)
    lane_len = math.hypot(lane_u.x, lane_u.y) or 1.0
    lane_box = unreal.Box(unreal.Vector(min(lane_from.x, lane_to.x) - 1500.0, min(lane_from.y, lane_to.y) - 1500.0, ground - 3000.0),
                          unreal.Vector(max(lane_from.x, lane_to.x) + 1500.0, max(lane_from.y, lane_to.y) + 1500.0, ground + 6000.0))
    box = unreal.Box(unreal.Vector(min(bmin.x, lane_box.min.x), min(bmin.y, lane_box.min.y), bmin.z),
                     unreal.Vector(max(bmax.x, lane_box.max.x), max(bmax.y, lane_box.max.y), bmax.z))

def in_view(p, h):
    """In the lane from the start to the house and tall enough to hide it, or close round the start."""
    if not (door_loc and gz is not None):
        return False
    dx, dy = p.x - lane_from.x, p.y - lane_from.y
    if math.hypot(dx, dy) <= START_CLEAR and h >= START_TALL_CM:
        return True
    along = (dx * lane_u.x + dy * lane_u.y) / lane_len
    across = abs(dx * lane_u.y - dy * lane_u.x) / lane_len
    if along < -300.0 or along > lane_len:
        return False
    return h >= LANE_TALL_CM and across <= LANE_NEAR + (LANE_FAR - LANE_NEAR) * max(0.0, along) / lane_len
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
            mesh = comp.static_mesh
            mesh_h = mesh.get_bounds().box_extent.z * 2.0 if mesh else 0.0
            for i in idx:
                t = comp.get_instance_transform(i, True)
                p = t.translation
                local = turn(unreal.Vector(p.x - spot.x, p.y - spot.y, 0.0), yaw, back=True)
                tall = mesh_h * t.scale3d.z >= TALL_CM
                m = CLEAR_MARGIN if tall else SMALL_MARGIN
                on_step = False
                if door_loc:
                    rel = unreal.Vector(local.x - door_xy.x, local.y - door_xy.y, 0.0)
                    along = (rel.x * out_local.x + rel.y * out_local.y) / ol
                    across = abs(rel.x * out_local.y - rel.y * out_local.x) / ol
                    on_step = -50.0 <= along <= STEP_OUT and across <= STEP_HALF
                if (abs(local.x) <= half.x + m and abs(local.y) <= half.y + m) or on_step:
                    keep_out.append(i)
                    tall_n += 1 if tall else 0
                elif in_view(p, mesh_h * t.scale3d.z):
                    keep_out.append(i)
                    lane_n += 1
            if keep_out:
                comp.remove_instances(sorted(keep_out, reverse=True))
                removed += len(keep_out)
log.append(f"plants cleared: {removed} ({tall_n} trees and bushes; {lane_n} between the start and the house)")
unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
log.append("saved")
open(OUT, "w", encoding="utf-8").write(chr(10).join(str(x) for x in log))
