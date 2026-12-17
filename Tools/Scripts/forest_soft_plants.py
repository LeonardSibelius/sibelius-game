# forest_soft_plants.py - takes the forest's grass, flowers, ferns and twigs out of the physics scene.
#
# Walt, 2026-12-17: "when i enter the forest, after a few seconds the game freezes for about a
# minute and then resumes". The EasyBiomes plants came with query collision switched on and every
# response set to Ignore (but the shooter template's Projectile channel, which nothing in the
# forest uses): 657,275 bodies that nothing ever hits. Chaos hands new bodies to the
# game thread through one pending list and shrinks that list as it goes
# (FPBDRigidsEvolutionBase::FlushExternalAccelerationQueue), so the cost grows with the SQUARE of
# the count: 940,716 bodies froze the game for 23-24 s about ten seconds into every visit.
#
# Only components that ignore every channel but Projectile are touched, so nothing a player can feel changes.
# Idempotent. build_forest_map.py makes L_Forest afresh from the demo: run this again after it.
# Run: UnrealEditor-Cmd.exe <uproject> -run=pythonscript -script="<this file>" -unattended -nosplash
import unreal

MAP = "/Game/Maps/L_Forest"
OUT = "C:/Users/wpark/projects/sibelius-game/Saved/forest_soft_plants.txt"
IGNORE = unreal.CollisionResponseType.ECR_IGNORE
OFF = unreal.CollisionEnabled.NO_COLLISION
CHANNELS = [getattr(unreal.CollisionChannel, n) for n in dir(unreal.CollisionChannel) if n.startswith("ECC_")
            and n != "ECC_PROJECTILE" and "GAME_TRACE" not in n]


def survey(change):
    softened = solid = 0
    for actor in unreal.EditorLevelLibrary.get_all_level_actors():
        for comp in actor.get_components_by_class(unreal.InstancedStaticMeshComponent):
            if comp.get_collision_enabled() == OFF:
                continue
            count = comp.get_instance_count()
            if any(comp.get_collision_response_to_channel(c) != IGNORE for c in CHANNELS):
                solid += count
                continue
            softened += count
            if change:
                # By profile, not set_collision_enabled: only this also clears "use the mesh's
                # default collision", which would switch it back on at the next load.
                comp.modify()
                comp.set_collision_profile_name("NoCollision")
    return softened, solid


log = []
world = unreal.EditorLoadingAndSavingUtils.load_map(MAP)
log.append("channels checked %d" % len(CHANNELS))
log.append("before: %d plants that block nothing, %d solid instances" % survey(True))
log.append("saved: %s" % unreal.EditorLoadingAndSavingUtils.save_map(world, MAP))
unreal.EditorLoadingAndSavingUtils.load_map("/Engine/Maps/Entry")
unreal.EditorLoadingAndSavingUtils.load_map(MAP)
log.append("after reload: %d plants that block nothing, %d solid instances" % survey(False))
with open(OUT, "w") as f:
    f.write("\n".join(log) + "\n")
