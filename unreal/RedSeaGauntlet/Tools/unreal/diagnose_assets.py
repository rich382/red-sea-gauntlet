import unreal

def log(msg):
    unreal.log("[RSG-DIAG] " + str(msg))

for path in [
    "/Game/Meshes/SM_CargoShip.SM_CargoShip",
    "/Game/Meshes/SM_PirateSkiff.SM_PirateSkiff",
    "/Game/Meshes/SM_Turret50.SM_Turret50",
    "/Game/Meshes/SM_WaterCannon.SM_WaterCannon",
]:
    mesh = unreal.EditorAssetLibrary.load_asset(path)
    if not mesh:
        log("MISSING " + path)
        continue
    bounds = mesh.get_bounds()
    box = bounds.box_extent
    origin = bounds.origin
    log("%s origin=%s extent=%s sphere=%s nanite=%s mats=%s" % (
        path,
        origin,
        box,
        bounds.sphere_radius,
        mesh.get_editor_property("nanite_settings").get_editor_property("enabled") if mesh.get_editor_property("nanite_settings") else "?",
        mesh.get_num_sections(0) if hasattr(mesh, "get_num_sections") else "?",
    ))
    try:
        mats = mesh.static_materials
        for i, slot in enumerate(mats):
            mat = slot.material_interface
            log("  slot %d %s -> %s" % (i, slot.material_slot_name, mat.get_path_name() if mat else "None"))
    except Exception as exc:
        log("  materials error: " + str(exc))

for mat_path in [
    "/Game/Materials/M_hull.M_hull",
    "/Game/Materials/M_RedSeaOcean.M_RedSeaOcean",
    "/Game/Materials/M_skiff.M_skiff",
]:
    mat = unreal.EditorAssetLibrary.load_asset(mat_path)
    if not mat:
        log("MISSING " + mat_path)
        continue
    try:
        log("%s nanite=%s blend=%s" % (
            mat_path,
            mat.get_editor_property("used_with_nanite"),
            mat.get_editor_property("blend_mode"),
        ))
    except Exception as exc:
        log(mat_path + " props error: " + str(exc))

subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
subsystem.load_level("/Game/Maps/L_RedSea")
actor_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
for actor in actor_sub.get_all_level_actors():
    name = actor.get_class().get_name()
    loc = actor.get_actor_location()
    extra = ""
    if name == "DirectionalLight":
        comp = actor.get_component_by_class(unreal.DirectionalLightComponent)
        if comp:
            extra = " intensity=%s mobility=%s atmosphere=%s" % (
                comp.get_editor_property("intensity"),
                comp.get_editor_property("mobility"),
                comp.get_editor_property("atmosphere_sun_light"),
            )
    elif name == "SkyLight":
        comp = actor.get_component_by_class(unreal.SkyLightComponent)
        if comp:
            extra = " intensity=%s mobility=%s realtime=%s" % (
                comp.get_editor_property("intensity"),
                comp.get_editor_property("mobility"),
                comp.get_editor_property("real_time_capture"),
            )
    log("ACTOR %s loc=%s%s" % (name, loc, extra))

log("diagnose complete")
