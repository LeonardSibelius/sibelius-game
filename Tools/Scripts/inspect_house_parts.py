# inspect_house_parts.py - what the forest house level holds (cars, steps) and where the demo's
# ground was. Writes Saved/house_parts.txt. Debug aid for build_forest_house.py.
import unreal
out = []
SRC = "/Game/HouseFurniture/Maps/Demo_01_Lumen"
world = unreal.EditorLoadingAndSavingUtils.load_map(SRC)
X0, X1, Y0, Y1 = -3200.0, -800.0, 8300.0, 13800.0
for a in unreal.EditorLevelLibrary.get_all_level_actors():
    if a is None:
        continue
    o, e = a.get_actor_bounds(False)
    if X0 - 2000 <= o.x <= X1 + 2000 and Y0 - 2000 <= o.y <= Y1 + 2000 and e.z < 60 and (e.x > 1200 or e.y > 1200):
        out.append(f"GROUND {a.get_actor_label()} [{a.get_class().get_name()}] top {o.z + e.z:.1f} bottom {o.z - e.z:.1f}")
world = unreal.EditorLoadingAndSavingUtils.load_map("/Game/Maps/Forest/L_ForestHouse")
for a in unreal.EditorLevelLibrary.get_all_level_actors():
    if a is None:
        continue
    o, e = a.get_actor_bounds(False)
    meshes = []
    for comp in a.get_components_by_class(unreal.StaticMeshComponent):
        if comp.static_mesh:
            meshes.append(comp.static_mesh.get_name())
    names = (a.get_actor_label() + " " + " ".join(meshes[:3])).lower()
    if o.z + e.z < 250 and o.z - e.z < 0 and (e.x > 60 or e.y > 60):   # things standing in the yard
        out.append(f"{a.get_actor_label()} [{a.get_class().get_name()}] meshes {meshes[:3]} bottom {o.z - e.z:.1f} top {o.z + e.z:.1f} at ({o.x:.0f},{o.y:.0f})")
open(unreal.Paths.project_saved_dir() + "house_parts.txt", "w", encoding="utf-8").write(chr(10).join(out))
