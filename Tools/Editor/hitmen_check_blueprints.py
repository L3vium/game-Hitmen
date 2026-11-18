"""Blueprints against docs/Conventions.md: every Blueprint under /Game/Hitmen goes through
UHitmenBlueprintGraphTools::AuditBlueprint (prefix, Event Tick in use, game mode casts, nodes outside comment boxes,
comment colours off the palette, delegate binds outside the Init graph, widgets reaching gameplay actors, a missing
Juice graph). Run in the open editor (PIE stopped):
    python Tools/Editor/ue_remote.py --file Tools/Editor/hitmen_check_blueprints.py
Ends with `problems N`. With ORGANIZE = True (set it before exec), each Blueprint is organized first
(UHitmenBlueprintGraphTools::OrganizeBlueprint: convention graphs, a colour-coded box around every loose event chain)
and saved; Blueprint Assist (F on a selection) still formats the nodes inside.
"""
import unreal

ROOT = globals().get("CHECK_ROOT", "/Game/Hitmen")
ORGANIZE = globals().get("ORGANIZE", False)
EAL = unreal.EditorAssetLibrary
TOOLS = unreal.HitmenBlueprintGraphTools

problems = 0
checked = 0
organized = 0
for asset_path in EAL.list_assets(ROOT, recursive=True, include_folder=False):
    data = EAL.find_asset_data(asset_path)
    kind = str(data.asset_class_path.asset_name)
    if kind not in ("Blueprint", "WidgetBlueprint", "AnimBlueprint"):
        continue
    bp = EAL.load_asset(asset_path)
    if not bp:
        continue
    checked += 1
    if ORGANIZE:
        boxes = TOOLS.organize_blueprint(bp)
        if boxes and boxes > 0:
            organized += 1
        EAL.save_loaded_asset(bp)
    for issue in TOOLS.audit_blueprint(bp):
        problems += 1
        print("BP", asset_path.split(".")[0], "-", issue)
print("checked", checked, "organized", organized)
print("problems", problems)
