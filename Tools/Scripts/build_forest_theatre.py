# build_forest_theatre.py - the Scorpio Theatre in the forest (Walt, 2026-12-10: "yes, the theatre.
# let's put it close enough to the house that a player can find it easily by traveling a short
# distance"). The Meridian 1988 kit's building map (/Game/MERIDIAN, paid, gitignored) is the whole
# cinema - box office, lobby, popcorn, a 195-seat auditorium and its screen, projection booth upstairs -
# so it is copied whole into /Game/Maps/Forest/L_ForestTheatre with its front doors taken out (you walk
# straight in), and streamed into L_Forest out in front of the house: in the direction Home faces you
# on the porch, its marquee turned to the house, on the flattest ground there, with the plants cleared
# where it stands and the trees cleared between the porch and its doors.
#
# Run after build_forest_house.py (it finds the house's doorstep). Idempotent.
import math
import sys
import unreal

sys.path.insert(0, "C:/Users/wpark/projects/sibelius-game/Tools/Scripts")
import theatre_sign

SRC = "/Game/MERIDIAN/VOL2_ScorpioTheatre/Maps/BUILDINGS_Movie_Theatre_01a"
THEATRE = "/Game/Maps/Forest/L_ForestTheatre"
FOREST = "/Game/Maps/L_Forest"
OUT = "C:/Users/wpark/projects/sibelius-game/Saved/forest_theatre.txt"

# The building in its own space (kit units): front - marquee, box office, glass doors - toward -Y.
FOOT_X0, FOOT_X1, FOOT_Y0, FOOT_Y1 = -700.0, 500.0, -1200.0, 1200.0   # walls and the sidewalk round them
CENTRE = unreal.Vector(-100.0, 0.0, 0.0)
DOOR = unreal.Vector(-128.0, -993.0, 0.0)          # the front glass doors (SM_Door_Commercial_NN_06f)
OUTSIDE = unreal.Vector(-128.0, -1300.0, 0.0)      # under the marquee, on the street side
FLOOR_Z, FOOT_Z = 64.0, -21.0                      # its floor; its lowest piece (the sidewalk's foot)

# Where: this far from the porch (centre), this far off the way Home faces you, flattest wins.
DIST_M, DIST_RANGE = 55.0, range(45, 86, 5)
ANGLES = range(-35, 36, 7)
CLEAR_MARGIN, SMALL_MARGIN, TALL_CM = 500.0, 40.0, 250.0
LANE_NEAR, LANE_FAR, LANE_TALL_CM = 300.0, 700.0, 150.0
PLAZA_M, PLAZA_TALL_CM = 900.0, 40.0               # in front of the doors: no fern in the doorway

log = []
eal = unreal.EditorAssetLibrary

def turn(v, yaw_deg):
    a = math.radians(yaw_deg)
    return unreal.Vector(v.x * math.cos(a) - v.y * math.sin(a), v.x * math.sin(a) + v.y * math.cos(a), v.z)

# 1. The theatre level: a copy of the kit's building map, front doors out.
if eal.does_asset_exist(THEATRE):
    eal.delete_asset(THEATRE)
eal.duplicate_asset(SRC, THEATRE)
unreal.EditorLoadingAndSavingUtils.load_map(THEATRE)
gone = 0
for a in unreal.EditorLevelLibrary.get_all_level_actors():
    if a is None:
        continue
    meshes = " ".join(c.static_mesh.get_name() for c in a.get_components_by_class(unreal.StaticMeshComponent) if c.static_mesh)
    o, e = a.get_actor_bounds(False)
    if "SM_Door_Commercial_NN_06" in meshes and o.y < -900.0:   # the front glass doors and their handles
        unreal.EditorLevelLibrary.destroy_actor(a)
        gone += 1
theatre_sign.rebrand(log)   # SIBELIUS on the marquee, not SCORPIO; the oval panels off (theatre_sign.py)
unreal.EditorLoadingAndSavingUtils.save_current_level()
log.append(f"made {THEATRE}: front door pieces taken out {gone}")

# 2. Into the forest, out from the house's doorstep.
world = unreal.EditorLoadingAndSavingUtils.load_map(FOREST)
for lvl in list(unreal.EditorLevelUtils.get_levels(world)):
    if "L_ForestTheatre" in lvl.get_path_name():
        unreal.EditorLevelUtils.remove_level_from_world(lvl)
actors = [a for a in unreal.EditorLevelLibrary.get_all_level_actors() if a is not None]
ent = next(a for a in actors if a.get_class().get_name() == "ForestHouseEntrance")
porch = ent.get_actor_location()
out_yaw = ent.get_actor_rotation().yaw          # Home faces you this way
u = unreal.Vector(math.cos(math.radians(out_yaw)), math.sin(math.radians(out_yaw)), 0.0)
v = unreal.Vector(-u.y, u.x, 0.0)
not_ground = [a for a in actors if not isinstance(a, unreal.LandscapeProxy)]

def ground_z(x, y):
    h = unreal.SystemLibrary.line_trace_single(world, unreal.Vector(x, y, porch.z + 20000.0), unreal.Vector(x, y, porch.z - 20000.0),
                                               unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, not_ground, unreal.DrawDebugTrace.NONE, True)
    return h.to_tuple()[4].z if h else None

def place(t, yaw, p):
    """A point of the building (kit units) in the forest, the building's centre at t."""
    w = turn(unreal.Vector(p.x - CENTRE.x, p.y - CENTRE.y, 0.0), yaw)
    return unreal.Vector(t.x + w.x, t.y + w.y, 0.0)

best = None
for dist in DIST_RANGE:
    for ang in ANGLES:
        a = math.radians(ang)
        d = unreal.Vector(u.x * math.cos(a) + v.x * math.sin(a), u.y * math.cos(a) + v.y * math.sin(a), 0.0)
        t = unreal.Vector(porch.x + d.x * dist * 100.0, porch.y + d.y * dist * 100.0, 0.0)
        f = unreal.Vector(-d.x, -d.y, 0.0)                    # its front looks back at the porch
        yaw = math.degrees(math.atan2(f.x, -f.y))             # turns the kit's -Y front onto f
        zs = []
        for fx in (0.0, 0.25, 0.5, 0.75, 1.0):
            for fy in (0.0, 0.25, 0.5, 0.75, 1.0):
                p = place(t, yaw, unreal.Vector(FOOT_X0 + (FOOT_X1 - FOOT_X0) * fx, FOOT_Y0 + (FOOT_Y1 - FOOT_Y0) * fy, 0.0))
                z = ground_z(p.x, p.y)
                if z is not None:
                    zs.append(z)
        o = place(t, yaw, OUTSIDE)
        zo = ground_z(o.x, o.y)
        if len(zs) < 25 or zo is None:
            continue
        score = (max(zs) - min(zs)) + 3.0 * abs(dist - DIST_M) + 1.0 * abs(ang)
        if best is None or score < best[0]:
            best = (score, t, yaw, zs, zo, dist, ang)
score, spot, yaw, zs, zo, dist, ang = best
# Its height: the floor 10 cm over the highest ground under it and its foot no higher than the lowest
# (if it can), as near the street-side ground at its doors as that allows.
lo_ok, hi_ok = max(zs) - (FLOOR_Z - 10.0), min(zs) - FOOT_Z
fits = lo_ok <= hi_ok
base = min(max(zo, lo_ok), hi_ok) if fits else lo_ok
log.append(f"theatre centre {spot.x:.0f},{spot.y:.0f} ({dist} m from the porch, {ang} deg off Home's way), yaw {yaw:.0f}, "
           f"ground under it {min(zs):.0f}..{max(zs):.0f}, at its doors {zo:.0f}, set at {base:.0f} (floor {base + FLOOR_Z:.0f}), fits {fits}")
w0 = turn(unreal.Vector(-CENTRE.x, -CENTRE.y, 0.0), yaw)
loc = unreal.Vector(spot.x + w0.x, spot.y + w0.y, base)
unreal.EditorLevelUtils.add_level_to_world_with_transform(world, THEATRE, unreal.LevelStreamingAlwaysLoaded,
                                                          unreal.Transform(loc, unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw), unreal.Vector(1.0, 1.0, 1.0)))

# Lab spots: the porch looking out, the street in front of it, the lobby, the auditorium.
door_w, out_w = place(spot, yaw, DOOR), place(spot, yaw, OUTSIDE)
fwd = unreal.Vector(door_w.x - out_w.x, door_w.y - out_w.y, 0.0)
n = math.hypot(fwd.x, fwd.y) or 1.0
fwd = unreal.Vector(fwd.x / n, fwd.y / n, 0.0)
face_in = math.degrees(math.atan2(fwd.y, fwd.x))
street = unreal.Vector(door_w.x - fwd.x * 1500.0, door_w.y - fwd.y * 1500.0, 0.0)
lobby, hall = place(spot, yaw, unreal.Vector(-128.0, -800.0, 0.0)), place(spot, yaw, unreal.Vector(-100.0, -150.0, 0.0))
to_t = math.degrees(math.atan2(spot.y - porch.y, spot.x - porch.x))
log.append(f"LAB porch -LabAt={porch.x:.0f},{porch.y:.0f},{porch.z:.0f} -LabAim={to_t:.0f},0")
log.append(f"LAB street -LabAt={street.x:.0f},{street.y:.0f},{(ground_z(street.x, street.y) or base) + 110:.0f} -LabAim={face_in:.0f},8")
log.append(f"LAB lobby -LabAt={lobby.x:.0f},{lobby.y:.0f},{base + FLOOR_Z + 100:.0f} -LabAim={face_in:.0f},0")
log.append(f"LAB hall -LabAt={hall.x:.0f},{hall.y:.0f},{base + FLOOR_Z + 100:.0f} -LabAim={face_in:.0f},5")

# 3. Clear the plants: where it stands, in front of its doors, and between the porch and its doors.
corners = [place(spot, yaw, unreal.Vector(x, y, 0.0)) for x in (FOOT_X0 - CLEAR_MARGIN, FOOT_X1 + CLEAR_MARGIN)
           for y in (FOOT_Y0 - CLEAR_MARGIN - PLAZA_M, FOOT_Y1 + CLEAR_MARGIN)] + [porch]
box = unreal.Box(unreal.Vector(min(c.x for c in corners), min(c.y for c in corners), base - 3000.0),
                 unreal.Vector(max(c.x for c in corners), max(c.y for c in corners), base + 6000.0))
lane_from = unreal.Vector(porch.x + u.x * 300.0, porch.y + u.y * 300.0, 0.0)   # the porch steps' foot
lane_u = unreal.Vector(out_w.x - lane_from.x, out_w.y - lane_from.y, 0.0)
lane_len = math.hypot(lane_u.x, lane_u.y) or 1.0

def clear_reason(p, h):
    d = unreal.Vector(p.x - spot.x, p.y - spot.y, 0.0)
    local = turn(d, -yaw)
    lx, ly = local.x + CENTRE.x, local.y + CENTRE.y
    m = CLEAR_MARGIN if h >= TALL_CM else SMALL_MARGIN
    if FOOT_X0 - m <= lx <= FOOT_X1 + m and FOOT_Y0 - m <= ly <= FOOT_Y1 + m:
        return "site"
    if FOOT_X0 <= lx <= FOOT_X1 and FOOT_Y0 - PLAZA_M <= ly < FOOT_Y0 and h >= PLAZA_TALL_CM:
        return "plaza"
    dx, dy = p.x - lane_from.x, p.y - lane_from.y
    along = (dx * lane_u.x + dy * lane_u.y) / lane_len
    across = abs(dx * lane_u.y - dy * lane_u.x) / lane_len
    if 0.0 <= along <= lane_len and h >= LANE_TALL_CM and across <= LANE_NEAR + (LANE_FAR - LANE_NEAR) * along / lane_len:
        return "lane"
    return None

counts = {"site": 0, "plaza": 0, "lane": 0}
for a in actors:
    if "L_ForestHouse" in a.get_path_name() or "L_ForestTheatre" in a.get_path_name():
        continue
    for comp in a.get_components_by_class(unreal.InstancedStaticMeshComponent):
        try:
            idx = comp.get_instances_overlapping_box(box, True)
        except Exception:
            idx = []
        if not idx:
            continue
        mesh = comp.static_mesh
        mesh_h = mesh.get_bounds().box_extent.z * 2.0 if mesh else 0.0
        out = []
        for i in idx:
            t = comp.get_instance_transform(i, True)
            r = clear_reason(t.translation, mesh_h * t.scale3d.z)
            if r:
                out.append(i)
                counts[r] += 1
        if out:
            comp.remove_instances(sorted(out, reverse=True))
log.append(f"plants cleared: {counts}")
unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
log.append("saved")
open(OUT, "w", encoding="utf-8").write(chr(10).join(str(x) for x in log))
