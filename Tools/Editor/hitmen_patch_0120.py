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

COVER_STYLES = {
    # name: (mesh, material, segment, gap, height, depth, yaw jitter, scale jitter)
    "Jersey": ("/Engine/BasicShapes/Cube", "MI_Stone", 200.0, 4.0, 115.0, 45.0, 0.0, 0.0),
    "Sandbags": ("/Engine/BasicShapes/Cube", "MI_Sand", 60.0, 0.0, 115.0, 55.0, 6.0, 0.08),
    "Crates": ("/Engine/BasicShapes/Cube", "MI_Wood", 110.0, 12.0, 115.0, 70.0, 5.0, 0.06),
    "MetalBarrier": ("/Engine/BasicShapes/Cube", "MI_Metal", 150.0, 0.0, 115.0, 14.0, 0.0, 0.0),
    "Planter": ("/Engine/BasicShapes/Cube", "MI_Green", 150.0, 0.0, 115.0, 80.0, 0.0, 0.0),
}
COVER_FOLDER = "/Game/Hitmen/World/Cover"
STYLE_FOLDER = "/Game/Hitmen/Data/Cover"


def cover_class():
    bp = load(COVER_FOLDER + "/BP_CoverBarrier")
    return bp.generated_class() if bp else unreal.HitmenCoverBarrier


def place_barrier(loc, yaw, length, style, folder, label):
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    actor = eas.spawn_actor_from_class(cover_class(), unreal.Vector(*loc), unreal.Rotator(pitch=0, yaw=yaw, roll=0))
    if actor:
        actor.set_actor_label(label)
        actor.set_folder_path(folder)
        actor.set_editor_property("style", load(STYLE_FOLDER + "/DA_CoverStyle_" + style))
        actor.set_editor_property("length", float(length))
        actor.rebuild_pieces()
    return actor


def ground_at(world, x, y, start_z, ignore=()):
    hit = unreal.SystemLibrary.line_trace_single(world, unreal.Vector(x, y, start_z), unreal.Vector(x, y, start_z - 4000),
                                                 unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, True, list(ignore), unreal.DrawDebugTrace.NONE, True)
    if hit is None:
        return (None, None)
    t = hit.to_tuple()
    return (t[4].z, t[7].z) if t[0] else (None, None)


if wanted("cover"):
    # Cover barriers (AHitmenCoverBarrier): five looks as data assets, one Blueprint (Jersey by default).
    for name, (mesh, material, segment, gap, height, depth, yaw_jitter, scale_jitter) in COVER_STYLES.items():
        style = load(STYLE_FOLDER + "/DA_CoverStyle_" + name) or hitmen_common.make_data("DA_CoverStyle_" + name, STYLE_FOLDER, unreal.HitmenCoverStyle)
        hitmen_common.set_props(style, mesh=load(mesh), material=load("/Game/Hitmen/Materials/Instances/" + material),
                                mesh_size=unreal.Vector(100, 100, 100), segment_length=segment, piece_gap=gap, default_height=height,
                                default_depth=depth, yaw_jitter=yaw_jitter, scale_jitter=scale_jitter)
        save(style)
    barrier = load(COVER_FOLDER + "/BP_CoverBarrier") or hitmen_common.make_blueprint("BP_CoverBarrier", COVER_FOLDER, unreal.HitmenCoverBarrier)
    hitmen_common.set_props(hitmen_common.cdo(barrier), style=load(STYLE_FOLDER + "/DA_CoverStyle_Jersey"))
    unreal.BlueprintEditorLibrary.compile_blueprint(barrier)
    save(barrier)
    # Deeper crouch: the crouched body (hit boxes too) stays under the 110 cm capsule, so 115 cm cover hides it.
    for abp_path in ("/Game/Hitmen/Characters/Shared/Anims/ABP_HitmenCharacter",):
        abp = load(abp_path)
        if abp:
            d = unreal.get_default_object(abp.generated_class())
            hitmen_common.set_props(d, crouch_pelvis_drop=56.0, crouch_spine_lean=26.0)
            unreal.BlueprintEditorLibrary.compile_blueprint(abp)
            save(abp)
    log("cover: DA_CoverStyle_*", len(COVER_STYLES), "BP_CoverBarrier, deeper crouch pose")

# San Lazaro: barriers placed by zone on open, flat ground (both ends level, room on both faces), so guards and players
# can fight from cover in every area. (zone, centre x, centre y, half x, half y, count, yaw, trace start z, styles)
LDTEST_COVER_ZONES = [
    ("Market", -3950, 0, 600, 1500, 3, 0, 1500, ("Crates", "Sandbags")),
    ("Plain", 450, -500, 650, 2600, 5, 0, 3000, ("Jersey", "Sandbags")),
    ("PlainNorth", 900, 2600, 600, 1200, 2, 90, 3000, ("Jersey", "Crates")),
    ("GateCourt", 2700, -3000, 500, 600, 2, 0, 3000, ("Jersey", "Sandbags")),
    ("Estate", 5200, -3000, 1500, 1600, 4, 0, 3000, ("Planter", "MetalBarrier")),
    ("Garden", 5200, 600, 1500, 900, 2, 90, 3000, ("Planter",)),
    ("CaveHall", 3400, 7400, 700, 450, 2, 90, 450, ("Crates", "Sandbags")),
    ("CaveDen", 6400, 6900, 500, 400, 2, 0, 450, ("Crates",)),
]


def find_spot(world, cx, cy, hx, hy, yaw, length, start_z, rng, placed):
    import math
    for _ in range(80):
        x = cx + rng.uniform(-hx, hx)
        y = cy + rng.uniform(-hy, hy)
        if any(math.hypot(x - px, y - py) < 700 for px, py in placed):
            continue
        a = math.radians(yaw)
        dx, dy = math.cos(a) * length * 0.5, math.sin(a) * length * 0.5
        z0, n0 = ground_at(world, x - dx, y - dy, start_z)
        z1, n1 = ground_at(world, x + dx, y + dy, start_z)
        zc, nc = ground_at(world, x, y, start_z)
        if None in (z0, z1, zc) or abs(z0 - z1) > 12 or abs(zc - z0) > 12 or min(n0, n1, nc) < 0.97:
            continue
        # Room around: nothing in the barrier's footprint grown 1.5 m on both faces, up to 2.4 m high.
        # (from 30 cm up: the flat ground under it never counts, walls and terrain sides do)
        center = unreal.Vector(x, y, zc + 140)
        extent = unreal.Vector(length * 0.5 + 60, 160, 110)
        hits = unreal.SystemLibrary.box_overlap_actors(world, center, extent, [unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY1, unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY2], None, [])
        if hits:
            continue
        return x, y, zc
    return None


if wanted("cover_ldtest"):
    import random
    les, eas = editor_subsystems()
    les.load_level("/Game/Hitmen/Maps/L_LDTest")
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    existing = [a for a in eas.get_all_level_actors() if isinstance(a, unreal.HitmenCoverBarrier)]
    if existing:
        log("cover_ldtest: already", len(existing), "barriers")
    else:
        rng = random.Random(120)
        total = 0
        for zone, cx, cy, hx, hy, count, yaw, start_z, styles in LDTEST_COVER_ZONES:
            placed = []
            for i in range(count):
                length = 300.0 if i % 2 == 0 else 400.0
                turn = yaw + rng.uniform(-20, 20)
                spot = find_spot(world, cx, cy, hx, hy, turn, length, start_z, rng, placed)
                if not spot:
                    log("cover_ldtest: no room in", zone, "for barrier", i)
                    continue
                placed.append(spot[:2])
                place_barrier(spot, turn, length, styles[i % len(styles)], "Gameplay/Cover/" + zone, "Cover_%s_%d" % (zone, i))
                total += 1
        les.save_current_level()
        log("cover_ldtest: placed", total, "barriers")

if wanted("cover_gym"):
    # Gym cover range (free floor between the armoury and the abilities): one barrier of each style across a lane run
    # east to west, two armed guards on duty behind the west ones, facing east (away from the other stations).
    import hitmen_levels
    importlib.reload(hitmen_levels)
    les, eas = editor_subsystems()
    les.load_level("/Game/Hitmen/Maps/L_Gym")
    if any(isinstance(a, unreal.HitmenCoverBarrier) for a in eas.get_all_level_actors()):
        log("cover_gym: already there")
    else:
        G = "Gym/Cover"
        layout = [(1050, -1500, 300, "Jersey"), (1050, -900, 300, "Sandbags"), (1750, -1250, 400, "Crates"),
                  (1750, -650, 300, "MetalBarrier"), (2600, -1400, 300, "Planter")]
        for i, (x, y, length, style) in enumerate(layout):
            place_barrier((x, y, 0), 90, length, style, G, "Cover_" + style)
            hitmen_levels.label(x, y, 115, style.upper(), 22, yaw=-90.0, folder="Labels")
        hitmen_levels.npc("rifle", (850, -1500, 0), 0, stationary=True, folder="AI/Cover")
        hitmen_levels.npc("smg", (850, -900, 0), 0, stationary=True, folder="AI/Cover")
        hitmen_levels.label(1750, -1950, 260, "COVER  crouch behind 115 cm cover, aim to pop up", 34)
        les.save_current_level()
        log("cover_gym: 5 barriers, 2 guards")

if wanted("cover_rebuild"):
    # After a style change: every barrier in the two maps lays its pieces again.
    les, eas = editor_subsystems()
    for level in ("/Game/Hitmen/Maps/L_Gym", "/Game/Hitmen/Maps/L_LDTest"):
        les.load_level(level)
        barriers = [a for a in eas.get_all_level_actors() if isinstance(a, unreal.HitmenCoverBarrier)]
        for barrier in barriers:
            barrier.rebuild_pieces()
        les.save_current_level()
        log("cover_rebuild:", level.split("/")[-1], len(barriers), "barriers")

for line in LOG:
    print(line)
