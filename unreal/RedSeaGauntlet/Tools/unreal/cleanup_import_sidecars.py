import unreal

EDITOR_ASSET = unreal.EditorAssetLibrary
removed = 0
for asset_path in EDITOR_ASSET.list_assets("/Game/Meshes", recursive=True, include_folder=False):
    name = asset_path.split("/")[-1].split(".")[0]
    if name.startswith("SM_"):
        continue
    if EDITOR_ASSET.delete_asset(asset_path):
        removed += 1
        unreal.log("[RSG-CLEAN] deleted " + asset_path)
    else:
        unreal.log_warning("[RSG-CLEAN] could not delete " + asset_path)
unreal.log("[RSG-CLEAN] removed %d sidecar assets" % removed)
