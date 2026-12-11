# inspect_theatre_meshes.py - distinct mesh names in the Scorpio Theatre building map, with counts and
# where they sit (debug aid). Writes Saved/theatre_meshes.txt.
import unreal
unreal.EditorLoadingAndSavingUtils.load_map("/Game/MERIDIAN/VOL2_ScorpioTheatre/Maps/BUILDINGS_Movie_Theatre_01a")
d = {}
for a in unreal.EditorLevelLibrary.get_all_level_actors():
    if a is None:
        continue
    for c in a.get_components_by_class(unreal.StaticMeshComponent):
        if c.static_mesh:
            n = c.static_mesh.get_name()
            p = c.get_world_location()
            k = d.setdefault(n, [0, p])
            k[0] += c.get_instance_count() if isinstance(c, unreal.InstancedStaticMeshComponent) else 1
out = [f"{v[0]:4d} {n}  e.g. ({v[1].x:.0f},{v[1].y:.0f},{v[1].z:.0f})" for n, v in sorted(d.items())]
open(unreal.Paths.project_saved_dir() + "theatre_meshes.txt", "w", encoding="utf-8").write(chr(10).join(out))
