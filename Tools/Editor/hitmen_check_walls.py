"""Walkable wall tops: every long, thin box (a wall: at least 3x longer than deep) whose top is deep enough to stand on
(40 cm, MinStandDepth) and within reach (a jump and a grab: 324 cm above the ground beside it) is a problem: players
should climb over walls, never walk along them. Blocks meant to be stood on (gym metrics, retaining walls of the
terraces, ledges, planks) are allowed by folder. Run in the open editor (PIE stopped):
    python Tools/Editor/ue_remote.py --file Tools/Editor/hitmen_check_walls.py
Ends with `problems N`.
"""
import unreal

MAPS = globals().get("CHECK_MAPS", ["/Game/Hitmen/Maps/L_Gym", "/Game/Hitmen/Maps/L_LDTest"])
STAND_DEPTH = 40.0
REACH = 324.0
ALLOWED = ("Gym/Movement", "Gym/Parkour", "Village/Terrace", "Village/Ledges", "Village/Planks", "Village/Roofs", "Ravine", "Gym/Cover",
           "Gameplay/Cover", "Cave/RidgeRoute", "LD", "Village/Market", "Estate/FrontGarden", "Tunnel/Shafts", "Cave/Vents", "Estate/Dining")
# Terrace retaining walls: their top is the terrace above.
ALLOWED_PARTS = ("/Retaining",)

les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
problems = 0
for level in MAPS:
    les.load_level(level)
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    for actor in eas.get_all_level_actors():
        if not isinstance(actor, unreal.StaticMeshActor):
            continue
        mesh = actor.static_mesh_component.get_editor_property("static_mesh")
        folder = str(actor.get_folder_path())
        if not mesh or mesh.get_name() != "Cube" or folder.startswith(ALLOWED) or any(part in folder for part in ALLOWED_PARTS):
            continue
        scale = actor.get_actor_scale3d()
        sx, sy, sz = abs(scale.x) * 100, abs(scale.y) * 100, abs(scale.z) * 100
        depth, length = min(sx, sy), max(sx, sy)
        if depth < STAND_DEPTH or length < 3 * depth or sz < 60:
            continue
        loc = actor.get_actor_location()
        top = loc.z + sz / 2
        # The ground beside it (off its long side).
        side = actor.get_actor_right_vector() if sx >= sy else actor.get_actor_forward_vector()
        probe = unreal.Vector(loc.x + side.x * (depth / 2 + 60), loc.y + side.y * (depth / 2 + 60), top + 50)
        hit = unreal.SystemLibrary.line_trace_single(world, probe, unreal.Vector(probe.x, probe.y, top - 3000), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, True, [actor], unreal.DrawDebugTrace.NONE, True)
        if not hit:
            continue
        ground = hit.to_tuple()[4].z
        if 55.0 < top - ground <= REACH:
            problems += 1
            print("WALKABLE WALL TOP", level.split("/")[-1], actor.get_actor_label(), folder, "depth %d height %d" % (depth, top - ground))
print("problems", problems)
