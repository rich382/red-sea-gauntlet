import unreal

EDITOR_ASSET = unreal.EditorAssetLibrary


def log(msg):
    unreal.log("[RSG-REPAIR] " + str(msg))


def enable_nanite_usage(mat):
    if not mat:
        return
    try:
        mat.set_editor_property("used_with_nanite", True)
    except Exception:
        pass
    try:
        unreal.MaterialEditingLibrary.recompile_material(mat)
    except Exception:
        pass
    EDITOR_ASSET.save_asset(mat.get_path_name())


def repair_materials():
    names = [
        "hull", "deck", "white", "gunmetal", "wood", "skiff", "orange", "glass",
        "ctr_blue", "ctr_red", "ctr_orange", "ctr_green", "ctr_slate", "RedSeaOcean",
    ]
    for name in names:
        path = "/Game/Materials/M_" + name
        if EDITOR_ASSET.does_asset_exist(path):
            mat = EDITOR_ASSET.load_asset(path)
            if name == "RedSeaOcean":
                try:
                    mat.set_editor_property("two_sided", True)
                except Exception:
                    pass
            enable_nanite_usage(mat)
            log("material " + path)


def repair_mesh(path):
    if not EDITOR_ASSET.does_asset_exist(path):
        log("missing " + path)
        return
    mesh = EDITOR_ASSET.load_asset(path)
    try:
        nanite = mesh.get_editor_property("nanite_settings")
        nanite.set_editor_property("enabled", False)
        mesh.set_editor_property("nanite_settings", nanite)
    except Exception as exc:
        log("nanite " + path + " " + str(exc))
    try:
        for index, slot in enumerate(mesh.static_materials):
            slot_name = str(slot.material_slot_name)
            mat_path = "/Game/Materials/M_" + slot_name
            if EDITOR_ASSET.does_asset_exist(mat_path):
                mesh.set_material(index, EDITOR_ASSET.load_asset(mat_path))
                log("%s slot %d -> %s" % (path, index, mat_path))
            else:
                log("%s slot %d missing %s" % (path, index, mat_path))
    except Exception as exc:
        log("assign " + path + " " + str(exc))
    EDITOR_ASSET.save_asset(path)


def repair_map():
    subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    subsystem.load_level("/Game/Maps/L_RedSea")
    actor_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    for actor in actor_sub.get_all_level_actors():
        name = actor.get_class().get_name()
        if name == "DirectionalLight":
            comp = actor.get_component_by_class(unreal.DirectionalLightComponent)
            if comp:
                comp.set_mobility(unreal.ComponentMobility.MOVABLE)
                comp.set_intensity(10.0)
                comp.set_atmosphere_sun_light(True)
                log("sun movable")
        elif name == "SkyLight":
            comp = actor.get_component_by_class(unreal.SkyLightComponent)
            if comp:
                comp.set_mobility(unreal.ComponentMobility.MOVABLE)
                comp.set_intensity(1.15)
                comp.set_editor_property("real_time_capture", True)
                log("skylight movable")
        elif name == "PostProcessVolume":
            actor.set_editor_property("unbound", True)
            settings = actor.get_editor_property("settings")
            settings.set_editor_property("override_auto_exposure_method", True)
            settings.set_editor_property("auto_exposure_method", unreal.AutoExposureMethod.AEM_HISTOGRAM)
            settings.set_editor_property("override_auto_exposure_bias", True)
            settings.set_editor_property("auto_exposure_bias", 0.35)
            settings.set_editor_property("override_bloom_intensity", True)
            settings.set_editor_property("bloom_intensity", 0.28)
            settings.set_editor_property("override_motion_blur_amount", True)
            settings.set_editor_property("motion_blur_amount", 0.0)
            actor.set_editor_property("settings", settings)
            log("post process updated")
    subsystem.save_current_level()
    EDITOR_ASSET.save_asset("/Game/Maps/L_RedSea")


def ensure_glass():
    path = "/Game/Materials/M_glass"
    if EDITOR_ASSET.does_asset_exist(path):
        enable_nanite_usage(EDITOR_ASSET.load_asset(path))
        return
    mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        "M_glass", "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew()
    )
    color = unreal.MaterialEditingLibrary.create_material_expression(
        mat, unreal.MaterialExpressionConstant3Vector, -320, 0
    )
    color.set_editor_property("constant", unreal.LinearColor(0.03, 0.07, 0.10, 1.0))
    unreal.MaterialEditingLibrary.connect_material_property(color, "", unreal.MaterialProperty.MP_BASE_COLOR)
    rough = unreal.MaterialEditingLibrary.create_material_expression(mat, unreal.MaterialExpressionConstant, -320, 140)
    rough.set_editor_property("r", 0.06)
    metal = unreal.MaterialEditingLibrary.create_material_expression(mat, unreal.MaterialExpressionConstant, -320, 220)
    metal.set_editor_property("r", 0.85)
    unreal.MaterialEditingLibrary.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    unreal.MaterialEditingLibrary.connect_material_property(metal, "", unreal.MaterialProperty.MP_METALLIC)
    enable_nanite_usage(mat)
    log("created M_glass")


def main():
    ensure_glass()
    repair_materials()
    for mesh_name in ["SM_CargoShip", "SM_PirateSkiff", "SM_Turret50", "SM_WaterCannon"]:
        repair_mesh("/Game/Meshes/" + mesh_name)
    repair_map()
    log("repair complete")


if __name__ == "__main__":
    main()
