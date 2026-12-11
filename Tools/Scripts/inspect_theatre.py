# inspect_theatre.py - what the Meridian Scorpio Theatre maps hold: classes, the big pieces, doors,
# overall bounds. Writes Saved/theatre_parts.txt. Debug aid for placing the theatre in the forest.
import unreal
out = []
for m in ("/Game/MERIDIAN/VOL2_ScorpioTheatre/Maps/BUILDINGS_Movie_Theatre_01a",
          "/Game/MERIDIAN/VOL2_ScorpioTheatre/Maps/Demonstration"):
    unreal.EditorLoadingAndSavingUtils.load_map(m)
    acts = [a for a in unreal.EditorLevelLibrary.get_all_level_actors() if a is not None]
    out.append(f"== {m}: {len(acts)} actors")
    classes = {}
    lo = hi = None
    for a in acts:
        c = a.get_class().get_name()
        classes[c] = classes.get(c, 0) + 1
        o, e = a.get_actor_bounds(False)
        if c in ("WorldSettings", "Brush") or e.x > 20000 or e.y > 20000:
            continue
        mn, mx = o - e, o + e
        lo = mn if lo is None else unreal.Vector(min(lo.x, mn.x), min(lo.y, mn.y), min(lo.z, mn.z))
        hi = mx if hi is None else unreal.Vector(max(hi.x, mx.x), max(hi.y, mx.y), max(hi.z, mx.z))
    out.append("classes: " + ", ".join(f"{k} {v}" for k, v in sorted(classes.items(), key=lambda kv: -kv[1])[:25]))
    out.append(f"bounds {lo} .. {hi}")
    for a in acts:
        o, e = a.get_actor_bounds(False)
        meshes = [c.static_mesh.get_name() for c in a.get_components_by_class(unreal.StaticMeshComponent) if c.static_mesh]
        n = (a.get_actor_label() + " " + " ".join(meshes[:4])).lower()
        big = e.x > 600 or e.y > 600 or e.z > 600
        if big or any(k in n for k in ("door", "marquee", "sign", "screen", "seat", "landscape", "car")):
            out.append(f"  {a.get_actor_label()} [{a.get_class().get_name()}] {meshes[:3]} c=({o.x:.0f},{o.y:.0f},{o.z:.0f}) ext=({e.x:.0f},{e.y:.0f},{e.z:.0f})")
open(unreal.Paths.project_saved_dir() + "theatre_parts.txt", "w", encoding="utf-8").write(chr(10).join(out))
