"""Overlapping labels: every text render in L_Gym and L_LDTest (or the maps in CHECK_MAPS) closer than 80 cm in XY and
40 cm in height to another one is a problem (two labels printed on top of each other). Texts that belong to the same
station stack one above the other, so they never count. Run in the open editor (PIE stopped):
    python Tools/Editor/ue_remote.py --file Tools/Editor/hitmen_check_labels.py
Ends with `problems N`.
"""
import unreal

MAPS = globals().get("CHECK_MAPS", ["/Game/Hitmen/Maps/L_Gym", "/Game/Hitmen/Maps/L_LDTest"])
MIN_XY, MIN_Z = 80.0, 40.0

les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
problems = 0
for level in MAPS:
    les.load_level(level)
    labels = [a for a in eas.get_all_level_actors() if isinstance(a, unreal.TextRenderActor)]
    for i, a in enumerate(labels):
        la = a.get_actor_location()
        for b in labels[i + 1:]:
            lb = b.get_actor_location()
            if ((la.x - lb.x) ** 2 + (la.y - lb.y) ** 2) ** 0.5 < MIN_XY and abs(la.z - lb.z) < MIN_Z:
                problems += 1
                print("OVERLAP", level.split("/")[-1], str(a.text_render.get_editor_property("text")), "/",
                      str(b.text_render.get_editor_property("text")), "at", round(la.x), round(la.y), round(la.z))
    print(level.split("/")[-1], len(labels), "labels")
print("problems", problems)
