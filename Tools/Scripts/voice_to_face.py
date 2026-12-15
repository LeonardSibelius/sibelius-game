# voice_to_face.py - one recording in, voice and talking face out, no clicking (2026-12-15).
#
# Tools/Audio/<name>.mp3  ->  /Game/Audio/Dancers/<name>        (the SoundWave)
#                         ->  /Game/Audio/Dancers/<name>_face   (the face that speaks it)
#
# docs/DANCER_VOICE.md used to say the Process step was not scriptable. In UE 5.7 it is: the engine
# ships Content/Python/process_audio_performance.py in MetaHumanAnimator. Checked against
# dancer_power_isla_face, baked by hand in September: the same 79 moving speech curves, the same jaw.
#
# EDITOR CLOSED, PowerShell:
#   $env:SIB_VOICE = "dancer_pier_isla"
#   & "C:\Program Files\Epic Games\UE_5.7\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" `
#     "C:\Users\wpark\projects\sibelius-game\SibeliusGame.uproject" -run=pythonscript `
#     -script="C:/Users/wpark/projects/sibelius-game/Tools/Scripts/voice_to_face.py" `
#     -AllowCommandletAudio -AllowCommandletRendering -unattended -nopause -nosplash -stdout
#
# -AllowCommandletAudio: without it the import fails on 'BINKA' (import_dancer_voice.py).
# -AllowCommandletRendering: the face solver runs on the GPU.
# Head movement stays OFF: a baked head turns her out of a close-up. The performance asset it
# solves with is a throwaway and is never saved.

import os
import sys
import traceback
import unreal

TAG = "###VOICEFACE###"
PKG = "/Game/Audio/Dancers"
AUDIO = "C:/Users/wpark/projects/sibelius-game/Tools/Audio"
sys.path.insert(0, os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.engine_plugins_dir()),
                                "MetaHuman/MetaHumanAnimator/Content/Python"))


def import_voice(name):
    task = unreal.AssetImportTask()
    task.filename = "%s/%s.mp3" % (AUDIO, name)
    task.destination_path = PKG
    task.destination_name = name
    task.automated = True
    task.replace_existing = True
    task.save = True
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    sound = unreal.load_asset("%s/%s" % (PKG, name))
    if not sound:
        raise RuntimeError("the import failed for %s" % task.filename)
    sound.set_editor_property("looping", False)
    unreal.EditorAssetLibrary.save_asset("%s/%s" % (PKG, name))
    return sound


def bake_face(name):
    from process_audio_performance import create_performance_asset
    perf = create_performance_asset("%s/%s" % (PKG, name), "/Game/Developers/wpark/VoiceToFace",
                                    asset_name="P_%s" % name, head_movement_mode="Disabled")
    perf.set_blocking_processing(True)
    error = perf.start_pipeline()
    if not perf.contains_animation_data():
        raise RuntimeError("the face solver gave nothing (%s)" % error)
    s = unreal.MetaHumanPerformanceExportAnimationSettings()
    s.show_export_dialog = False
    s.auto_save_anim_sequence = True
    s.enable_head_movement = False
    s.package_path = PKG
    s.asset_name = name + "_face"
    s.target_skeleton_or_skeletal_mesh = unreal.load_asset(PKG + "/dancer_power_isla_face").get_editor_property("skeleton")
    s.export_range = unreal.PerformanceExportRange.PROCESSING_RANGE
    face = unreal.MetaHumanPerformanceExportUtils.export_animation_sequence(perf, s)
    unreal.EditorAssetLibrary.save_asset("%s/%s_face" % (PKG, name), only_if_is_dirty=False)
    return face


def check(face, sound):
    lib = unreal.AnimationLibrary
    names = [str(n) for n in lib.get_animation_curve_names(face, unreal.RawCurveTrackTypes.RCT_FLOAT)]
    moving, jaw = 0, 0.0
    for n in names:
        if any(k in n.lower() for k in ("jaw", "mouth", "lip", "tongue")):
            _, v = lib.get_float_keys(face, n)
            swing = (max(v) - min(v)) if len(v) else 0.0
            moving += swing > 0.001
            if n.lower() == "ctrl_expressions_jawopen":
                jaw = swing
    unreal.log("%s %s: face %.2fs, voice %.2fs, %d mouth curves moving, jaw swing %.2f"
               % (TAG, face.get_path_name(), face.get_play_length(), sound.get_editor_property("duration"), moving, jaw))
    if moving < 20 or jaw < 0.1:
        raise RuntimeError("her mouth barely moves")


try:
    voice = os.environ.get("SIB_VOICE", "")
    if not voice:
        raise RuntimeError("set SIB_VOICE to the recording's name, without .mp3")
    # A comma-separated list shares one editor launch across a dialogue scene.
    for name in dict.fromkeys(v.strip() for v in voice.split(",")):
        if not name or not name.replace("_", "").isalnum():
            raise ValueError("Expected a recording stem, got %r" % name)
        wave = import_voice(name)
        check(bake_face(name), wave)
    unreal.log("%s OK" % TAG)
except Exception:
    unreal.log_error("%s FAILED\n%s" % (TAG, traceback.format_exc()))
