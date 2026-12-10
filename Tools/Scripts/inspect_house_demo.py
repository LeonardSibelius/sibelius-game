# inspect_house_demo.py - where the House Furniture demo house stands (forest hub, 2026-12-10).
import unreal
MAP = "/Game/HouseFurniture/Maps/Demo_01_Lumen"
OUT = "C:/Users/wpark/projects/sibelius-game/Saved/house_inspect.txt"
unreal.EditorLoadingAndSavingUtils.load_map(MAP)
lines, lo, hi = [], None, None
counts = {}
for a in unreal.EditorLevelLibrary.get_all_level_actors():
    c = a.get_class().get_name()
    counts[c] = counts.get(c, 0) + 1
    path = ""
    if isinstance(a, unreal.StaticMeshActor):
        m = a.static_mesh_component.static_mesh
        path = m.get_path_name() if m else ""
    house = ("Door_Outside" in c or "Terrace" in c or "Roof" in c or "Window" in c or "Porch" in c
             or ("/House" in path) or ("Wall" in path) or ("Roof" in path))
    if house:
        o, e = a.get_actor_bounds(False)
        mn, mx = o - e, o + e
        lo = mn if lo is None else unreal.Vector(min(lo.x, mn.x), min(lo.y, mn.y), min(lo.z, mn.z))
        hi = mx if hi is None else unreal.Vector(max(hi.x, mx.x), max(hi.y, mx.y), max(hi.z, mx.z))
    if "Door_Outside" in c:
        lines.append(f"outside door {a.get_name()} at {a.get_actor_location()} yaw {a.get_actor_rotation().yaw:.0f}")
lines.append(f"house bounds {lo} .. {hi}")
lines.append("classes: " + ", ".join(f"{k}x{v}" for k, v in sorted(counts.items(), key=lambda kv: -kv[1])[:25]))
open(OUT, "w", encoding="utf-8").write(chr(10).join(str(x) for x in lines))
