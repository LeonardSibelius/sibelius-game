# build_theatre_sign.py - only the SIBELIUS sign on the existing L_ForestTheatre (see theatre_sign.py);
# build_forest_theatre.py does the same when it makes the level from the kit.
import sys
import unreal

sys.path.insert(0, "C:/Users/wpark/projects/sibelius-game/Tools/Scripts")
import theatre_sign

log = []
unreal.EditorLoadingAndSavingUtils.load_map("/Game/Maps/Forest/L_ForestTheatre")
theatre_sign.rebrand(log)
unreal.EditorLoadingAndSavingUtils.save_current_level()
with open("C:/Users/wpark/projects/sibelius-game/Saved/theatre_sign_build.txt", "w", encoding="utf-8") as f:
    f.write("\n".join(log) + "\n")
for line in log:
    unreal.log(f"[sign] {line}")
