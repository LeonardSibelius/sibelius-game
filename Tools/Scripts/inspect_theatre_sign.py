"""Where the SCORPIO neon letters and the marquee's oval logos are, for the SIBELIUS sign.

Lists the neon letter actors in the theatre copy with their transforms, the marquee mesh's
material sections, and exports the marquee's textures to Saved/sign_tex so the ovals can be
found on them. Read-only: saves nothing.
"""
import os
import unreal

OUT = os.path.join(unreal.Paths.project_saved_dir(), "theatre_sign.txt")
TEX_DIR = os.path.join(unreal.Paths.project_saved_dir(), "sign_tex")
lines = []

unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level("/Game/Maps/Forest/L_ForestTheatre")
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
for a in eas.get_all_level_actors():
    for m in a.get_components_by_class(unreal.StaticMeshComponent):
        sm = m.static_mesh
        if not sm:
            continue
        n = sm.get_name()
        if "Neon" in n or "Sign_Theatre" in n:
            l = a.get_actor_location(); r = a.get_actor_rotation(); s = a.get_actor_scale3d()
            o, e = a.get_actor_bounds(False)
            mats = [mm.get_name() if mm else "-" for mm in m.get_materials()]
            lines.append(f"{a.get_actor_label():28s} {n:36s} loc=({l.x:.1f},{l.y:.1f},{l.z:.1f}) rot=({r.pitch:.1f},{r.yaw:.1f},{r.roll:.1f}) "
                         f"scale=({s.x:.2f},{s.y:.2f},{s.z:.2f}) ext=({e.x:.0f},{e.y:.0f},{e.z:.0f}) mats={mats}")

sm = unreal.load_asset("/Game/MERIDIAN/VOL2_ScorpioTheatre/Meshes/NN/SM_Sign_Theatre_NN_01a")
if sm:
    lines.append(f"marquee sections LOD0: {sm.get_num_sections(0)}; slots: {[s.material_slot_name for s in sm.static_materials]}")
    for i in range(sm.get_num_sections(0)):
        lines.append(f"  section {i}: material index {sm.get_material_index(sm.static_materials[0].material_slot_name) if False else '?'}")

os.makedirs(TEX_DIR, exist_ok=True)
for name in ["TX_Sign_Theatre_NN_01a_ALB", "TX_Sign_Theatre_NN_01a_EMM", "TX_Sign_Theatre_01a_ALB", "TX_Sign_Theatre_01a_EMM"]:
    for p in unreal.EditorAssetLibrary.list_assets("/Game/MERIDIAN/VOL2_ScorpioTheatre/Textures", recursive=True):
        if p.split(".")[-1] == name:
            t = unreal.load_asset(p)
            task = unreal.AssetExportTask()
            task.object = t
            task.filename = os.path.join(TEX_DIR, name + ".png")
            task.automated = True
            task.prompt = False
            task.replace_identical = True
            task.exporter = unreal.TextureExporterPNG()
            ok = unreal.Exporter.run_asset_export_task(task)
            lines.append(f"export {name}: {ok} {t.blueprint_get_size_x()}x{t.blueprint_get_size_y()}")

for mi_path in ["/Game/MERIDIAN/VOL2_ScorpioTheatre/Materials/Instances/MI_Sign_Theatre_NN_01a",
                "/Game/MERIDIAN/VOL2_ScorpioTheatre/Materials/Instances/MI_Sign_Theatre_NN_01b",
                "/Game/MERIDIAN/VOL2_ScorpioTheatre/Materials/Instances/MI_Letters_Theatre_Neon_NN_01a"]:
    mi = unreal.load_asset(mi_path)
    if not mi:
        continue
    lines.append(f"{mi.get_name()} parent={mi.parent.get_name() if mi.parent else '-'}")
    for p in mi.texture_parameter_values:
        lines.append(f"   tex {p.parameter_info.name} = {p.parameter_value.get_name() if p.parameter_value else '-'}")
    for p in mi.scalar_parameter_values:
        lines.append(f"   scalar {p.parameter_info.name} = {p.parameter_value}")
    for p in mi.vector_parameter_values:
        v = p.parameter_value
        lines.append(f"   vector {p.parameter_info.name} = ({v.r:.2f},{v.g:.2f},{v.b:.2f},{v.a:.2f})")

fonts = unreal.EditorAssetLibrary.list_assets("/Engine/EngineFonts", recursive=False)
lines.append("engine fonts: " + ", ".join(f.split(".")[-1] for f in fonts))
with open(OUT, "w", encoding="utf-8") as f:
    f.write("\n".join(lines) + "\n")
unreal.log(f"[sign] wrote {OUT}")
