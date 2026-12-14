# retarget_idle_mh.py - the agents' standing idle (Walt, 2026-12-13: Isla waits on the waterfront pier).
#
# The game had no idle for the MetaHuman agents: GS_Idle_MH is a combat stance, the wrestling idles
# are wrestling stances, and everything else is a dance. UE5's own mannequin idle (MM_Idle, from the
# template, tracked in git) goes through RTG_Mannequin_to_MetaHuman onto Isla's body, which shares
# the MetaHuman skeleton with the other agents.
#
# Output: /Game/Characters/Retargeting/Anims/Idle/MM_Idle_MH (gitignored with the other retargets;
# cooked through DirectoriesToAlwaysCook). Re-running overwrites it.
# Needs the full editor (the batch retarget calls into the Content Browser, and a -run=pythonscript
# commandlet has no Slate: it asserts). Either `py "<this file>"` in the open editor, or
# UnrealEditor.exe <uproject> -ExecutePythonScript="<this file>" -RenderOffscreen, which quits when done.
import json
import traceback

import unreal

RTG = "/Game/Characters/Retargeting/RTG_Mannequin_to_MetaHuman"
SOURCE_MESH = "/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple"
TARGET_MESH = "/Game/MetaHumans/MHC_IslaRowan/Body/SKM_MHC_IslaRowan_BodyMesh"
SOURCE = "/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle"
DEST_DIR = "/Game/Characters/Retargeting/Anims/Idle"
SUFFIX = "_MH"
OUT = unreal.Paths.project_saved_dir() + "retarget_idle_mh.json"

eal = unreal.EditorAssetLibrary
ar = unreal.AssetRegistryHelpers.get_asset_registry()
r = {"made": [], "notes": []}
try:
    if not eal.does_directory_exist(DEST_DIR):
        eal.make_directory(DEST_DIR)
    rtg, src_mesh, tgt_mesh = eal.load_asset(RTG), eal.load_asset(SOURCE_MESH), eal.load_asset(TARGET_MESH)
    for label, obj in (("retargeter", rtg), ("source mesh", src_mesh), ("target mesh", tgt_mesh)):
        if not obj:
            raise Exception("could not load " + label)
    name = SOURCE.rsplit("/", 1)[-1]
    ad = ar.get_asset_by_object_path("%s.%s" % (SOURCE, name))
    if not ad or not ad.is_valid():
        raise Exception("no AssetData for " + SOURCE)
    made = unreal.IKRetargetBatchOperation.duplicate_and_retarget(
        assets_to_retarget=[ad], source_mesh=src_mesh, target_mesh=tgt_mesh, ik_retarget_asset=rtg,
        search="", replace="", prefix="", suffix=SUFFIX,
        include_referenced_assets=False, overwrite_existing_files=True)
    for born_ad in list(made or []):
        born = str(born_ad.package_name)
        dest = "%s/%s" % (DEST_DIR, born.rsplit("/", 1)[-1])
        if born == dest or eal.rename_asset(born, dest):
            r["made"].append(dest)
        else:
            r["notes"].append("FAILED to move %s -> %s" % (born, dest))
    eal.save_directory(DEST_DIR, only_if_is_dirty=False, recursive=True)
    for path in r["made"]:
        anim = eal.load_asset(path)
        r["notes"].append("%s: %.2f s, skeleton %s" % (path, anim.get_editor_property("sequence_length") if anim else -1,
                                                       anim.get_editor_property("skeleton").get_path_name() if anim else "?"))
except Exception:
    r["notes"].append(traceback.format_exc())
with open(OUT, "w") as f:
    json.dump(r, f, indent=1)
unreal.log("retarget_idle_mh: " + json.dumps(r))
if "executepythonscript" in unreal.SystemLibrary.get_command_line().lower():
    unreal.SystemLibrary.quit_editor()
