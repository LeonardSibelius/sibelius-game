# theatre_sign.py - the theatre in the forest is the SIBELIUS now (Walt, 2026-12-11: "yes change it
# and can you remove the small orange oval 'Scorpio' signs beside the doors?").
#
# The kit's neon SCORPIO is two rows of seven separate letter meshes on the marquee's two slanted top
# boards, but the kit only made the letters SCORPIO needs - no B, E, L or U - so both rows are taken
# out and SIBELIUS goes in, built here from the engine's Roboto Bold Condensed (word_mesh.py) as two
# static meshes - a glowing warm-gold face and dark brass sides and back - centred where each row stood
# and about as wide. (Text3D letters, saved in the level, drew nothing in the game.)
#
# The two framed "Scorpio" ovals either side of the marquee are painted on the same mesh as the
# marquee itself, so the theatre gets a copy of that mesh (in /Game/Maps/Forest/Theatre, gitignored
# like the level - it is made from the paid kit) with the two end panels cut off: the brick wall shows
# behind them. The cut is made once (the 7.9M-triangle mesh takes minutes); delete the copy to redo it.
#
# rebrand() edits the level that is loaded (L_ForestTheatre); build_forest_theatre.py calls it when it
# makes the level, build_theatre_sign.py runs it alone. Idempotent.
import math
import sys
import unreal

sys.path.insert(0, "C:/Users/wpark/projects/sibelius-game/Tools/Scripts")
import word_mesh

ASSET_DIR = "/Game/Maps/Forest/Theatre"
MARQUEE_SRC = "/Game/MERIDIAN/VOL2_ScorpioTheatre/Meshes/NN/SM_Sign_Theatre_NN_01a"
MARQUEE = ASSET_DIR + "/SM_Marquee_NoOvals"
GLOW = ASSET_DIR + "/M_SignGlow"
EDGE = ASSET_DIR + "/M_SignEdge"
WORD = "SIBELIUS"
LABEL = "SibeliusSign"
# The two oval panels are the marquee mesh's outer ends: everything joined to what lies in the
# outermost PANEL_CM at either end goes, unless that is more than MAX_SHARE of the mesh (then the
# panel is welded to the marquee and cutting would take the marquee with it - left alone, logged).
PANEL_CM, MAX_SHARE = 60.0, 0.25
FACE = ASSET_DIR + "/SM_SibeliusFace"
BODY = ASSET_DIR + "/SM_SibeliusBody"
LETTER_HEIGHT_CM, WIDTH_CM, DEPTH_CM = 58.0, 270.0, 8.0
BASE_Z, OUT_CM = 431.0, 3.0     # the SCORPIO letters stood on the board here (their pivot is their foot); the face this far nearer the street
# Where the kit's two SCORPIO rows stood (L_ForestTheatre's own space): the S, then the last O.
ROWS = ((unreal.Vector(180.0, -1154.8, 431.1), unreal.Vector(3.8, -1302.7, 431.1)),
        (unreal.Vector(-191.3, -1301.9, 431.0), unreal.Vector(-371.8, -1159.3, 431.0)))
GLOW_COLOUR, GLOW_POWER = unreal.LinearColor(1.0, 0.70, 0.32, 1.0), 5.0

eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary


def _material(path, glow):
    """A plain material made here: glowing warm gold for the letters' faces, dark brass for their sides."""
    if eal.does_asset_exist(path):
        return unreal.load_asset(path)
    folder, name = path.rsplit("/", 1)
    m = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())
    col = mel.create_material_expression(m, unreal.MaterialExpressionConstant3Vector, -600, 0)
    if glow:
        col.set_editor_property("constant", GLOW_COLOUR)
        power = mel.create_material_expression(m, unreal.MaterialExpressionConstant, -600, 200)
        power.set_editor_property("r", GLOW_POWER)
        mul = mel.create_material_expression(m, unreal.MaterialExpressionMultiply, -300, 100)
        mel.connect_material_expressions(col, "", mul, "A")
        mel.connect_material_expressions(power, "", mul, "B")
        mel.connect_material_property(mul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
        mel.connect_material_property(col, "", unreal.MaterialProperty.MP_BASE_COLOR)
    else:
        col.set_editor_property("constant", unreal.LinearColor(0.30, 0.19, 0.07, 1.0))
        metal = mel.create_material_expression(m, unreal.MaterialExpressionConstant, -600, 200)
        metal.set_editor_property("r", 0.8)
        rough = mel.create_material_expression(m, unreal.MaterialExpressionConstant, -600, 300)
        rough.set_editor_property("r", 0.35)
        mel.connect_material_property(col, "", unreal.MaterialProperty.MP_BASE_COLOR)
        mel.connect_material_property(metal, "", unreal.MaterialProperty.MP_METALLIC)
        mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.recompile_material(m)
    eal.save_loaded_asset(m)
    return m


def _marquee_without_ovals(log):
    """A copy of the marquee mesh with its two end panels (the painted ovals) cut off."""
    if eal.does_asset_exist(MARQUEE):
        log.append(f"marquee: {MARQUEE} already cut")
        return unreal.load_asset(MARQUEE)
    copy = eal.duplicate_asset(MARQUEE_SRC, MARQUEE)
    gs = unreal.GeometryScript_AssetUtils
    dm = unreal.DynamicMesh()
    gs.copy_mesh_from_static_mesh(unreal.load_asset(MARQUEE_SRC), dm,
                                                unreal.GeometryScriptCopyMeshFromAssetOptions(),
                                                unreal.GeometryScriptMeshReadLOD())
    # Geometry Script's library calls are methods on the mesh in Python; ones with out-values come
    # back as tuples, so _pick takes the value of the wanted type.
    box = dm.get_mesh_bounding_box()
    total = dm.get_num_triangle_i_ds()
    log.append(f"marquee mesh: {total} triangles, x {box.min.x:.0f}..{box.max.x:.0f} y {box.min.y:.0f}..{box.max.y:.0f} z {box.min.z:.0f}..{box.max.z:.0f}")
    cut = 0
    for lo, hi in ((box.min.x - 1.0, box.min.x + PANEL_CM), (box.max.x - PANEL_CM, box.max.x + 1.0)):
        end = unreal.Box(unreal.Vector(lo, box.min.y - 1.0, box.min.z - 1.0), unreal.Vector(hi, box.max.y + 1.0, box.max.z + 1.0))
        sel = _pick(dm.select_mesh_elements_in_box(end, unreal.GeometryScriptMeshSelectionType.TRIANGLES, False, 1),
                    unreal.GeometryScriptMeshSelection)
        sel = _pick(dm.expand_mesh_selection_to_connected(sel, unreal.GeometryScriptTopologyConnectionType.GEOMETRIC),
                    unreal.GeometryScriptMeshSelection)
        n = len(_pick(dm.convert_mesh_selection_to_index_array(sel), unreal.Array))
        if n > MAX_SHARE * total:
            log.append(f"  end x {lo:.0f}..{hi:.0f}: {n} triangles joined to it - welded to the marquee, NOT cut")
            continue
        gone = _pick(dm.delete_selected_triangles_from_mesh(sel, True), int)
        cut += gone
        log.append(f"  end x {lo:.0f}..{hi:.0f}: cut {gone} triangles")
    opts = unreal.GeometryScriptCopyMeshToAssetOptions()
    opts.set_editor_property("enable_recompute_normals", False)
    opts.set_editor_property("enable_recompute_tangents", False)
    gs.copy_mesh_to_static_mesh(dm, copy, opts, unreal.GeometryScriptMeshWriteLOD())
    # The subsystem is not there in a commandlet; the older library does the same.
    sme = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem) or unreal.EditorStaticMeshLibrary
    if sme.get_lod_count(copy) > 1:
        sme.remove_lods(copy)   # the kit's lower LODs still have the ovals
    eal.save_loaded_asset(copy)
    log.append(f"  {MARQUEE}: {cut} triangles cut, {sme.get_lod_count(copy)} LOD")
    return copy


def _pick(result, kind):
    for r in (result if isinstance(result, tuple) else (result,)):
        if isinstance(r, kind) and not isinstance(r, bool):
            return r
    raise TypeError(f"no {kind.__name__} in {result!r}")


def _mesh(path, verts, tris, material, smooth):
    """A static mesh from plain vertex and triangle lists (written over in place on a rerun)."""
    dm = unreal.DynamicMesh()
    buf = unreal.GeometryScriptSimpleMeshBuffers()
    buf.set_editor_property("vertices", [unreal.Vector(*v) for v in verts])
    # word_mesh winds triangles counter-clockwise about their outward side; Unreal draws the other side.
    buf.set_editor_property("triangles", [unreal.IntVector(t[0], t[2], t[1]) for t in tris])
    # A static mesh must have a UV set: flat across the face, a metre to a tile.
    buf.set_editor_property("uv0", [unreal.Vector2D(v[0] / 100.0, v[2] / 100.0) for v in verts])
    dm.append_buffers_to_mesh(buf)
    if smooth:
        dm.compute_split_normals(unreal.GeometryScriptSplitNormalsOptions(), unreal.GeometryScriptCalculateNormalsOptions())
    else:
        dm.set_per_face_normals()
    if eal.does_asset_exist(path):
        sm = unreal.load_asset(path)
        unreal.GeometryScript_AssetUtils.copy_mesh_to_static_mesh(dm, sm, unreal.GeometryScriptCopyMeshToAssetOptions(),
                                                                  unreal.GeometryScriptMeshWriteLOD())
    else:
        opts = unreal.GeometryScriptCreateNewStaticMeshAssetOptions()
        opts.set_editor_property("enable_recompute_normals", False)
        opts.set_editor_property("enable_nanite", False)
        sm = _pick(unreal.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(dm, path, opts), unreal.StaticMesh)
    sm.set_material(0, material)
    eal.save_loaded_asset(sm)
    return sm


def _place(eas, mesh, at, yaw, label):
    a = eas.spawn_actor_from_class(unreal.StaticMeshActor, at, unreal.Rotator(0.0, 0.0, yaw))
    a.set_actor_label(label)
    a.static_mesh_component.set_static_mesh(mesh)
    return a


def clear_exterior_bill(log):
    """Remove the kit's film listings from the theatre copy, leaving the light boxes blank."""
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    titles, posters, prints = [], [], []
    for actor in eas.get_all_level_actors():
        if not isinstance(actor, unreal.StaticMeshActor):
            continue
        mesh = actor.static_mesh_component.static_mesh
        if not mesh:
            continue
        name = mesh.get_name()
        # Local to L_ForestTheatre. The same alphabet spells CONCESSIONS inside,
        # and the lobby and upstairs rooms share the facade's poster mesh.
        if name.startswith("SM_Letters_Theatre_Sign_NN_01"):
            p, _ = actor.get_actor_bounds(False)
            if -1350 < p.y < -1100 and 340 < p.z < 410:
                titles.append(actor)
        elif name == "SM_Movie_Poster_Marquee_NN_01a":
            p, _ = actor.get_actor_bounds(False)
            if abs(p.y + 1107) < 3 and abs(p.z - 244) < 3:
                posters.append(actor)
        elif name == "Plane":
            # The four prints float separately in front of the four cases.
            p, _ = actor.get_actor_bounds(False)
            if abs(p.y + 1112) < 3 and any(abs(p.x - x) < 3 for x in (-580, -446, 235, 369)):
                prints.append(actor)
    for actor in titles + posters + prints:
        if not eas.destroy_actor(actor):
            raise RuntimeError(f"Could not remove {actor.get_actor_label()}")
    log.append(f"exterior: removed {len(titles)} title letters, {len(posters)} cases, {len(prints)} prints")


def rebrand(log):
    """SIBELIUS letters in, SCORPIO letters and the oval panels out, in the loaded theatre level."""
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    clear_exterior_bill(log)
    glow, edge = _material(GLOW, True), _material(EDGE, False)
    marquee = _marquee_without_ovals(log)
    letters = 0
    for a in eas.get_all_level_actors():
        if a is None:
            continue
        if a.get_actor_label().startswith(LABEL):
            eas.destroy_actor(a)
            continue
        for c in a.get_components_by_class(unreal.StaticMeshComponent):
            sm = c.static_mesh
            if not sm:
                continue
            name = sm.get_name()
            if name.startswith("SM_Sign_Theatre_NN_01a") or name == MARQUEE.rsplit("/", 1)[1]:
                c.set_static_mesh(marquee)
            # The letters (scale 0.6, standing); the two neon bars laid flat at the rows' ends stay.
            elif name.startswith("SM_Letters_Theatre_Neon_NN_01") and abs(a.get_actor_rotation().pitch) < 1.0:
                eas.destroy_actor(a)
                letters += 1
                break
    (fv, ft), (bv, bt) = word_mesh.word(WORD, LETTER_HEIGHT_CM, WIDTH_CM, DEPTH_CM)
    face, body = _mesh(FACE, fv, ft, glow, False), _mesh(BODY, bv, bt, edge, True)
    log.append(f"  {WORD}: face {len(ft)} triangles, sides and back {len(bt)}")
    for i, (start, end) in enumerate(ROWS):
        run = end - start
        reading = math.degrees(math.atan2(run.y, run.x))
        # The word's face looks along its +Y: turned to the row's reading direction that is the street.
        r = math.radians(reading)
        out = unreal.Vector(-math.sin(r), math.cos(r), 0.0) * OUT_CM
        at = (start + end) * 0.5 + out
        at.z = BASE_Z
        _place(eas, face, at, reading, f"{LABEL}_Face_{i}")
        _place(eas, body, at, reading, f"{LABEL}_Body_{i}")
        log.append(f"  {WORD} at ({at.x:.0f},{at.y:.0f},{at.z:.0f}) reading {reading:.1f}")
    log.append(f"sign: SCORPIO letters out {letters}, {len(ROWS)} {WORD} signs in")
