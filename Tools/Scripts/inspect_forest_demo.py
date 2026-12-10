# inspect_forest_demo.py - what is in the EasyBiomes poplar demo map (forest hub, 2026-12-10).
# Run: UnrealEditor-Cmd.exe <uproject> -run=pythonscript -script="<this file>" -unattended -nosplash
import unreal

MAP = "/Game/EasyBiomes/Maps/EZ_Poplar_Demo_01"
OUT = "C:/Users/wpark/projects/sibelius-game/Saved/forest_inspect.txt"

lines = []
world = unreal.EditorLoadingAndSavingUtils.load_map(MAP)
lines.append(f"map {MAP} loaded: {world is not None}")
if world:
    ws = world.get_world_settings()
    try:
        lines.append(f"world partition: {unreal.WorldPartitionBlueprintLibrary.get_editor_world_bounds() if hasattr(unreal, 'WorldPartitionBlueprintLibrary') else 'n/a'}")
    except Exception as e:
        lines.append(f"world partition: ? ({e})")
    actors = unreal.EditorLevelLibrary.get_all_level_actors()
    counts = {}
    for a in actors:
        c = a.get_class().get_name()
        counts[c] = counts.get(c, 0) + 1
    lines.append("actor classes: " + ", ".join(f"{k}x{v}" for k, v in sorted(counts.items(), key=lambda kv: -kv[1])[:30]))
    ism_total = 0
    for a in actors:
        for comp in a.get_components_by_class(unreal.InstancedStaticMeshComponent):
            ism_total += comp.get_instance_count()
    lines.append(f"instanced meshes placed (all actors): {ism_total}")
    for a in actors:
        if isinstance(a, unreal.Landscape) or a.get_class().get_name().startswith("Landscape"):
            o, e = a.get_actor_bounds(False)
            lines.append(f"landscape {a.get_name()}: extent {e.x*2/100:.0f} x {e.y*2/100:.0f} m, height {e.z*2/100:.0f} m")
        for comp in a.get_components_by_class(unreal.PCGComponent):
            try:
                trig = comp.get_editor_property("generation_trigger")
            except Exception:
                trig = "?"
            try:
                gen = comp.get_editor_property("generated")
            except Exception:
                gen = "?"
            try:
                graph = comp.get_graph()
                gname = graph.get_name() if graph else None
            except Exception:
                gname = "?"
            o, e = a.get_actor_bounds(False)
            lines.append(f"PCG {a.get_name()} graph={gname} trigger={trig} generated={gen} extent {e.x*2/100:.0f} x {e.y*2/100:.0f} m")
with open(OUT, "w", encoding="utf-8") as f:
    f.write("\n".join(lines))
