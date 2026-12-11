# theatre_floorplan.py - where a body fits on the Scorpio Theatre's ground floor: a 25 cm grid of
# short rays at knee and head height (kit units, floor 64). Writes Saved/theatre_grid.txt ('#' blocked,
# '.' free), first line "x0 y0 step". Debug aid for finding the way from the doors to the seats.
import unreal
import math
# Probed where it stands in the forest (build_forest_theatre.py's numbers): in the kit's own map a
# commandlet sees none of its collision, streamed into L_Forest it does.
world = unreal.EditorLoadingAndSavingUtils.load_map("/Game/Maps/L_Forest")
SPOT, YAW, BASE, CX = unreal.Vector(21792.0, 11459.0, 0.0), -147.0, -1209.0, -100.0
def W(x, y, z):
    a = math.radians(YAW)
    dx, dy = x - CX, y
    return unreal.Vector(SPOT.x + dx * math.cos(a) - dy * math.sin(a), SPOT.y + dx * math.sin(a) + dy * math.cos(a), BASE + z)
X0, X1, Y0, Y1, STEP = -720.0, 520.0, -1250.0, 1220.0, 25.0
types = [unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY1, unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY2]
lines = [f"{X0} {Y0} {STEP}"]
y = Y0
while y <= Y1:
    row = []
    x = X0
    while x <= X1:
        # Four 30 cm rays out from the spot: sweeps and overlaps ignore the kit's complex-only walls.
        hit = False
        for dx, dy in ((30.0, 0.0), (-30.0, 0.0), (0.0, 30.0), (0.0, -30.0)):
            for z in (64.0 + 60.0, 64.0 + 150.0):
                # By object type: the kit's walls block bodies but ignore the Visibility channel.
                if unreal.SystemLibrary.line_trace_single_for_objects(world, W(x, y, z), W(x + dx, y + dy, z),
                                                                      types, True, [], unreal.DrawDebugTrace.NONE, True):
                    hit = True
                    break
            if hit:
                break
        row.append("#" if hit else ".")
        x += STEP
    lines.append("".join(row))
    y += STEP
open(unreal.Paths.project_saved_dir() + "theatre_grid.txt", "w", encoding="utf-8").write(chr(10).join(lines))
