"""0.12.0 content patch for an existing project: the builders never recreate existing assets, so 0.12.0 values that
must reach assets that already exist (and the hand-edited maps L_Gym / L_LDTest) are applied here. Idempotent; run in
the open editor (PIE stopped):
    python Tools/Editor/ue_remote.py --file Tools/Editor/hitmen_patch_0120.py
Every step is safe to re-run. To run some steps only:
    python Tools/Editor/ue_remote.py "import unreal; PATCH_STEPS = ['goobyr']; exec(open(unreal.Paths.project_dir() + 'Tools/Editor/hitmen_patch_0120.py').read())"
"""
import importlib
import os
import sys

import unreal
HERE = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Tools", "Editor")
if HERE not in sys.path:
    sys.path.append(HERE)

import hitmen_common
importlib.reload(hitmen_common)
from hitmen_common import log, LOG

STEPS = globals().get("PATCH_STEPS", [])
EAL = unreal.EditorAssetLibrary
VFX = "/Game/Vefects/"


def wanted(step):
    return not STEPS or step in STEPS


def load(asset_path):
    return EAL.load_asset(asset_path) if EAL.does_asset_exist(asset_path) else None


def save(asset):
    if asset:
        EAL.save_loaded_asset(asset, only_if_is_dirty=False)


def editor_subsystems():
    return (unreal.get_editor_subsystem(unreal.LevelEditorSubsystem),
            unreal.get_editor_subsystem(unreal.EditorActorSubsystem))


LOG.clear()

if wanted("goobyr"):
    # The Goobyr gun fires the critter itself, one per shot (no more canister bursting into five).
    old_path, new_path = "/Game/Hitmen/Characters/BP_Hamster", "/Game/Hitmen/Characters/Goobyr/BP_Goobyr"
    if load(old_path) and not EAL.does_asset_exist(new_path):
        EAL.rename_asset(old_path, new_path)
        if EAL.does_asset_exist(old_path):
            EAL.delete_asset(old_path)  # the redirector left behind (nothing referenced it)
    goobyr = load(new_path) or hitmen_common.make_blueprint("BP_Goobyr", "/Game/Hitmen/Characters/Goobyr", unreal.HitmenGoobyr)
    hitmen_common.set_props(hitmen_common.cdo(goobyr),
                            puff_fx=load(VFX + "Flipbook_VFX/Shared/Particles/Dust/OneShot/NS_Dust_Directional_Small_01_OS"))
    unreal.BlueprintEditorLibrary.compile_blueprint(goobyr)
    save(goobyr)
    folder = "/Game/Hitmen/Weapons/Blueprints"
    creature = load(folder + "/BP_Weapon_Creature") or hitmen_common.make_blueprint("BP_Weapon_Creature", folder, unreal.HitmenWeapon_Creature)
    save(creature)
    data = load("/Game/Hitmen/Data/Weapons/DA_Weapon_Goobyr")
    if data:
        hitmen_common.set_props(data, weapon_class=creature.generated_class(), creature_class=goobyr.generated_class(),
                                projectile_class=None, creature_launch_lift=250.0, projectile_speed=1300.0,
                                rounds_per_minute=120.0, start_ammo=8, max_ammo=16, ammo_per_pickup=4)
        save(data)
    log("goobyr: BP_Goobyr (Characters/Goobyr), BP_Weapon_Creature, DA_Weapon_Goobyr one per shot")

if wanted("gym_armoury"):
    # The Sword pedestal stayed on the slot the Goobyr gun was later given (the removed burst rifle left a hole):
    # move the Sword, its pedestal and its label to that free slot so every pedestal has one weapon and one label.
    les, eas = editor_subsystems()
    les.load_level("/Game/Hitmen/Maps/L_Gym")
    actors = eas.get_all_level_actors()
    sword_data = load("/Game/Hitmen/Data/Weapons/DA_Weapon_Sword")
    shared, free = unreal.Vector(1000, -2100, 0), unreal.Vector(200, -2600, 0)

    def near(actor, spot, radius=40.0):
        loc = actor.get_actor_location()
        return abs(loc.x - spot.x) < radius and abs(loc.y - spot.y) < radius

    def label_text(actor):
        return str(actor.text_render.get_editor_property("text")) if isinstance(actor, unreal.TextRenderActor) else ""

    sword = [a for a in actors if isinstance(a, unreal.HitmenWeaponPickup) and a.get_editor_property("weapon") == sword_data and near(a, shared)]
    occupied = [a for a in actors if isinstance(a, unreal.HitmenWeaponPickup) and near(a, free)]
    if sword and not occupied:
        label = [a for a in actors if label_text(a) == "SWORD" and near(a, shared)]
        pedestal = [a for a in actors if isinstance(a, unreal.StaticMeshActor) and near(a, shared, 20.0)
                    and a.get_actor_location().z < 120.0]
        moved = sword[:1] + label[:1] + pedestal[:1]
        for actor in moved:
            loc = actor.get_actor_location()
            actor.set_actor_location(unreal.Vector(free.x, free.y, loc.z), False, False)
        les.save_current_level()
        log("gym_armoury: moved", len(moved), "actors (sword, label, pedestal) to", free.x, free.y)
    else:
        log("gym_armoury: nothing to move")

for line in LOG:
    print(line)
