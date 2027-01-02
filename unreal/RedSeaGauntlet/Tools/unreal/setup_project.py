# Unreal Editor Python: import Blender hero assets, build PBR materials, ocean material, and the Red Sea map.
# UnrealEditor-Cmd.exe RedSeaGauntlet.uproject -unattended -nop4 -ExecutePythonScript=Tools/unreal/setup_project.py

import os
import unreal

PROJECT_DIR = unreal.Paths.project_dir()
MESH_DIR = os.path.join(PROJECT_DIR, "SourceArt", "Meshes")
TEX_DIR = os.path.join(PROJECT_DIR, "SourceArt", "Textures")

ASSET_TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
EDITOR_ASSET = unreal.EditorAssetLibrary


def ensure_dir(path):
    if not EDITOR_ASSET.does_directory_exist(path):
        EDITOR_ASSET.make_directory(path)


def import_file(src, dest_path, dest_name):
    if not os.path.isfile(src):
        unreal.log_warning("Missing source file: " + src)
        return None
    task = unreal.AssetImportTask()
    task.filename = src
    task.destination_path = dest_path
    task.destination_name = dest_name
    task.automated = True
    task.save = True
    task.replace_existing = True
    ASSET_TOOLS.import_asset_tasks([task])
    asset_path = dest_path + "/" + dest_name
    if EDITOR_ASSET.does_asset_exist(asset_path):
        return EDITOR_ASSET.load_asset(asset_path)
    # FBX sometimes keeps the source stem
    stem = os.path.splitext(os.path.basename(src))[0]
    alt = dest_path + "/" + stem
    if EDITOR_ASSET.does_asset_exist(alt):
        return EDITOR_ASSET.load_asset(alt)
    unreal.log_warning("Import did not produce " + asset_path)
    return None


def import_texture(src, dest_name, srgb=True, normal=False):
    tex = import_file(src, "/Game/Textures", dest_name)
    if not tex:
        return None
    tex.set_editor_property("srgb", srgb)
    if normal:
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
        tex.set_editor_property("srgb", False)
    EDITOR_ASSET.save_asset(tex.get_path_name())
    return tex


def create_pbr_material(name, albedo, normal, orm):
    ensure_dir("/Game/Materials")
    path = "/Game/Materials/" + name
    if EDITOR_ASSET.does_asset_exist(path):
        mat = EDITOR_ASSET.load_asset(path)
    else:
        mat = ASSET_TOOLS.create_asset(name, "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
    if not mat:
        return None
    unreal.MaterialEditingLibrary.delete_all_material_expressions(mat)

    def sample(tex, x, y, sampler):
        node = unreal.MaterialEditingLibrary.create_material_expression(mat, unreal.MaterialExpressionTextureSample, x, y)
        if tex:
            node.texture = tex
        node.sampler_type = sampler
        return node

    alb = sample(albedo, -480, -120, unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    nrm = sample(normal, -480, 80, unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    packed = sample(orm, -480, 280, unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    unreal.MaterialEditingLibrary.connect_material_property(alb, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
    unreal.MaterialEditingLibrary.connect_material_property(nrm, "RGB", unreal.MaterialProperty.MP_NORMAL)
    unreal.MaterialEditingLibrary.connect_material_property(packed, "G", unreal.MaterialProperty.MP_ROUGHNESS)
    unreal.MaterialEditingLibrary.connect_material_property(packed, "B", unreal.MaterialProperty.MP_METALLIC)
    unreal.MaterialEditingLibrary.connect_material_property(packed, "R", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)
    try:
        mat.set_editor_property("used_with_nanite", True)
    except Exception:
        pass
    unreal.MaterialEditingLibrary.recompile_material(mat)
    EDITOR_ASSET.save_asset(path)
    return mat


def create_ocean_material():
    ensure_dir("/Game/Materials")
    path = "/Game/Materials/M_RedSeaOcean"
    if EDITOR_ASSET.does_asset_exist(path):
        mat = EDITOR_ASSET.load_asset(path)
    else:
        mat = ASSET_TOOLS.create_asset("M_RedSeaOcean", "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
    unreal.MaterialEditingLibrary.delete_all_material_expressions(mat)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    mat.set_editor_property("two_sided", True)

    deep = unreal.MaterialEditingLibrary.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -520, -80)
    deep.set_editor_property("constant", unreal.LinearColor(0.003, 0.028, 0.07, 1.0))
    shallow = unreal.MaterialEditingLibrary.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -520, 40)
    shallow.set_editor_property("constant", unreal.LinearColor(0.01, 0.16, 0.22, 1.0))
    fres = unreal.MaterialEditingLibrary.create_material_expression(mat, unreal.MaterialExpressionFresnel, -520, 180)
    lerp = unreal.MaterialEditingLibrary.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -260, 20)
    unreal.MaterialEditingLibrary.connect_material_expressions(deep, "", lerp, "A")
    unreal.MaterialEditingLibrary.connect_material_expressions(shallow, "", lerp, "B")
    unreal.MaterialEditingLibrary.connect_material_expressions(fres, "", lerp, "Alpha")
    unreal.MaterialEditingLibrary.connect_material_property(lerp, "", unreal.MaterialProperty.MP_BASE_COLOR)

    rough = unreal.MaterialEditingLibrary.create_material_expression(mat, unreal.MaterialExpressionConstant, -260, 200)
    rough.set_editor_property("r", 0.045)
    metal = unreal.MaterialEditingLibrary.create_material_expression(mat, unreal.MaterialExpressionConstant, -260, 280)
    metal.set_editor_property("r", 0.02)
    spec = unreal.MaterialEditingLibrary.create_material_expression(mat, unreal.MaterialExpressionConstant, -260, 360)
    spec.set_editor_property("r", 0.55)
    unreal.MaterialEditingLibrary.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    unreal.MaterialEditingLibrary.connect_material_property(metal, "", unreal.MaterialProperty.MP_METALLIC)
    unreal.MaterialEditingLibrary.connect_material_property(spec, "", unreal.MaterialProperty.MP_SPECULAR)

    sss = unreal.MaterialEditingLibrary.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -260, 440)
    sss.set_editor_property("constant", unreal.LinearColor(0.02, 0.35, 0.32, 1.0))
    unreal.MaterialEditingLibrary.connect_material_property(sss, "", unreal.MaterialProperty.MP_SUBSURFACE_COLOR)

    try:
        mat.set_editor_property("used_with_nanite", True)
    except Exception:
        pass
    unreal.MaterialEditingLibrary.recompile_material(mat)
    EDITOR_ASSET.save_asset(path)
    return mat


def assign_mesh_materials(mesh):
    if not mesh:
        return
    try:
        nanite = mesh.get_editor_property("nanite_settings")
        nanite.set_editor_property("enabled", False)
        mesh.set_editor_property("nanite_settings", nanite)
    except Exception as exc:
        unreal.log_warning("Nanite disable skipped: " + str(exc))
    try:
        slots = mesh.static_materials
        for index, slot in enumerate(slots):
            slot_name = str(slot.material_slot_name)
            mat_path = "/Game/Materials/M_" + slot_name
            if EDITOR_ASSET.does_asset_exist(mat_path):
                mesh.set_material(index, EDITOR_ASSET.load_asset(mat_path))
    except Exception as exc:
        unreal.log_warning("Material assign failed: " + str(exc))
    EDITOR_ASSET.save_asset(mesh.get_path_name())


def create_map():
    ensure_dir("/Game/Maps")
    map_path = "/Game/Maps/L_RedSea"
    subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if EDITOR_ASSET.does_asset_exist(map_path):
        subsystem.load_level(map_path)
    else:
        subsystem.new_level(map_path)

    actor_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

    def find_actor(cls):
        for actor in actor_sub.get_all_level_actors():
            if actor.get_class() == cls or actor.get_class().get_name() == cls.__name__:
                return actor
        return None

    def spawn(cls, loc, rot=None):
        existing = find_actor(cls)
        if existing:
            return existing
        rot = rot or unreal.Rotator(0, 0, 0)
        return actor_sub.spawn_actor_from_class(cls, loc, rot)

    spawn(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0))
    spawn(unreal.VolumetricCloud, unreal.Vector(0, 0, 0))
    sun = spawn(unreal.DirectionalLight, unreal.Vector(0, 0, 4000), unreal.Rotator(-46, 38, 0))
    if sun:
        light = sun.get_component_by_class(unreal.DirectionalLightComponent)
        if light:
            light.set_mobility(unreal.ComponentMobility.MOVABLE)
            light.set_intensity(10.0)
            light.set_atmosphere_sun_light(True)
    sky = spawn(unreal.SkyLight, unreal.Vector(0, 0, 200))
    if sky:
        comp = sky.get_component_by_class(unreal.SkyLightComponent)
        if comp:
            comp.set_mobility(unreal.ComponentMobility.MOVABLE)
            comp.set_intensity(1.15)
            comp.set_editor_property("real_time_capture", True)
    fog = spawn(unreal.ExponentialHeightFog, unreal.Vector(0, 0, 0))
    pp = spawn(unreal.PostProcessVolume, unreal.Vector(0, 0, 0))
    if pp:
        pp.set_editor_property("unbound", True)
        settings = pp.get_editor_property("settings")
        settings.set_editor_property("override_bloom_intensity", True)
        settings.set_editor_property("bloom_intensity", 0.28)
        settings.set_editor_property("override_auto_exposure_bias", True)
        settings.set_editor_property("auto_exposure_bias", 0.15)
        settings.set_editor_property("override_motion_blur_amount", True)
        settings.set_editor_property("motion_blur_amount", 0.0)
        pp.set_editor_property("settings", settings)

    try:
        spawn(unreal.WaterZone, unreal.Vector(0, 0, 0))
        spawn(unreal.WaterBodyOcean, unreal.Vector(0, 0, -80))
    except Exception as exc:
        unreal.log_warning("Water plugin actors skipped: " + str(exc))

    subsystem.save_current_level()
    EDITOR_ASSET.save_asset(map_path)


def main():
    ensure_dir("/Game/Meshes")
    ensure_dir("/Game/Textures")
    ensure_dir("/Game/Materials")
    ensure_dir("/Game/Maps")

    tex_names = [
        "hull", "deck", "white", "gunmetal", "wood", "skiff", "orange",
        "ctr_blue", "ctr_red", "ctr_orange", "ctr_green", "ctr_slate",
    ]
    imported = {}
    for name in tex_names:
        alb = import_texture(os.path.join(TEX_DIR, name + "_albedo.png"), "T_" + name + "_A", True, False)
        nrm = import_texture(os.path.join(TEX_DIR, name + "_normal.png"), "T_" + name + "_N", False, True)
        orm = import_texture(os.path.join(TEX_DIR, name + "_orm.png"), "T_" + name + "_ORM", False, False)
        imported[name] = create_pbr_material("M_" + name, alb, nrm, orm)

    create_ocean_material()

    meshes = ["SM_CargoShip", "SM_PirateSkiff", "SM_Turret50", "SM_WaterCannon"]
    for mesh_name in meshes:
        src = os.path.join(MESH_DIR, mesh_name + ".fbx")
        mesh = import_file(src, "/Game/Meshes", mesh_name)
        assign_mesh_materials(mesh)

    for asset_path in EDITOR_ASSET.list_assets("/Game/Meshes", recursive=True, include_folder=False):
        name = asset_path.split("/")[-1].split(".")[0]
        if not name.startswith("SM_"):
            EDITOR_ASSET.delete_asset(asset_path)

    create_map()
    unreal.log("Red Sea Gauntlet UE setup complete.")


if __name__ == "__main__":
    main()
