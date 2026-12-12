"""Build the self-contained wrestling materials via the UE Python commandlet.

Keep the .usf text beside this script. Only our own two material graphs are
authored here alongside the kit. Run in a fresh commandlet outside the editor.
"""
from pathlib import Path
import unreal as u

lib = u.MaterialEditingLibrary
folder = "/Game/Genesis"
src = Path(__file__).parent


def wire(node, dest, pin):
    if not lib.connect_material_expressions(node, "", dest, pin):
        raise RuntimeError(f"Could not connect {node} to {pin}")


def build(name, sky):
    path = folder + "/" + name
    material = u.EditorAssetLibrary.load_asset(path) if u.EditorAssetLibrary.does_asset_exist(path) else None
    if material:
        lib.delete_all_material_expressions(material)
    else:
        material = u.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, u.Material, u.MaterialFactoryNew())
    if not material:
        raise RuntimeError(path)

    def expr(cls, x, y, **props):
        obj = lib.create_material_expression(material, cls, x, y)
        for key, value in props.items():
            obj.set_editor_property(key, value)
        return obj

    def output(node, pin):
        if not lib.connect_material_property(node, "", pin):
            raise RuntimeError(str(pin))

    def shader(filename, nodes, y):
        params = []
        for key in nodes:
            p = u.CustomInput()
            p.set_editor_property("input_name", key)
            params.append(p)
        custom = expr(u.MaterialExpressionCustom, -430, y, description=filename,
                      code=(src / filename).read_text(encoding="utf-8"), inputs=params,
                      output_type=u.CustomMaterialOutputType.CMOT_FLOAT3)
        for key, node in nodes.items():
            wire(node, custom, key)
        return custom

    if name == "M_WrestleKit":
        material.set_editor_property("blend_mode", u.BlendMode.BLEND_TRANSLUCENT)
        material.set_editor_property("translucency_lighting_mode", u.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
        lib.set_material_usage(material, u.MaterialUsage.MATUSAGE_SKELETAL_MESH)
        sample = expr(u.MaterialExpressionTextureSampleParameter2D, -1120, -140,
                      parameter_name="ClothSource", texture=u.load_asset("/Game/MetaHumans/MHC_Kaia/Body/Baked/T_Body_BC_VT"),
                      sampler_type=u.MaterialSamplerType.SAMPLERTYPE_VIRTUAL_COLOR)
        team = expr(u.MaterialExpressionVectorParameter, -1050, 380, parameter_name="Team",
                    default_value=u.LinearColor(.009, .22, .39, 1))
        coords = expr(u.MaterialExpressionVertexInterpolator, -940, 200)
        wire(expr(u.MaterialExpressionPreSkinnedPosition, -1380, 220), coords, "")
        fabric = shader("eclipse_kit.usf", {"Albedo": sample, "Team": team, "P": coords}, -160)
        output(fabric, u.MaterialProperty.MP_BASE_COLOR)
        mask = shader("eclipse_mask.usf", {"Albedo": sample, "P": coords}, 100)
        output(mask, u.MaterialProperty.MP_OPACITY)
        # Satin, not latex: at 0.36 rough and 0.22 metal the kit read as inflated rubber in the
        # close-up of a pin (2026-12-11).
        output(expr(u.MaterialExpressionConstant, -350, 390, r=0.6), u.MaterialProperty.MP_ROUGHNESS)
        output(expr(u.MaterialExpressionConstant, -350, 520, r=0.0), u.MaterialProperty.MP_METALLIC)
        lib.recompile_material(material)
        if not u.EditorAssetLibrary.save_loaded_asset(material, False):
            raise RuntimeError(path)
        u.log("ECLIPSE_SAVED " + path)
        return
    if sky:
        material.set_editor_property("two_sided", True)
        material.set_editor_property("shading_model", u.MaterialShadingModel.MSM_UNLIT)
    pos = expr(u.MaterialExpressionSubtract, -900, -350)
    wire(expr(u.MaterialExpressionWorldPosition, -1250, -500), pos, "A")
    wire(expr(u.MaterialExpressionObjectPositionWS, -1250, -300), pos, "B")
    direction = expr(u.MaterialExpressionVectorParameter, -920, 80, parameter_name="Bearing",
                     default_value=u.LinearColor(1, 0, 0, 1))
    clock = expr(u.MaterialExpressionTime, -920, -130)
    age = expr(u.MaterialExpressionScalarParameter, -920, 310, parameter_name="ImpactAge", default_value=10.0)
    glory = expr(u.MaterialExpressionScalarParameter, -920, 420, parameter_name="Glory", default_value=0.0)
    args = {"OffsetCM": pos, "SecondsIn": clock, "Bearing": direction, "ImpactAge": age, "Glory": glory}
    light = shader("eclipse_sky.usf" if sky else "eclipse_ink.usf", args, 0)
    output(light, u.MaterialProperty.MP_EMISSIVE_COLOR)
    if not sky:
        output(shader("eclipse_canvas.usf", {"OffsetCM": pos}, -400), u.MaterialProperty.MP_BASE_COLOR)
        # (2026-12-11: a glossy mat was tried at 0.13 to 0.32 rough; whatever lights the mat from
        # overhead burned a white blob into it looking down on the slam, so it stays matte.)
        output(expr(u.MaterialExpressionConstant, -350, 390, r=0.48), u.MaterialProperty.MP_ROUGHNESS)
        output(expr(u.MaterialExpressionConstant, -350, 520, r=0.24), u.MaterialProperty.MP_SPECULAR)
    lib.recompile_material(material)
    if not u.EditorAssetLibrary.save_loaded_asset(material, False):
        raise RuntimeError("Failed to save " + path)
    u.log("ECLIPSE_SAVED " + path)


def build_mote():
    """Glowing motes drifting through the arena (2026-12-11): additive, unlit, drawn before depth
    of field so the lens turns the near and far ones into soft orbs. Colour per instance."""
    name = "M_WrestleMote"
    path = folder + "/" + name
    material = u.EditorAssetLibrary.load_asset(path) if u.EditorAssetLibrary.does_asset_exist(path) else None
    if material:
        lib.delete_all_material_expressions(material)
    else:
        material = u.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, u.Material, u.MaterialFactoryNew())
    material.set_editor_property("shading_model", u.MaterialShadingModel.MSM_UNLIT)
    material.set_editor_property("blend_mode", u.BlendMode.BLEND_ADDITIVE)
    material.set_editor_property("translucency_pass", u.MaterialTranslucencyPass.MTP_BEFORE_DOF)
    lib.set_material_usage(material, u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
    colour = lib.create_material_expression(material, u.MaterialExpressionPerInstanceCustomData3Vector, -900, 200)
    colour.set_editor_property("data_index", 0)
    params = []
    for key in ("N", "V", "C"):
        p = u.CustomInput()
        p.set_editor_property("input_name", key)
        params.append(p)
    custom = lib.create_material_expression(material, u.MaterialExpressionCustom, -430, 0)
    custom.set_editor_property("description", "eclipse_mote.usf")
    custom.set_editor_property("code", (src / "eclipse_mote.usf").read_text(encoding="utf-8"))
    custom.set_editor_property("inputs", params)
    custom.set_editor_property("output_type", u.CustomMaterialOutputType.CMOT_FLOAT3)
    wire(lib.create_material_expression(material, u.MaterialExpressionVertexNormalWS, -900, -150), custom, "N")
    wire(lib.create_material_expression(material, u.MaterialExpressionCameraVectorWS, -900, 0), custom, "V")
    wire(colour, custom, "C")
    if not lib.connect_material_property(custom, "", u.MaterialProperty.MP_EMISSIVE_COLOR):
        raise RuntimeError("mote emissive")
    lib.recompile_material(material)
    if not u.EditorAssetLibrary.save_loaded_asset(material, False):
        raise RuntimeError(path)
    u.log("ECLIPSE_SAVED " + path)


build("M_WrestleEclipse", True)
build("M_WrestleCanvas", False)
build("M_WrestleKit", False)
def build_beam():
    """Searchlights sweeping the sky behind the wrestlers (2026-12-11): additive, unlit, two-sided,
    drawn before depth of field. Brightness fades up the beam from its foot, softens at its edges
    and where it meets the dome, and vanishes near the eye."""
    name = "M_WrestleBeam"
    path = folder + "/" + name
    material = u.EditorAssetLibrary.load_asset(path) if u.EditorAssetLibrary.does_asset_exist(path) else None
    if material:
        lib.delete_all_material_expressions(material)
    else:
        material = u.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, u.Material, u.MaterialFactoryNew())
    material.set_editor_property("shading_model", u.MaterialShadingModel.MSM_UNLIT)
    material.set_editor_property("blend_mode", u.BlendMode.BLEND_ADDITIVE)
    material.set_editor_property("two_sided", True)
    material.set_editor_property("translucency_pass", u.MaterialTranslucencyPass.MTP_BEFORE_DOF)
    def node(cls, x, y, **props):
        obj = lib.create_material_expression(material, cls, x, y)
        for key, value in props.items():
            obj.set_editor_property(key, value)
        return obj
    params = []
    for key in ("P", "N", "V", "Foot", "Axis", "Len", "C", "D", "Fade"):
        p = u.CustomInput()
        p.set_editor_property("input_name", key)
        params.append(p)
    custom = node(u.MaterialExpressionCustom, -430, 0, description="eclipse_beam.usf",
                  code=(src / "eclipse_beam.usf").read_text(encoding="utf-8"), inputs=params,
                  output_type=u.CustomMaterialOutputType.CMOT_FLOAT3)
    wire(node(u.MaterialExpressionWorldPosition, -1000, -300), custom, "P")
    wire(node(u.MaterialExpressionVertexNormalWS, -1000, -200), custom, "N")
    wire(node(u.MaterialExpressionCameraVectorWS, -1000, -100), custom, "V")
    wire(node(u.MaterialExpressionVectorParameter, -1000, 0, parameter_name="Foot", default_value=u.LinearColor(0, 0, 0, 0)), custom, "Foot")
    wire(node(u.MaterialExpressionVectorParameter, -1000, 120, parameter_name="Axis", default_value=u.LinearColor(0, 0, 1, 800)), custom, "Axis")
    wire(node(u.MaterialExpressionScalarParameter, -1000, 180, parameter_name="Length", default_value=1000.0), custom, "Len")
    wire(node(u.MaterialExpressionVectorParameter, -1000, 240, parameter_name="Colour", default_value=u.LinearColor(1, .7, .3, 1)), custom, "C")
    wire(node(u.MaterialExpressionPixelDepth, -1000, 360), custom, "D")
    wire(node(u.MaterialExpressionDepthFade, -1000, 460, fade_distance_default=60.0), custom, "Fade")
    if not lib.connect_material_property(custom, "", u.MaterialProperty.MP_EMISSIVE_COLOR):
        raise RuntimeError("beam emissive")
    lib.recompile_material(material)
    if not u.EditorAssetLibrary.save_loaded_asset(material, False):
        raise RuntimeError(path)
    u.log("ECLIPSE_SAVED " + path)


build_mote()
build_beam()
