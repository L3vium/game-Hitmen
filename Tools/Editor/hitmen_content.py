"""Hitmen content builder: input, materials, data assets and Blueprint children of every
C++ gameplay class, with placeholder engine shapes the team replaces later."""
import os
import unreal
from hitmen_common import *

# ---------------------------------------------------------------------------------------------
# Input (AZERTY defaults, every key player-mappable)
# ---------------------------------------------------------------------------------------------

ACTIONS = {
    # name: (value type, [(mapping name, display, key, modifiers)])
    "IA_Move": ("2d", [("MoveForward", "Move forward", "Z", ["swizzle"]),
                       ("MoveBackward", "Move backward", "S", ["swizzle", "negate"]),
                       ("MoveLeft", "Move left", "Q", ["negate"]),
                       ("MoveRight", "Move right", "D", [])]),
    "IA_Look": ("2d", [("Look", "Look", "Mouse2D", [])]),
    "IA_Jump": ("bool", [("Jump", "Jump / climb", "SpaceBar", [])]),
    "IA_Crouch": ("bool", [("Crouch", "Crouch / slide", "LeftControl", [])]),
    "IA_Sprint": ("bool", [("Sprint", "Sprint", "LeftShift", [])]),
    "IA_Fire": ("bool", [("Fire", "Fire / punch", "LeftMouseButton", [])]),
    "IA_Aim": ("bool", [("Aim", "Aim", "RightMouseButton", [])]),
    "IA_Interact": ("bool", [("Interact", "Interact / throw", "F", [])]),
    "IA_MoveAbility": ("bool", [("MoveAbility", "Move ability", "E", [])]),
    "IA_ManipulationAbility": ("bool", [("ManipulationAbility", "Manipulation ability", "A", [])]),
    "IA_SwitchSlot": ("1d", [("SwitchSlot", "Switch weapon", "MouseWheelAxis", [])]),
    "IA_Sightroom": ("bool", [("Sightroom", "Sightroom", "Tab", [])]),
    "IA_EmoteWheel": ("bool", [("EmoteWheel", "Emote wheel", "R", [])]),
    "IA_Pause": ("bool", [("Pause", "Pause", "Escape", []), ("PauseAlt", "Pause (alt)", "P", [])]),
    "IA_SpectatorMode": ("bool", [("SpectatorMode", "Player view: first / third person", "V", [])]),
    "IA_Confirm": ("bool", [("Confirm", "Confirm / back to the lobby", "Enter", [])]),
}

# Watching (IMC_Spectator, above the game while spectating): free fly like the Unreal editor on AZERTY (E up, A down),
# the views (1 player view, 2 split screen, 3 free fly) and the overlays (N players, B watchers).
SPECTATOR_ACTIONS = {
    "IA_SpectatorUp": ("bool", [("SpectatorUp", "Fly up", "SpaceBar", []), ("SpectatorUpAlt", "Fly up (alt)", "E", [])]),
    "IA_SpectatorDown": ("bool", [("SpectatorDown", "Fly down", "LeftControl", []), ("SpectatorDownAlt", "Fly down (alt)", "A", [])]),
    "IA_SpectatorFast": ("bool", [("SpectatorFast", "Fly faster", "LeftShift", [])]),
    "IA_SpectatorPlayerView": ("bool", [("SpectatorPlayerView", "Player view", "One", [])]),
    "IA_SpectatorSplitView": ("bool", [("SpectatorSplitView", "Split screen", "Two", [])]),
    "IA_SpectatorFreeView": ("bool", [("SpectatorFreeView", "Free fly", "Three", [])]),
    "IA_WatcherPlayers": ("bool", [("WatcherPlayers", "Show / hide players", "N", [])]),
    "IA_WatcherWatchers": ("bool", [("WatcherWatchers", "Show / hide watchers", "B", [])]),
}

# Options > Controls sections (PlayerMappableKeySettings.DisplayCategory).
INPUT_CATEGORIES = {
    "IA_Move": "Movement", "IA_Jump": "Movement", "IA_Crouch": "Movement", "IA_Sprint": "Movement",
    "IA_Fire": "Combat", "IA_Aim": "Combat", "IA_SwitchSlot": "Combat",
    "IA_MoveAbility": "Abilities", "IA_ManipulationAbility": "Abilities", "IA_Sightroom": "Abilities",
    "IA_Interact": "Interaction", "IA_EmoteWheel": "Interaction",
    "IA_SpectatorMode": "Spectator", "IA_SpectatorUp": "Spectator", "IA_SpectatorDown": "Spectator", "IA_SpectatorFast": "Spectator",
    "IA_SpectatorPlayerView": "Spectator", "IA_SpectatorSplitView": "Spectator", "IA_SpectatorFreeView": "Spectator",
    "IA_WatcherPlayers": "Spectator", "IA_WatcherWatchers": "Spectator",
    "IA_Pause": "Menus", "IA_Confirm": "Menus",
}
# Not rebindable (the mouse axis).
FIXED_INPUTS = {"IA_Look"}

VALUE_TYPES = {
    "bool": unreal.InputActionValueType.BOOLEAN,
    "1d": unreal.InputActionValueType.AXIS1D,
    "2d": unreal.InputActionValueType.AXIS2D,
}


def fill_mapping_context(imc, action_defs, actions):
    """Maps every key of action_defs into imc, with modifiers and player-mappable settings (name, display name,
    Options category)."""
    imc.unmap_all()
    for name, (_, mappings) in action_defs.items():
        for mapping_name, display, key_name, modifiers in mappings:
            imc.map_key(actions[name], key(key_name))
    # Second pass: modifiers and player-mappable settings on each mapping.
    data = imc.get_editor_property("default_key_mappings")
    mapping_list = list(data.get_editor_property("mappings"))
    lookup = {}
    for name, (_, mappings) in action_defs.items():
        for mapping_name, display, key_name, modifiers in mappings:
            lookup[(name, key_name)] = (mapping_name, display, modifiers)
    rebuilt = []
    for mapping in mapping_list:
        action = mapping.get_editor_property("action")
        key_name = mapping.get_editor_property("key").get_editor_property("key_name")
        entry = lookup.get((action.get_name(), str(key_name)))
        if entry:
            mapping_name, display, modifiers = entry
            mods = []
            for mod in modifiers:
                if mod == "swizzle":
                    mods.append(unreal.new_object(unreal.InputModifierSwizzleAxis, outer=imc))
                elif mod == "negate":
                    mods.append(unreal.new_object(unreal.InputModifierNegate, outer=imc))
            mapping.set_editor_property("modifiers", mods)
            if action.get_name() in FIXED_INPUTS:
                mapping.set_editor_property("setting_behavior", unreal.PlayerMappableKeySettingBehaviors.IGNORE_SETTINGS)
            else:
                settings = unreal.new_object(unreal.PlayerMappableKeySettings, outer=imc)
                settings.set_editor_property("name", mapping_name)
                settings.set_editor_property("display_name", display)
                settings.set_editor_property("display_category", INPUT_CATEGORIES.get(action.get_name(), "Other"))
                mapping.set_editor_property("setting_behavior", unreal.PlayerMappableKeySettingBehaviors.OVERRIDE_SETTINGS)
                mapping.set_editor_property("player_mappable_key_settings", settings)
        rebuilt.append(mapping)
    data.set_editor_property("mappings", rebuilt)
    imc.set_editor_property("default_key_mappings", data)
    save(imc)
    return rebuilt


def build_input():
    folder = path("Input", "Actions")
    actions = {}
    for name, (value_type, _) in list(ACTIONS.items()) + list(SPECTATOR_ACTIONS.items()):
        ia = create(name, folder, unreal.InputAction, unreal.InputAction_Factory())
        set_props(ia, value_type=VALUE_TYPES[value_type])
        save(ia)
        actions[name] = ia

    imc = create("IMC_Gameplay", path("Input", "Contexts"), unreal.InputMappingContext, unreal.InputMappingContext_Factory())
    rebuilt = fill_mapping_context(imc, ACTIONS, actions)
    spectator = create("IMC_Spectator", path("Input", "Contexts"), unreal.InputMappingContext, unreal.InputMappingContext_Factory())
    spectator_rebuilt = fill_mapping_context(spectator, SPECTATOR_ACTIONS, actions)
    log("input: actions", len(actions), "mappings", len(rebuilt), "spectator", len(spectator_rebuilt))
    return actions, imc, spectator


# ---------------------------------------------------------------------------------------------
# Physical materials and materials
# ---------------------------------------------------------------------------------------------

def build_physical_materials():
    folder = path("Physics")
    surfaces = {"PM_Grass": unreal.PhysicalSurface.SURFACE_TYPE1, "PM_Stone": unreal.PhysicalSurface.SURFACE_TYPE2,
                "PM_Sand": unreal.PhysicalSurface.SURFACE_TYPE3, "PM_Wood": unreal.PhysicalSurface.SURFACE_TYPE4,
                "PM_Metal": unreal.PhysicalSurface.SURFACE_TYPE5, "PM_Tile": unreal.PhysicalSurface.SURFACE_TYPE6}
    result = {}
    for name, surface in surfaces.items():
        pm = create(name, folder, unreal.PhysicalMaterial, unreal.PhysicalMaterialFactoryNew())
        set_props(pm, surface_type=surface)
        save(pm)
        result[name] = pm
    return result


def new_material(name, folder):
    mat = create(name, folder, unreal.Material, unreal.MaterialFactoryNew())
    MEL.delete_all_material_expressions(mat)
    return mat


CAMERA_RING_HLSL = """float3 eye = Eye.xyz;
float3 fwd = normalize(Fwd.xyz);
float3 d = P.xyz - eye;
float dist = max(length(d), 1.0);
float3 dir = d / dist;
float ang = acos(clamp(dot(dir, fwd), -1.0, 1.0));
float halfAngle = acos(clamp(CosHalf, -1.0, 1.0));
// Distance in cm, across the surface, from the edge of the camera cone (negative inside).
float edge = (ang - halfAngle) * dist;
float inside = step(ang, halfAngle);
// The edge: a crisp line where the light stops.
float ring = saturate(1.0 - abs(edge + 3.0) / 2.5);
// Electronic look: a dashed second ring that slowly turns, and faint moving scanlines.
float3 upRef = abs(fwd.z) < 0.99 ? float3(0, 0, 1) : float3(1, 0, 0);
float3 right = normalize(cross(upRef, fwd));
float3 up = cross(fwd, right);
float az = atan2(dot(dir, up), dot(dir, right));
float dashes = step(0.4, frac(az * 32.0 / 6.2831853 + T * 0.12));
float inner = saturate(1.0 - abs(edge + 16.0) / 1.5) * dashes;
float scan = inside * step(0.9, frac((P.x + P.y) / 22.0 - T * 0.6)) * 0.07;
// Detection meter: fills from the edge toward the centre as the camera builds up.
float fill = inside * step(1.0 - Progress, ang / max(halfAngle, 0.001)) * step(0.004, Progress) * 0.28;
// Walls and obstacles between the camera and this point hide the zone: march the global distance field from the
// point toward the lens (camera-relative positions, as the distance field wants them).
float3 toEye = EyeRel - PRel;
float len = length(toEye);
float3 rd = toEye / max(len, 1.0);
float t = 25.0;
float visible = 1.0;
for (int i = 0; i < 48; i++)
{
    if (t > len - 25.0) { break; }
    float sd = GetDistanceToNearestSurfaceGlobal(PRel + rd * t);
    if (sd < 2.0) { visible = 0.0; break; }
    t += max(sd, 6.0);
}
return saturate(ring * 0.95 + inner * 0.55 + scan + fill) * saturate(A * 2.5) * visible + DF * 0.0;"""


def build_camera_ring():
    """Security camera floor ring (deferred decal): the material tests the camera's own cone per pixel (parameters Eye,
    Forward, CosHalfAngle set by AHitmenSecurityCamera), so the ring sits exactly where the light ends. A dashed
    inner ring, faint scanlines and a fill growing with Progress (the detection meter); Color follows the light."""
    ring = new_material("M_Hitmen_CameraRing", path("Materials", "Master"))
    set_props(ring, blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT, material_domain=unreal.MaterialDomain.MD_DEFERRED_DECAL)  # blend first: a decal must be translucent

    def param(cls, name, default, x, y):
        node = MEL.create_material_expression(ring, cls, x, y)
        set_props(node, parameter_name=name, default_value=default)
        return node

    color = param(unreal.MaterialExpressionVectorParameter, "Color", unreal.LinearColor(1, 1, 1, 0.35), -700, -200)
    eye = param(unreal.MaterialExpressionVectorParameter, "Eye", unreal.LinearColor(0, 0, 0, 0), -700, 0)
    forward = param(unreal.MaterialExpressionVectorParameter, "Forward", unreal.LinearColor(1, 0, 0, 0), -700, 150)
    cos_half = param(unreal.MaterialExpressionScalarParameter, "CosHalfAngle", 0.956, -700, 300)
    progress = param(unreal.MaterialExpressionScalarParameter, "Progress", 0.0, -700, 400)
    world = MEL.create_material_expression(ring, unreal.MaterialExpressionWorldPosition, -700, 500)
    time = MEL.create_material_expression(ring, unreal.MaterialExpressionTime, -700, 600)
    # Camera-relative positions for the distance-field occlusion march (and a distance-field node so the material
    # compiles with the global distance field available).
    world_rel = MEL.create_material_expression(ring, unreal.MaterialExpressionWorldPosition, -900, 700)
    set_props(world_rel, world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_CAMERA_RELATIVE)
    cam_pos = MEL.create_material_expression(ring, unreal.MaterialExpressionCameraPositionWS, -1100, 800)
    eye_rel = MEL.create_material_expression(ring, unreal.MaterialExpressionSubtract, -900, 850)
    MEL.connect_material_expressions(eye, "", eye_rel, "A")
    MEL.connect_material_expressions(cam_pos, "", eye_rel, "B")
    df_node = MEL.create_material_expression(ring, unreal.MaterialExpressionDistanceToNearestSurface, -700, 950)
    mask = MEL.create_material_expression(ring, unreal.MaterialExpressionCustom, -300, 200)
    inputs = []
    for input_name in ("P", "Eye", "Fwd", "CosHalf", "Progress", "T", "A", "PRel", "EyeRel", "DF"):
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", input_name)
        inputs.append(ci)
    set_props(mask, output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT1, description="CameraRing", inputs=inputs, code=CAMERA_RING_HLSL)
    for node, pin, input_name in ((world, "", "P"), (eye, "", "Eye"), (forward, "", "Fwd"), (cos_half, "", "CosHalf"),
                                  (progress, "", "Progress"), (time, "", "T"), (color, "A", "A"), (world_rel, "", "PRel"),
                                  (eye_rel, "", "EyeRel"), (df_node, "", "DF")):
        MEL.connect_material_expressions(node, pin, mask, input_name)
    glow = MEL.create_material_expression(ring, unreal.MaterialExpressionMultiply, -300, -200)
    set_props(glow, const_b=2.0)
    MEL.connect_material_expressions(color, "", glow, "A")
    MEL.connect_material_property(color, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(glow, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.connect_material_property(mask, "", unreal.MaterialProperty.MP_OPACITY)
    MEL.recompile_material(ring)
    save(ring)
    return ring


# Interactable marker kinds (Interactables map layer, Project Settings -> Hitmen -> Maps): kind -> (legend name, colour,
# shape, legend order, interactable classes whose Blueprints get the kind on their MapMarker component).
INTERACTABLE_MARKERS = {
    "HidingSpot": ("Hiding spots", (0.3, 0.85, 0.8), "SQUARE", 30, ("HitmenHidingSpot",)),
    "Distraction": ("Distractions", (0.75, 0.55, 1.0), "RING", 31, ("HitmenDistraction",)),
    "Container": ("Containers", (0.95, 0.6, 0.25), "SQUARE", 32, ("HitmenContainer",)),
    "Keycard": ("Keycards", (0.3, 0.6, 1.0), "TRIANGLE", 33, ("HitmenKeycardPickup",)),
    "Device": ("Security devices", (0.45, 0.85, 0.4), "TRIANGLE", 34, ("HitmenControlConsole", "HitmenHackPanel", "HitmenCircuitBreaker")),
    "Hazard": ("Hazards", (1.0, 0.4, 0.3), "RING", 35, ("HitmenPoisonableDrink", "HitmenExplosiveBarrel", "HitmenChandelier")),
}


def build_map_markers():
    """Map marker kinds (minimap, pause map, legend) and the fixtures that carry them. A new kind: duplicate a
    DA_MapMarker_*, set its name, colour, shape and layer; give an actor a HitmenMapMarker component (every interactable
    has one) and pick the kind. Layers: objectives always draw, NPC and Interactables follow Project Settings -> Maps."""
    folder = path("Data", "MapMarkers")
    kinds = {
        "RetrievalPoint": dict(display_name=unreal.Text("Retrieval points"), color=unreal.LinearColor(1.0, 0.78, 0.1, 1.0),
                               shape=unreal.HitmenMapMarkerShape.SQUARE, size=14.0, minimap_scale=0.8, show_on_minimap=True,
                               clamp_to_minimap_edge=True, show_on_pause_map=True, show_in_legend=True, legend_order=10,
                               layer=unreal.HitmenMapLayer.OBJECTIVE),
        "Camera": dict(display_name=unreal.Text("Cameras"), color=unreal.LinearColor(0.75, 0.75, 0.8, 1.0),
                       shape=unreal.HitmenMapMarkerShape.TRIANGLE, size=11.0, minimap_scale=0.8, show_on_minimap=True,
                       clamp_to_minimap_edge=False, show_on_pause_map=True, show_in_legend=True, legend_order=20,
                       layer=unreal.HitmenMapLayer.NPC),
    }
    for name, (label, rgb, shape, order, _classes) in INTERACTABLE_MARKERS.items():
        kinds[name] = dict(display_name=unreal.Text(label), color=unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1.0),
                           shape=getattr(unreal.HitmenMapMarkerShape, shape), size=9.0, minimap_scale=0.8,
                           show_on_minimap=True, clamp_to_minimap_edge=False, show_on_pause_map=True, show_in_legend=True,
                           legend_order=order, layer=unreal.HitmenMapLayer.INTERACTABLES)
    assets = {}
    for name, props in kinds.items():
        data = make_data("DA_MapMarker_" + name, folder, unreal.HitmenMapMarkerType)
        set_props(data, **props)
        save(data)
        assets[name] = data
    for bp_path, kind in ((path("World", "Spawning", "BP_RetrievalPoint"), "RetrievalPoint"),
                          (path("World", "Interactables", "Security", "BP_SecurityCamera"), "Camera")):
        bp = load(bp_path)
        marker = component(cdo(bp), "map_marker") if bp else None
        if marker:
            marker.set_editor_property("type", assets[kind])
            save(bp)
    set_interactable_markers(assets)
    return assets


def set_interactable_markers(assets):
    """Every interactable Blueprint under World/ of a class in INTERACTABLE_MARKERS gets that marker kind."""
    classes = [(getattr(unreal, cls, None), kind) for kind, entry in INTERACTABLE_MARKERS.items() for cls in entry[4]]
    done = []
    for asset_path in unreal.EditorAssetLibrary.list_assets(path("World"), recursive=True, include_folder=False):
        data = unreal.EditorAssetLibrary.find_asset_data(asset_path)
        if str(data.asset_class_path.asset_name) != "Blueprint":
            continue
        bp = unreal.EditorAssetLibrary.load_asset(asset_path)
        generated = gen_class(bp)
        default = unreal.get_default_object(generated) if generated else None
        if not isinstance(default, unreal.HitmenInteractableBase):
            continue
        kind = next((k for cls, k in classes if cls and isinstance(default, cls)), None)
        marker = component(default, "map_marker")
        if not marker:
            continue
        wanted = assets.get(kind) if kind else None
        if marker.get_editor_property("type") != wanted:
            marker.set_editor_property("type", wanted)
            unreal.BlueprintEditorLibrary.compile_blueprint(bp)
            save(bp)
        if kind:
            done.append(bp.get_name() + ":" + kind)
    log("map markers on interactables:", ", ".join(sorted(done)))


SIGHTROOM_HLSL = """// Stencil (Sightroom values 1-4 only; 5-6 belong to PP_Markers): 4 sub-pixel taps give an anti-aliased coverage
// (the stencil is at render resolution and point sampled, so a single tap shows its pixels); 8 taps 1.5 px out draw a
// thin outline that keeps far enemies readable as sharp dots. The nearest highlighted custom depth among the taps places
// the object in the world, so its distance to you (not the wall in front of it) decides how lit it is.
float2 taps[4] = { float2(-0.35, -0.35), float2(0.35, -0.35), float2(-0.35, 0.35), float2(0.35, 0.35) };
float sv = 0.0;
float cov = 0.0;
float objDepth = 1.0e9;
for (int i = 0; i < 4; i++)
{
    float v = round(SceneTextureFetch(PPI_CustomStencil, taps[i]).r);
    float m = step(0.5, v) * step(v, 4.5);
    cov += m;
    sv = max(sv, v * m);
    objDepth = m > 0.5 ? min(objDepth, SceneTextureFetch(PPI_CustomDepth, taps[i]).r) : objDepth;
}
cov *= 0.25;
float ring = 0.0;
for (int j = 0; j < 8; j++)
{
    float a = j * 0.7853982;
    float2 o = float2(cos(a), sin(a)) * 1.5;
    float v = round(SceneTextureFetch(PPI_CustomStencil, o).r);
    float m = step(0.5, v) * step(v, 4.5);
    ring = max(ring, m);
    sv = max(sv, v * m);
    objDepth = m > 0.5 ? min(objDepth, SceneTextureFetch(PPI_CustomDepth, o).r) : objDepth;
}
float s = sv;
float edge = ring * (1.0 - cov);
// Usable objects (2) only where they are really in view: their custom depth must be the nearest surface (outline
// pixels compare the object's depth with what lies behind them, so the outline stays on visible edges only).
float seen = step(objDepth, SceneDepth.r + 2.0 + SceneDepth.r * 0.002);
float objectMask = (s > 1.5 && s < 2.5) ? seen : 1.0;
cov *= objectMask;
edge *= objectMask;

float3 base = Scene.rgb;
float lum = dot(base, float3(0.3, 0.59, 0.11));
// Same distance as the C++ (horizontal + |height| x HeightWeight) so highlights appear with the front.
float d = length(WP.xy - Origin.xy) + abs(WP.z - Origin.z) * HeightWeight;
// Inside the wave, then the whole map fades in over the end of the wave.
float inside = max(saturate((Radius - d) / 250.0), smoothstep(0.55, 1.0, Progress));
float3 cool = lum.xxx * float3(0.42, 0.5, 0.62);
float3 c = lerp(base, lerp(base * 0.85, cool, 0.9), inside);
float front = exp(-abs(d - Radius) / 45.0) * (1.0 - Progress * 0.85);
float2 g = abs(frac(WP.xy / 160.0) - 0.5);
float grid = saturate(1.0 - min(g.x, g.y) * 55.0) * saturate((Radius - d) / 250.0) * saturate(1.0 - d / 3500.0);
float flatFloor = saturate((Origin.z + 60.0 - WP.z) / 120.0);
c += float3(0.55, 0.78, 1.0) * (front * 0.9 + grid * 0.16 * flatFloor);

// The object's own distance (same metric as the wave): soft ranges around where you are now, revealed by the front.
float sceneD = max(SceneDepth.r, 1.0);
float3 objWP = CamPos + (WP - CamPos) * (min(objDepth, 1.0e7) / sceneD);
float dObj = length(objWP.xy - Origin.xy) + abs(objWP.z - Origin.z) * HeightWeight;
float catR = s < 1.5 ? EnemyRadius : (s < 2.5 ? ObjectRadius : 1.0e8);
float soft = max(SoftEdge, 1.0);
float rangeA = saturate((catR - dObj) / soft);
float waveA = max(saturate((Radius - dObj) / soft), smoothstep(0.55, 1.0, Progress));
float hl = rangeA * waveA;
// The front brightens an outline as it passes.
float flash = exp(-abs(dObj - Radius) / 150.0) * (1.0 - Progress);

// 1 enemy (white), 2 interactable (pale), 3 target (red), 4 dead target (yellow).
float3 fillC = s < 1.5 ? float3(1.0, 1.0, 1.0) : (s < 2.5 ? float3(0.95, 0.97, 1.0) : (s < 3.5 ? float3(1.0, 0.06, 0.05) : float3(1.0, 0.78, 0.1)));
float fillA = s < 1.5 ? 0.85 : (s < 2.5 ? 0.5 : 1.0);
float3 edgeC = s < 1.5 ? float3(1.0, 1.0, 1.0) : (s < 2.5 ? float3(0.75, 0.9, 1.0) : fillC);
float edgeA = s < 2.5 && s > 1.5 ? 0.75 : 1.0;
c = lerp(c, fillC, cov * fillA * hl * step(0.5, s));
c = lerp(c, edgeC, saturate(edge * hl * (edgeA + flash)));
return lerp(base, c, Fade);"""


MARKERS_HLSL = """// Always-on markers through walls: 5 = the VIP's body or its ghost (yellow), 6 = retrieval points (gold),
// 7 = players as watchers see them (cyan, only set on a watcher's machine).
// Same anti-aliased coverage and thin outline as the Sightroom; behind a wall the fill is stronger.
float2 taps[4] = { float2(-0.35, -0.35), float2(0.35, -0.35), float2(-0.35, 0.35), float2(0.35, 0.35) };
float cov = 0.0;
float sv = 0.0;
for (int i = 0; i < 4; i++)
{
    float v = round(SceneTextureFetch(PPI_CustomStencil, taps[i]).r);
    float m = step(4.5, v) * step(v, 7.5);
    cov += m;
    sv = max(sv, v * m);
}
cov *= 0.25;
float ring = 0.0;
for (int j = 0; j < 8; j++)
{
    float a = j * 0.7853982;
    float v = round(SceneTextureFetch(PPI_CustomStencil, float2(cos(a), sin(a)) * 1.6).r);
    float m = step(4.5, v) * step(v, 7.5);
    ring = max(ring, m);
    sv = max(sv, v * m);
}
float3 base = Scene.rgb;
if (sv < 4.5)
{
    return base;
}
float edge = ring * (1.0 - cov);
float behind = step(SceneDepth.r + 4.0 + SceneDepth.r * 0.003, CustomDepth.r);
float3 col = sv < 5.5 ? float3(1.0, 0.86, 0.12) : (sv < 6.5 ? float3(1.0, 0.6, 0.08) : float3(0.35, 0.85, 1.0));
float pulse = sv < 6.5 ? 0.85 + 0.15 * sin(Time * 3.0) : 1.0;
float fillA = (behind > 0.5 ? (sv < 6.5 ? 0.5 : 0.4) : (sv < 6.5 ? 0.18 : 0.08)) * pulse;
float3 c = lerp(base, col, cov * fillA);
c = lerp(c, col, edge);
return c;"""


def watcher_actions(actions):
    """The controller's watcher actions (views 1 / 2 / 3, N / B overlays)."""
    return dict(spectator_player_view_action=actions["IA_SpectatorPlayerView"], spectator_split_view_action=actions["IA_SpectatorSplitView"],
                spectator_free_view_action=actions["IA_SpectatorFreeView"], watcher_toggle_players_action=actions["IA_WatcherPlayers"],
                watcher_toggle_watchers_action=actions["IA_WatcherWatchers"])


def set_spectator_pawn(bp):
    """BP_SpectatorPawn: the Sightroom post process (Tab scan for watchers) and the focus overlay, from the player."""
    player = load(path("Characters", "Player") + "/BP_PlayerCharacter")
    player_cdo = unreal.get_default_object(player.generated_class()) if player else None
    spectator = cdo(bp)
    if not player_cdo or not spectator:
        log("WARN set_spectator_pawn: missing player or spectator")
        return
    player_scan = player_cdo.get_component_by_class(unreal.HitmenSightroomComponent)
    scan = spectator.get_component_by_class(unreal.HitmenSightroomComponent)
    if player_scan and scan:
        scan.set_editor_property("post_process_material", player_scan.get_editor_property("post_process_material"))
    interaction = player_cdo.get_component_by_class(unreal.HitmenInteractionComponent)
    if interaction:
        set_props(spectator, focus_overlay_material=interaction.get_editor_property("focus_overlay_material"))
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)


def build_markers_pp():
    """PP_Markers: always on (a local unbound volume): the VIP's body / ghost in yellow and retrieval points in gold,
    through walls, anti-aliased with a thin outline (custom stencil 5 and 6)."""
    pp = new_material("PP_Markers", path("Materials", "PostProcess"))
    set_props(pp, material_domain=unreal.MaterialDomain.MD_POST_PROCESS)
    scene = MEL.create_material_expression(pp, unreal.MaterialExpressionSceneTexture, -900, -200)
    set_props(scene, scene_texture_id=unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0)
    stencil = MEL.create_material_expression(pp, unreal.MaterialExpressionSceneTexture, -900, 0)
    set_props(stencil, scene_texture_id=unreal.SceneTextureId.PPI_CUSTOM_STENCIL)
    custom_depth = MEL.create_material_expression(pp, unreal.MaterialExpressionSceneTexture, -900, 200)
    set_props(custom_depth, scene_texture_id=unreal.SceneTextureId.PPI_CUSTOM_DEPTH)
    scene_depth = MEL.create_material_expression(pp, unreal.MaterialExpressionSceneTexture, -900, 400)
    set_props(scene_depth, scene_texture_id=unreal.SceneTextureId.PPI_SCENE_DEPTH)
    time = MEL.create_material_expression(pp, unreal.MaterialExpressionTime, -900, 600)
    custom = MEL.create_material_expression(pp, unreal.MaterialExpressionCustom, -350, 0)
    inputs = []
    for input_name in ("Scene", "Stencil", "CustomDepth", "SceneDepth", "Time"):
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", input_name)
        inputs.append(ci)
    set_props(custom, code=MARKERS_HLSL, output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3, description="Markers", inputs=inputs)
    MEL.connect_material_expressions(scene, "Color", custom, "Scene")
    MEL.connect_material_expressions(stencil, "Color", custom, "Stencil")
    MEL.connect_material_expressions(custom_depth, "Color", custom, "CustomDepth")
    MEL.connect_material_expressions(scene_depth, "Color", custom, "SceneDepth")
    MEL.connect_material_expressions(time, "", custom, "Time")
    MEL.connect_material_property(custom, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.recompile_material(pp)
    save(pp)
    return pp


def model_part(shape, scale, material, location, rotation=(0.0, 0.0, 0.0), spins=False):
    """One FHitmenModelPart: a basic shape (cm location, (pitch, yaw, roll) rotation)."""
    part = unreal.HitmenModelPart()
    t = unreal.Transform()
    t.translation = unreal.Vector(*location)
    t.rotation = unreal.Rotator(pitch=rotation[0], yaw=rotation[1], roll=rotation[2]).quaternion()
    t.scale3d = unreal.Vector(*scale)
    part.set_editor_property("mesh", load(SHAPES[shape]))
    part.set_editor_property("material", material)
    part.set_editor_property("transform", t)
    part.set_editor_property("spins", spins)
    return part


def retrieval_models(mi):
    """The extraction models from basic shapes: name -> (display, departure, parts, cinematic camera (loc, rot))."""
    D = unreal.HitmenDepartureStyle
    dark, metal, glass, red, wood = mi["MI_Dark"], mi["MI_Metal"], mi["MI_Glass"], mi["MI_Red"], mi.get("MI_Wood") or mi["MI_Dark"]
    heli = [
        model_part("sphere", (3.6, 1.7, 1.6), dark, (0, 0, 175)),
        model_part("sphere", (1.5, 1.35, 1.1), glass, (120, 0, 190)),
        model_part("cylinder", (0.4, 0.4, 3.4), dark, (-330, 0, 205), (90.0, 0.0, 0.0)),
        model_part("cube", (0.7, 0.08, 1.1), dark, (-490, 0, 265)),
        model_part("cube", (0.08, 0.06, 1.1), metal, (-495, 22, 225), (0.0, 0.0, 90.0), True),
        model_part("cylinder", (0.25, 0.25, 0.3), metal, (0, 0, 262)),
        model_part("cube", (9.5, 0.32, 0.05), metal, (0, 0, 280), (0.0, 0.0, 0.0), True),
        model_part("cube", (0.32, 9.5, 0.05), metal, (0, 0, 280), (0.0, 0.0, 0.0), True),
        model_part("cube", (3.4, 0.12, 0.12), metal, (0, 110, 40)),
        model_part("cube", (3.4, 0.12, 0.12), metal, (0, -110, 40)),
        model_part("cube", (0.1, 0.1, 0.9), metal, (70, 105, 85), (0.0, 0.0, -15.0)),
        model_part("cube", (0.1, 0.1, 0.9), metal, (70, -105, 85), (0.0, 0.0, 15.0)),
        model_part("cube", (0.1, 0.1, 0.9), metal, (-70, 105, 85), (0.0, 0.0, -15.0)),
        model_part("cube", (0.1, 0.1, 0.9), metal, (-70, -105, 85), (0.0, 0.0, 15.0)),
    ]
    car = [
        model_part("cube", (4.4, 1.9, 0.75), red, (0, 0, 78)),
        model_part("cube", (2.3, 1.75, 0.65), glass, (-25, 0, 145)),
        model_part("cylinder", (0.72, 0.72, 0.32), dark, (140, 95, 36), (0.0, 0.0, 90.0)),
        model_part("cylinder", (0.72, 0.72, 0.32), dark, (140, -95, 36), (0.0, 0.0, 90.0)),
        model_part("cylinder", (0.72, 0.72, 0.32), dark, (-140, 95, 36), (0.0, 0.0, 90.0)),
        model_part("cylinder", (0.72, 0.72, 0.32), dark, (-140, -95, 36), (0.0, 0.0, 90.0)),
    ]
    crate = [
        model_part("cube", (1.5, 1.1, 1.0), wood, (0, 0, 50)),
        model_part("cube", (1.56, 1.16, 0.08), dark, (0, 0, 104)),
        model_part("cube", (1.56, 0.12, 1.02), dark, (0, 0, 50)),
    ]
    return {
        "Helicopter": ("Helicopter", D.LIFT_OFF, heli, ((-1300, 900, 420), (-6.0, -33.0, 0.0))),
        "Car": ("Car", D.DRIVE_AWAY, car, ((-650, 820, 260), (-12.0, -50.0, 0.0))),
        "Crate": ("Supply crate", D.NONE, crate, ((-520, 420, 300), (-25.0, -38.0, 0.0))),
    }


def build_retrieval_variants(folder, mi):
    """BP_RetrievalPoint_Helicopter / _Car / _Crate: children of BP_RetrievalPoint with a model from basic shapes and a
    departure for the end cinematic. The team swaps ModelParts (or adds their mesh under Model)."""
    base = load(folder + "/BP_RetrievalPoint")
    if not base:
        log("WARN missing BP_RetrievalPoint")
        return {}
    made = {}
    for name, (display, departure, parts, cam) in retrieval_models(mi).items():
        bp = make_blueprint("BP_RetrievalPoint_" + name, folder, gen_class(base))
        d = cdo(bp)
        set_props(d, model_parts=parts, departure_style=departure, display_name=display)
        camera = component(d, "cinematic_camera")
        if camera:
            camera.set_editor_property("relative_location", unreal.Vector(*cam[0]))
            camera.set_editor_property("relative_rotation", unreal.Rotator(pitch=cam[1][0], yaw=cam[1][1], roll=cam[1][2]))
        unreal.BlueprintEditorLibrary.compile_blueprint(bp)
        save(bp)
        made[name] = bp
    return made


def build_sightroom_pp():
    """PP_Sightroom: a fast scan wave from the player, a floor grid behind it, then the whole map in a cool look;
    highlighted actors (custom stencil) anti-aliased with a thin outline, faded per pixel by their distance to you,
    the wave front and the depth test. Driven by C++: ScanOrigin, ScanRadius, ScanProgress, Fade, HeightWeight,
    EnemyRadius, ObjectRadius, SoftEdge."""
    pp = new_material("PP_Sightroom", path("Materials", "PostProcess"))
    set_props(pp, material_domain=unreal.MaterialDomain.MD_POST_PROCESS)
    scene = MEL.create_material_expression(pp, unreal.MaterialExpressionSceneTexture, -900, -200)
    set_props(scene, scene_texture_id=unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0)
    stencil = MEL.create_material_expression(pp, unreal.MaterialExpressionSceneTexture, -900, 0)
    set_props(stencil, scene_texture_id=unreal.SceneTextureId.PPI_CUSTOM_STENCIL)
    world_pos = MEL.create_material_expression(pp, unreal.MaterialExpressionWorldPosition, -900, 200)
    custom_depth = MEL.create_material_expression(pp, unreal.MaterialExpressionSceneTexture, -1150, 0)
    set_props(custom_depth, scene_texture_id=unreal.SceneTextureId.PPI_CUSTOM_DEPTH)
    scene_depth = MEL.create_material_expression(pp, unreal.MaterialExpressionSceneTexture, -1150, 200)
    set_props(scene_depth, scene_texture_id=unreal.SceneTextureId.PPI_SCENE_DEPTH)
    params = {}
    for i, (pname, kind, default) in enumerate((("ScanOrigin", "vector", None), ("ScanRadius", "scalar", 0.0),
                                                 ("ScanProgress", "scalar", 0.0), ("Fade", "scalar", 0.0),
                                                 ("HeightWeight", "scalar", 0.35), ("EnemyRadius", "scalar", 2000.0),
                                                 ("ObjectRadius", "scalar", 1800.0), ("SoftEdge", "scalar", 350.0))):
        if kind == "vector":
            node = MEL.create_material_expression(pp, unreal.MaterialExpressionVectorParameter, -900, 350 + i * 120)
            set_props(node, parameter_name=pname, default_value=unreal.LinearColor(0, 0, 0, 0))
        else:
            node = MEL.create_material_expression(pp, unreal.MaterialExpressionScalarParameter, -900, 350 + i * 120)
            set_props(node, parameter_name=pname, default_value=default)
        params[pname] = node
    custom = MEL.create_material_expression(pp, unreal.MaterialExpressionCustom, -350, 0)
    inputs = []
    for input_name in ("Scene", "Stencil", "WP", "Origin", "Radius", "Progress", "Fade", "HeightWeight", "CustomDepth", "SceneDepth",
                       "CamPos", "EnemyRadius", "ObjectRadius", "SoftEdge"):
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", input_name)
        inputs.append(ci)
    cam_pos = MEL.create_material_expression(pp, unreal.MaterialExpressionCameraPositionWS, -1150, 400)
    set_props(custom, code=SIGHTROOM_HLSL, output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3, description="Sightroom", inputs=inputs)
    MEL.connect_material_expressions(scene, "Color", custom, "Scene")
    MEL.connect_material_expressions(stencil, "Color", custom, "Stencil")
    MEL.connect_material_expressions(world_pos, "", custom, "WP")
    MEL.connect_material_expressions(params["ScanOrigin"], "", custom, "Origin")
    MEL.connect_material_expressions(params["ScanRadius"], "", custom, "Radius")
    MEL.connect_material_expressions(params["ScanProgress"], "", custom, "Progress")
    MEL.connect_material_expressions(params["Fade"], "", custom, "Fade")
    MEL.connect_material_expressions(params["HeightWeight"], "", custom, "HeightWeight")
    MEL.connect_material_expressions(custom_depth, "Color", custom, "CustomDepth")
    MEL.connect_material_expressions(scene_depth, "Color", custom, "SceneDepth")
    MEL.connect_material_expressions(cam_pos, "", custom, "CamPos")
    for pname in ("EnemyRadius", "ObjectRadius", "SoftEdge"):
        MEL.connect_material_expressions(params[pname], "", custom, pname)
    MEL.connect_material_property(custom, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.recompile_material(pp)
    save(pp)
    return pp


TERRAIN_HLSL = """float slope = saturate(N.z);
// Grass on the flats, earth on slopes, rock on cliffs (cave walls, terrace steps, mountains).
float grassAmt = smoothstep(0.80, 0.92, slope);
float rockAmt = 1.0 - smoothstep(0.50, 0.68, slope);
float3 grass = float3(0.13, 0.25, 0.07);
float3 dirt = float3(0.30, 0.22, 0.13);
float3 rock = float3(0.27, 0.26, 0.25);
float3 c = lerp(dirt, grass, grassAmt);
c = lerp(c, rock, rockAmt);
// Prototype grid: 1 m and 4 m lines, like the checker material of the buildings.
float2 g1 = abs(frac(WP.xy / 100.0) - 0.5);
float2 g4 = abs(frac(WP.xy / 400.0) - 0.5);
float line1 = 1.0 - saturate(min(g1.x, g1.y) * 70.0);
float line4 = 1.0 - saturate(min(g4.x, g4.y) * 200.0);
// Height bands on steep faces read as strata.
float strata = (1.0 - smoothstep(0.0, 0.08, abs(frac(WP.z / 120.0) - 0.5))) * rockAmt;
float n = frac(sin(dot(floor(WP.xy / 350.0), float2(12.9898, 78.233))) * 43758.5453);
c *= (0.9 + 0.2 * n) * (1.0 - 0.10 * line1 - 0.18 * line4 - 0.12 * strata);
return c;"""


# Physical surface (footsteps, landings) of each coloured material: what you see is what you hear.
MATERIAL_SURFACES = {"MI_Grass": "PM_Grass", "MI_Sand": "PM_Sand", "MI_Wood": "PM_Wood", "MI_Metal": "PM_Metal",
                     "MI_Stone": "PM_Stone", "MI_Mountain": "PM_Stone", "MI_Tile": "PM_Tile"}


def build_terrain_material(folder=None):
    """M_Hitmen_Terrain: the heightfield tiles. Colour by slope (grass, earth, rock) with the prototype grid; grass
    footsteps."""
    folder = folder or path("Materials", "Master")
    mat = new_material("M_Hitmen_Terrain", folder)
    normal = MEL.create_material_expression(mat, unreal.MaterialExpressionVertexNormalWS, -700, 0)
    world = MEL.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -700, 150)
    custom = MEL.create_material_expression(mat, unreal.MaterialExpressionCustom, -350, 0)
    inputs = []
    for name in ("N", "WP"):
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", name)
        inputs.append(ci)
    set_props(custom, code=TERRAIN_HLSL, output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3, description="Terrain", inputs=inputs)
    MEL.connect_material_expressions(normal, "", custom, "N")
    MEL.connect_material_expressions(world, "", custom, "WP")
    MEL.connect_material_property(custom, "", unreal.MaterialProperty.MP_BASE_COLOR)
    rough = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, -350, 200)
    set_props(rough, r=0.92)
    MEL.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    grass = load(path("Physics", "PM_Grass"))
    if grass:
        set_props(mat, phys_material=grass)
    MEL.recompile_material(mat)
    save(mat)
    return mat


def build_screen_material(folder):
    """M_Hitmen_Screen: a monitor showing a render target. Scalar "Signal" 1 = live; 0 = the last frame frozen, dimmed,
    with rolling scanlines and static (the camera is off or broken)."""
    screen = new_material("M_Hitmen_Screen", folder)
    set_props(screen, shading_model=unreal.MaterialShadingModel.MSM_UNLIT)
    tex = MEL.create_material_expression(screen, unreal.MaterialExpressionTextureSampleParameter2D, -700, 0)
    set_props(tex, parameter_name="ScreenTexture")
    signal = MEL.create_material_expression(screen, unreal.MaterialExpressionScalarParameter, -700, 250)
    set_props(signal, parameter_name="Signal", default_value=1.0)
    uv = MEL.create_material_expression(screen, unreal.MaterialExpressionTextureCoordinate, -700, 380)
    time = MEL.create_material_expression(screen, unreal.MaterialExpressionTime, -700, 480)
    custom = MEL.create_material_expression(screen, unreal.MaterialExpressionCustom, -350, 100)
    inputs = []
    for name in ("Tex", "Signal", "UV", "T"):
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", name)
        inputs.append(ci)
    code = ("float lost = 1.0 - saturate(Signal);\n"
            "float scan = 0.75 + 0.25 * sin(UV.y * 420.0 + T * 18.0);\n"
            "float n = frac(sin(dot(floor(UV * float2(320.0, 180.0)) + floor(T * 24.0), float2(12.9898, 78.233))) * 43758.5453);\n"
            "float3 dead = Tex * 0.28 * scan + n * 0.12;\n"
            "return lerp(Tex, dead, lost);")
    set_props(custom, code=code, output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3, description="Screen", inputs=inputs)
    MEL.connect_material_expressions(tex, "RGB", custom, "Tex")
    MEL.connect_material_expressions(signal, "", custom, "Signal")
    MEL.connect_material_expressions(uv, "", custom, "UV")
    MEL.connect_material_expressions(time, "", custom, "T")
    MEL.connect_material_property(custom, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.recompile_material(screen)
    save(screen)
    return screen


def build_camera_projection(folder):
    """M_Hitmen_CameraProjection (light function): the camera's zone drawn by its own light, so walls cut it like the
    light. Bright edge ring, a turning dashed inner ring, faint scanlines; "Progress" (detection meter) fills from the
    edge inward. "TanHalf" = tan of the cone half angle."""
    mat = new_material("M_Hitmen_CameraProjection", folder)
    set_props(mat, material_domain=unreal.MaterialDomain.MD_LIGHT_FUNCTION)
    lv = MEL.create_material_expression(mat, unreal.MaterialExpressionLightVector, -800, 0)
    progress = MEL.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -800, 150)
    set_props(progress, parameter_name="Progress", default_value=0.0)
    tan_half = MEL.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -800, 260)
    set_props(tan_half, parameter_name="TanHalf", default_value=0.306)
    time = MEL.create_material_expression(mat, unreal.MaterialExpressionTime, -800, 370)
    custom = MEL.create_material_expression(mat, unreal.MaterialExpressionCustom, -400, 100)
    inputs = []
    for name in ("LV", "Progress", "TanHalf", "T"):
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", name)
        inputs.append(ci)
    code = ("float3 d = normalize(LV);\n"
            "float x = max(d.x, 0.0001);\n"
            "float2 p = d.yz / (x * TanHalf);\n"
            "float r = length(p);\n"
            "float a = atan2(p.y, p.x);\n"
            "float inside = 1.0 - smoothstep(0.97, 1.0, r);\n"
            "float edge = smoothstep(0.86, 0.95, r) * inside;\n"
            "float dashes = step(0.5, frac(a / 6.2831853 * 18.0 + T * 0.35)) * (1.0 - smoothstep(0.012, 0.03, abs(r - 0.8)));\n"
            "float scan = 0.06 * step(0.5, frac(p.y * 22.0 - T * 0.8));\n"
            "float fill = smoothstep(1.0 - Progress - 0.02, 1.0 - Progress, r) * 0.55 * step(0.001, Progress);\n"
            "return inside * (0.42 + scan) + edge * 1.6 + dashes * 0.9 * inside + fill * inside;")
    set_props(custom, code=code, output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT1, description="CameraZone", inputs=inputs)
    MEL.connect_material_expressions(lv, "", custom, "LV")
    MEL.connect_material_expressions(progress, "", custom, "Progress")
    MEL.connect_material_expressions(tan_half, "", custom, "TanHalf")
    MEL.connect_material_expressions(time, "", custom, "T")
    MEL.connect_material_property(custom, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.recompile_material(mat)
    save(mat)
    return mat


# Distraction variants: name -> (mesh shape, scale, material instance, loop sound, light colour)
DISTRACTIONS = {
    "Radio": ("cube", (0.4, 0.2, 0.25), "MI_Red", "/Game/SFX_Essentials_FREE_SAMPLE/SFX_Essentials_05_GLITCH/Cues/COMRadio_InsJ_Radio_Noise_Long-Wave_01-01_LOOP_Cue",
              (1.0, 0.55, 0.15)),
    "TV": ("cube", (0.7, 0.12, 0.45), "MI_Dark", "/Game/SFX_Essentials_FREE_SAMPLE/SFX_Essentials_05_GLITCH/Cues/UIGlitch_InsJ_Glitching_Digital_Data-Corruption_01-01_LOOP_Cue",
           (0.4, 0.65, 1.0)),
    "Alarm": ("cylinder", (0.18, 0.18, 0.12), "MI_Gold", "/Game/SFX_Essentials_FREE_SAMPLE/SFX_Essentials_02_CLOCKS/Cues/CLOCKTick_InsJ_Clock-01_Ticking_Single-01_Cue",
              (1.0, 0.85, 0.2)),
}


def build_distractions(folder):
    """BP_Distraction_<Name>: one data-only Blueprint per look (mesh, loop, light colour); toon notes on every pulse."""
    notes = load("/Game/Vefects/Stylized_VFX/Skills/MagicAttacks/Sound/NS_SoundMagic_Hit")
    result = []
    for name, (shape, scale, material, sound, color) in DISTRACTIONS.items():
        bp = make_blueprint("BP_Distraction_" + name, folder, unreal.HitmenDistraction)
        d = cdo(bp)
        height = scale[2] * 100.0 * 0.5
        set_mesh(component(d, "mesh"), SHAPES[shape], scale, load("/Game/Hitmen/Materials/Instances/" + material), (0, 0, height))
        set_props(d, loop_sound=load(sound), pulse_fx=notes, light_color=unreal.LinearColor(*color, 1.0), play_time=0.0, cooldown=1.0)
        save(bp)
        result.append(bp)
    return result


def glow_material(name, folder, intensity, soft=False):
    """Unlit additive glow: emissive = Color * Opacity * intensity (tracers, muzzle glows, flashes). Soft: the edge of the
    sphere fades out (bright core, no hard rim)."""
    mat = new_material(name, folder)
    set_props(mat, blend_mode=unreal.BlendMode.BLEND_ADDITIVE, shading_model=unreal.MaterialShadingModel.MSM_UNLIT, two_sided=soft is False)
    color = MEL.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -700, 0)
    set_props(color, parameter_name="Color", default_value=unreal.LinearColor(1.0, 0.7, 0.35, 1))
    opacity = MEL.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -700, 200)
    set_props(opacity, parameter_name="Opacity", default_value=1.0)
    strength = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, -700, 320)
    set_props(strength, r=intensity)
    mul1 = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -450, 100)
    MEL.connect_material_expressions(color, "", mul1, "A")
    MEL.connect_material_expressions(opacity, "", mul1, "B")
    mul2 = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -250, 150)
    MEL.connect_material_expressions(mul1, "", mul2, "A")
    MEL.connect_material_expressions(strength, "", mul2, "B")
    out = mul2
    if soft:
        fresnel = MEL.create_material_expression(mat, unreal.MaterialExpressionFresnel, -450, 350)
        set_props(fresnel, exponent=1.2, base_reflect_fraction=0.0)
        core = MEL.create_material_expression(mat, unreal.MaterialExpressionOneMinus, -300, 350)
        MEL.connect_material_expressions(fresnel, "", core, "")
        core2 = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -200, 350)
        MEL.connect_material_expressions(core, "", core2, "A")
        MEL.connect_material_expressions(core, "", core2, "B")
        out = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -100, 200)
        MEL.connect_material_expressions(mul2, "", out, "A")
        MEL.connect_material_expressions(core2, "", out, "B")
    MEL.connect_material_property(out, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.recompile_material(mat)
    save(mat)
    return mat


def custom_node(mat, code, inputs, x=-400, y=0, output=None, description="Custom"):
    """A Custom HLSL expression with named inputs [(name, expression)]."""
    node = MEL.create_material_expression(mat, unreal.MaterialExpressionCustom, x, y)
    pins = []
    for input_name, _ in inputs:
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", input_name)
        pins.append(ci)
    set_props(node, code=code, output_type=output or unreal.CustomMaterialOutputType.CMOT_FLOAT1, description=description, inputs=pins)
    for input_name, expression in inputs:
        MEL.connect_material_expressions(expression, "", node, input_name)
    return node


SMOKE_TRAIL_HLSL = """float edge = saturate(1.0 - F);
float wisps = 0.65 + 0.35 * sin(WP.x * 0.021 + WP.y * 0.017 + WP.z * 0.029 + T * 1.3);
return Opacity * edge * edge * wisps;"""


def build_smoke_trail_material(folder=None):
    """M_Hitmen_SmokeTrail: the soft white smoke a sniper shot leaves along its line (scalar "Opacity"; the edges of the
    cylinder fade out, slow wisps run along it)."""
    folder = folder or path("Materials", "FX")
    mat = new_material("M_Hitmen_SmokeTrail", folder)
    set_props(mat, blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT, shading_model=unreal.MaterialShadingModel.MSM_UNLIT, two_sided=False)
    opacity = MEL.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -900, 0)
    set_props(opacity, parameter_name="Opacity", default_value=0.45)
    fresnel = MEL.create_material_expression(mat, unreal.MaterialExpressionFresnel, -900, 120)
    set_props(fresnel, exponent=1.6, base_reflect_fraction=0.0)
    world = MEL.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -900, 240)
    time = MEL.create_material_expression(mat, unreal.MaterialExpressionTime, -900, 360)
    alpha = custom_node(mat, SMOKE_TRAIL_HLSL, [("Opacity", opacity), ("F", fresnel), ("WP", world), ("T", time)], description="SmokeTrail")
    MEL.connect_material_property(alpha, "", unreal.MaterialProperty.MP_OPACITY)
    color = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -400, -200)
    set_props(color, constant=unreal.LinearColor(0.82, 0.83, 0.86, 1.0))
    MEL.connect_material_property(color, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.recompile_material(mat)
    save(mat)
    return mat


GLINT_HLSL = """float2 p = UV - 0.5;
float r = length(p);
float core = saturate(1.0 - r * 7.0);
float rays = saturate(1.0 - abs(p.x) * 34.0) * saturate(1.0 - abs(p.y) * 2.1) + saturate(1.0 - abs(p.y) * 34.0) * saturate(1.0 - abs(p.x) * 2.1);
float2 q = float2(p.x + p.y, p.x - p.y) * 0.7071;
float diag = saturate(1.0 - abs(q.x) * 40.0) * saturate(1.0 - abs(q.y) * 3.2) + saturate(1.0 - abs(q.y) * 40.0) * saturate(1.0 - abs(q.x) * 3.2);
float calm = 0.55 + 0.45 * sin(T * 2.4);
float aim = 0.8 + 0.2 * sin(T * 15.0);
float pulse = lerp(calm, aim, Aiming);
return saturate(core * core + rays * 0.9 + diag * 0.45) * pulse;"""


def build_glint_material(folder=None):
    """M_Hitmen_Glint: the red star at a sniper's scope (sprite; scalar "Aiming": calm slow pulse, bright fast pulse while
    it aims at someone)."""
    folder = folder or path("Materials", "FX")
    mat = new_material("M_Hitmen_Glint", folder)
    set_props(mat, blend_mode=unreal.BlendMode.BLEND_ADDITIVE, shading_model=unreal.MaterialShadingModel.MSM_UNLIT, two_sided=True)
    uv = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -900, 0)
    time = MEL.create_material_expression(mat, unreal.MaterialExpressionTime, -900, 120)
    aiming = MEL.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -900, 240)
    set_props(aiming, parameter_name="Aiming", default_value=0.0)
    shape = custom_node(mat, GLINT_HLSL, [("UV", uv), ("T", time), ("Aiming", aiming)], description="Glint")
    color = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -600, -200)
    set_props(color, constant=unreal.LinearColor(1.0, 0.06, 0.04, 1.0))
    strength = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, -600, 380)
    set_props(strength, r=6.0)
    mul = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -250, 0)
    MEL.connect_material_expressions(color, "", mul, "A")
    MEL.connect_material_expressions(shape, "", mul, "B")
    mul2 = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -100, 100)
    MEL.connect_material_expressions(mul, "", mul2, "A")
    MEL.connect_material_expressions(strength, "", mul2, "B")
    MEL.connect_material_property(mul2, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.recompile_material(mat)
    save(mat)
    return mat


# 0.9.0 weapon balance and the new tunables (applied by the builder and hitmen_patch_090): falloff ranges (cm),
# pellets, spreads, the range guards close in to before shooting, the sniper's smoke trail.
WEAPON_BALANCE = {
    "Pistol": dict(falloff_start_range=1500.0, falloff_end_range=5000.0, falloff_at_max_range=0.6, npc_engage_range=1500.0),
    "SMG": dict(falloff_start_range=1200.0, falloff_end_range=4000.0, falloff_at_max_range=0.5, npc_engage_range=1400.0,
                noise_radius=2000.0, impact_noise_radius=800.0),
    "AssaultRifle": dict(falloff_start_range=3000.0, falloff_end_range=8000.0, falloff_at_max_range=0.6, noise_radius=2500.0,
                         impact_noise_radius=1000.0),
    "Shotgun": dict(falloff_start_range=700.0, falloff_end_range=2500.0, falloff_at_max_range=0.25, pellet_spread=6.0,
                    aim_pellet_spread=4.5, fixed_pellet_pattern=False, npc_engage_range=900.0, noise_radius=2500.0,
                    impact_noise_radius=1000.0),
    "Minigun": dict(damage=16.0, hip_spread=2.2, aim_spread=1.4, falloff_start_range=3000.0, falloff_end_range=8000.0,
                    falloff_at_max_range=0.6, moving_spread_multiplier=1.3, noise_radius=3000.0, impact_noise_radius=1000.0),
    "Sniper": dict(falloff_start_range=30000.0, falloff_end_range=30000.0, falloff_at_max_range=1.0, moving_spread_multiplier=2.0,
                   noise_radius=3500.0, impact_noise_radius=1500.0),
}

# Guards per weapon (children of BP_NPC_Guard): name -> weapon. Place them, or set DefaultWeapon on any placed guard.
GUARD_LOADOUTS = {"BP_NPC_Guard_SMG": "SMG", "BP_NPC_Guard_Rifle": "AssaultRifle", "BP_NPC_Guard_Shotgun": "Shotgun"}


def build_guard_loadouts():
    """Guard Blueprints per weapon, and the NPC names shown when you look at one (VIP candidates are all "Guest")."""
    folder = path("Characters", "NPC")
    guard = load(folder + "/BP_NPC_Guard")
    if not guard:
        log("WARN missing BP_NPC_Guard")
        return {}
    made = {}
    for name, weapon in GUARD_LOADOUTS.items():
        bp = make_blueprint(name, folder, gen_class(guard))
        set_props(cdo(bp), default_weapon=load(path("Data", "Weapons") + "/DA_Weapon_" + weapon))
        unreal.BlueprintEditorLibrary.compile_blueprint(bp)
        save(bp)
        made[name] = bp
    for name, display in (("BP_NPC_Sniper", "Sniper"), ("BP_NPC_VIPCandidate", "Guest")):
        bp = load(folder + "/" + name)
        if bp:
            set_props(cdo(bp), display_name=display)
            unreal.BlueprintEditorLibrary.compile_blueprint(bp)
            save(bp)
    return made


def set_gunshot_responders(rules):
    """Three guards answer a gunshot, four an explosion (two for every other noise)."""
    overrides = dict(rules.get_editor_property("noise_responder_overrides"))
    overrides[unreal.HitmenNoiseType.GUNSHOT] = 3
    overrides[unreal.HitmenNoiseType.EXPLOSION] = 4
    rules.set_editor_property("noise_responder_overrides", overrides)
SNIPER_SMOKE = (("smoke_lifetime", 2.2), ("smoke_thickness", 4.0), ("smoke_growth", 9.0), ("smoke_opacity", 0.5))

# Mounted gun: the shield plate sits low so the barrel shows in the first-person view above it.
MOUNTED_GUN_SHIELD = ((25.0, 0.0, -20.0), (0.06, 1.1, 0.5))


def build_glow_materials():
    folder = path("Materials", "FX")
    return {"tracer": glow_material("M_Hitmen_Tracer", folder, 10.0), "flash": glow_material("M_Hitmen_FlashGlow", folder, 3.0, soft=True),
            "smoke_trail": build_smoke_trail_material(folder)}


# Toon (3D, cel-shaded) effects only: the 2D Flipbook pack reads as comic book. No blood anywhere.
TOON = "/Game/Vefects/Anime_Stylized_VFX/VFX/Particles/"
GUN_SOUND = "/Game/Vefects/Flipbook_VFX/Shared/Audio/SFX_GunShot_Cue"
DRY_SOUND = "/Game/Vefects/Anime_Stylized_VFX/Audio/WAV/SFX_Bomb_Bounce_Cue"
# name: fire sound pitch (min, max), volume, tracer chance, muzzle light (cd), glow radius (cm)
# (fire pitch, fire volume, tracer chance, muzzle light candelas, muzzle glow cm). A room lamp is ~8 cd: the flash
# stays a small warm pop that only lives with the muzzle flash (0.9.0: half of 0.8.0).
WEAPON_JUICE = {
    "Pistol": ((1.55, 1.7), 0.32, 0.0, 2.5, 2.0),
    "SMG": ((1.25, 1.35), 0.6, 0.35, 6.0, 3.5),
    "AssaultRifle": ((1.08, 1.15), 0.8, 0.3, 7.5, 4.0),
    "Shotgun": ((0.72, 0.8), 1.0, 1.0, 12.0, 5.5),
    "Minigun": ((1.3, 1.4), 0.55, 0.5, 7.5, 4.0),
    "Sniper": ((0.97, 1.03), 1.0, 1.0, 11.0, 5.0),
    "RocketLauncher": ((0.95, 1.05), 1.0, 0.0, 15.0, 6.0),
    "GrenadeLauncher": ((0.95, 1.05), 1.0, 0.0, 10.0, 5.0),
    "BlackHole": ((0.95, 1.05), 1.0, 0.0, 10.0, 5.0),
    "Goobyr": ((1.2, 1.35), 0.7, 0.0, 6.0, 4.0),
    "Bow": ((1.0, 1.0), 1.0, 0.0, 0.0, 0.0),
    "Sword": ((1.0, 1.0), 1.0, 0.0, 0.0, 0.0),
}


def weapon_juice(name):
    """Muzzle / impact effects, sounds and light of a weapon (builder and hitmen_patch_070)."""
    pitch, volume, tracer, light, glow = WEAPON_JUICE[name]
    gun = name not in ("Bow", "Sword")
    props = dict(fire_sound_pitch=unreal.Vector2D(*pitch), fire_sound_volume=volume, tracer_chance=tracer,
                 muzzle_light_intensity=light, muzzle_glow_radius=glow,
                 muzzle_fx=load(TOON + "NS_Gunshot_Cast") if gun else None,
                 impact_fx=load(TOON + "NS_Gunshot_Hit") if gun else None,
                 surface_impact_fx=None, flesh_impact_fx=None, back_blast_fx=None)
    if gun and name not in ("RocketLauncher", "GrenadeLauncher", "BlackHole"):
        props["fire_sound"] = load(GUN_SOUND)
        props["dry_fire_sound"] = load(DRY_SOUND)
    style = unreal.HitmenTracerStyle()
    if name == "Sniper":
        # A brief trail over the whole shot (it appears at once and fades in 0.12 s), a white smoke trail lingering
        # along it, and debris where it lands.
        for key, value in (("speed", 0.0), ("thickness", 0.9), ("fade_time", 0.12)) + SNIPER_SMOKE:
            style.set_editor_property(key, value)
        props["impact_burst_fx"] = load(TOON + "NS_Arrow_Hit")
        props["impact_burst_scale"] = 0.5
    props["tracer_style"] = style
    return props


def weapon_muzzle_offset(data):
    """Muzzle point in weapon space for meshes without a Muzzle socket. The Weapons_Free guns lie along +Y once their
    visual transform is applied (stock at -Y): the muzzle is the +Y end, centred in X, near the top of the barrel."""
    mesh = data.get_editor_property("static_mesh")
    if not mesh:
        return None
    box = mesh.get_bounding_box()
    visual = data.get_editor_property("visual_transform")
    xs, ys, zs = [], [], []
    for x in (box.min.x, box.max.x):
        for y in (box.min.y, box.max.y):
            for z in (box.min.z, box.max.z):
                p = unreal.MathLibrary.transform_location(visual, unreal.Vector(x, y, z))
                xs.append(p.x)
                ys.append(p.y)
                zs.append(p.z)
    return unreal.Vector((min(xs) + max(xs)) * 0.5, max(ys) + 2.0, min(zs) + 0.7 * (max(zs) - min(zs)))


def palette_instance(name, rgb, color, inst_folder, physical):
    """A palette colour: MI_<name> on the colour material and its MI_Grid_<name> checker twin for level geometry, both
    with the colour's physical surface (footsteps). Returns {asset name: instance}."""
    mi = create(name, inst_folder, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    set_props(mi, parent=color)
    MEL.set_material_instance_vector_parameter_value(mi, "Color", unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1.0))
    surface = MATERIAL_SURFACES.get(name)
    if surface:
        set_props(mi, phys_material=physical[surface])
    save(mi)
    # Checker (prototype grid) twin for level geometry: same tint, same physical surface.
    grid = create("MI_Grid_" + name[3:], inst_folder, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    set_props(grid, parent=load("/Game/LevelPrototyping/Materials/M_PrototypeGrid"))
    tint = unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1.0)
    for param in ("SurfaceColor", "TopSurfaceColor"):
        MEL.set_material_instance_vector_parameter_value(grid, param, tint)
    MEL.set_material_instance_vector_parameter_value(grid, "GridColor", unreal.LinearColor(rgb[0] * 0.35, rgb[1] * 0.35, rgb[2] * 0.35, 1.0))
    MEL.set_material_instance_vector_parameter_value(grid, "SubGridColor", unreal.LinearColor(rgb[0] * 0.7, rgb[1] * 0.7, rgb[2] * 0.7, 1.0))
    if surface:
        set_props(grid, phys_material=physical[surface])
    save(grid)
    return {name: mi, "MI_Grid_" + name[3:]: grid}


def build_materials(physical):
    folder = path("Materials", "Master")
    inst_folder = path("Materials", "Instances")

    # Flat colour, opaque (placeholder surfaces).
    color = new_material("M_Hitmen_Color", folder)
    param = MEL.create_material_expression(color, unreal.MaterialExpressionVectorParameter, -400, 0)
    set_props(param, parameter_name="Color", default_value=unreal.LinearColor(0.8, 0.8, 0.8, 1.0))
    MEL.connect_material_property(param, "", unreal.MaterialProperty.MP_BASE_COLOR)
    rough = MEL.create_material_expression(color, unreal.MaterialExpressionScalarParameter, -400, 200)
    set_props(rough, parameter_name="Roughness", default_value=0.7)
    MEL.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.recompile_material(color)
    save(color)

    instances = {}
    palette = {
        "MI_Red": (0.75, 0.05, 0.04), "MI_Yellow": (0.95, 0.7, 0.05), "MI_Green": (0.1, 0.5, 0.15),
        "MI_Blue": (0.08, 0.2, 0.6), "MI_White": (0.9, 0.9, 0.9), "MI_Dark": (0.05, 0.05, 0.06),
        "MI_Wood": (0.35, 0.2, 0.08), "MI_Metal": (0.4, 0.42, 0.45), "MI_Grass": (0.15, 0.35, 0.08),
        "MI_Sand": (0.7, 0.6, 0.38), "MI_Stone": (0.45, 0.45, 0.43), "MI_Gold": (0.83, 0.62, 0.2),
        "MI_Glass": (0.6, 0.8, 0.9), "MI_Mountain": (0.32, 0.3, 0.28), "MI_Tile": (0.74, 0.72, 0.68),
    }
    for name, rgb in palette.items():
        instances.update(palette_instance(name, rgb, color, inst_folder, physical))

    # Translucent unlit "Color" (camera cones, retrieval beacons).
    cone = new_material("M_Hitmen_TranslucentColor", folder)
    set_props(cone, blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT, shading_model=unreal.MaterialShadingModel.MSM_UNLIT, two_sided=True)
    cparam = MEL.create_material_expression(cone, unreal.MaterialExpressionVectorParameter, -500, 0)
    set_props(cparam, parameter_name="Color", default_value=unreal.LinearColor(1, 1, 1, 0.25))
    MEL.connect_material_property(cparam, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.connect_material_property(cparam, "A", unreal.MaterialProperty.MP_OPACITY)
    MEL.recompile_material(cone)
    save(cone)

    # Decal footprint of a camera cone.
    decal = new_material("M_Hitmen_ConeDecal", folder)
    set_props(decal, material_domain=unreal.MaterialDomain.MD_DEFERRED_DECAL, blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT)
    dparam = MEL.create_material_expression(decal, unreal.MaterialExpressionVectorParameter, -500, 0)
    set_props(dparam, parameter_name="Color", default_value=unreal.LinearColor(1, 1, 1, 0.35))
    MEL.connect_material_property(dparam, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(dparam, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    # Round footprint: a disc in decal UV space, soft inside, brighter rim.
    d_uv = MEL.create_material_expression(decal, unreal.MaterialExpressionTextureCoordinate, -700, 250)
    d_disc = MEL.create_material_expression(decal, unreal.MaterialExpressionCustom, -350, 200)
    d_inputs = []
    for input_name in ("UV", "A"):
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", input_name)
        d_inputs.append(ci)
    set_props(d_disc, output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT1, description="Disc", inputs=d_inputs,
              code="float d = length(UV - 0.5) * 2.0;\nfloat disc = saturate((1.0 - d) * 30.0);\nfloat rim = saturate(1.0 - abs(d - 0.94) * 20.0);\nreturn disc * A * 0.6 + rim * saturate(A * 2.5);")
    MEL.connect_material_expressions(d_uv, "", d_disc, "UV")
    MEL.connect_material_expressions(dparam, "A", d_disc, "A")
    MEL.connect_material_property(d_disc, "", unreal.MaterialProperty.MP_OPACITY)
    MEL.recompile_material(decal)
    save(decal)
    camera_ring = build_camera_ring()

    screen = build_screen_material(folder)

    pp = build_sightroom_pp()
    build_markers_pp()

    # Pill: wavy, colour-shifted view. Weight = blendable weight driven by the status component.
    pill = new_material("PP_Pill", path("Materials", "PostProcess"))
    set_props(pill, material_domain=unreal.MaterialDomain.MD_POST_PROCESS)
    pill_scene = MEL.create_material_expression(pill, unreal.MaterialExpressionSceneTexture, -700, 0)
    set_props(pill_scene, scene_texture_id=unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0)
    pill_uv = MEL.create_material_expression(pill, unreal.MaterialExpressionScreenPosition, -1100, 0)
    pill_time = MEL.create_material_expression(pill, unreal.MaterialExpressionTime, -1100, 200)

    def custom_node(material, x, y, names, output, code, description):
        node = MEL.create_material_expression(material, unreal.MaterialExpressionCustom, x, y)
        node_inputs = []
        for input_name in names:
            ci = unreal.CustomInput()
            ci.set_editor_property("input_name", input_name)
            node_inputs.append(ci)
        set_props(node, output_type=output, description=description, inputs=node_inputs, code=code)
        return node

    # Wavy UVs -> scene colour sampled there -> hue rotation that breathes over time.
    pill_warp = custom_node(pill, -900, 0, ("UV", "T"), unreal.CustomMaterialOutputType.CMOT_FLOAT2,
                            "return UV + float2(sin(UV.y * 18 + T * 2.3), cos(UV.x * 14 + T * 1.7)) * 0.006;", "PillWarp")
    pill_shift = custom_node(pill, -300, 0, ("C", "T"), unreal.CustomMaterialOutputType.CMOT_FLOAT3,
                             "float3 s = float3(C.g, C.b, C.r);\nreturn lerp(C.rgb, s, 0.35 + 0.15 * sin(T * 1.3)) * 1.1;", "PillShift")
    MEL.connect_material_expressions(pill_uv, "ViewportUV", pill_warp, "UV")
    MEL.connect_material_expressions(pill_time, "", pill_warp, "T")
    MEL.connect_material_expressions(pill_warp, "", pill_scene, "UVs")
    MEL.connect_material_expressions(pill_scene, "Color", pill_shift, "C")
    MEL.connect_material_expressions(pill_time, "", pill_shift, "T")
    MEL.connect_material_property(pill_shift, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.recompile_material(pill)
    save(pill)

    # Flashbang blinding: the scene washes out to white.
    blind = new_material("PP_Blind", path("Materials", "PostProcess"))
    set_props(blind, material_domain=unreal.MaterialDomain.MD_POST_PROCESS)
    blind_scene = MEL.create_material_expression(blind, unreal.MaterialExpressionSceneTexture, -700, 0)
    set_props(blind_scene, scene_texture_id=unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0)
    blind_white = MEL.create_material_expression(blind, unreal.MaterialExpressionConstant3Vector, -700, 200)
    set_props(blind_white, constant=unreal.LinearColor(1.6, 1.6, 1.6, 1))
    blind_lerp = MEL.create_material_expression(blind, unreal.MaterialExpressionLinearInterpolate, -300, 0)
    blind_alpha = MEL.create_material_expression(blind, unreal.MaterialExpressionConstant, -700, 350)
    set_props(blind_alpha, r=0.92)
    MEL.connect_material_expressions(blind_scene, "Color", blind_lerp, "A")
    MEL.connect_material_expressions(blind_white, "", blind_lerp, "B")
    MEL.connect_material_expressions(blind_alpha, "", blind_lerp, "Alpha")
    MEL.connect_material_property(blind_lerp, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.recompile_material(blind)
    save(blind)

    # Smoke puffs: translucent grey, faded through the "Opacity" parameter.
    smoke = new_material("M_Smoke", folder)
    set_props(smoke, blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT, shading_model=unreal.MaterialShadingModel.MSM_UNLIT, two_sided=True)
    smoke_color = MEL.create_material_expression(smoke, unreal.MaterialExpressionVectorParameter, -500, 0)
    set_props(smoke_color, parameter_name="Color", default_value=unreal.LinearColor(0.55, 0.55, 0.58, 1))
    smoke_opacity = MEL.create_material_expression(smoke, unreal.MaterialExpressionScalarParameter, -500, 200)
    set_props(smoke_opacity, parameter_name="Opacity", default_value=0.85)
    MEL.connect_material_property(smoke_color, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.connect_material_property(smoke_opacity, "", unreal.MaterialProperty.MP_OPACITY)
    MEL.recompile_material(smoke)
    save(smoke)

    # Monitor of a disabled camera: animated grey static.
    no_signal = new_material("M_Monitor_NoSignal", folder)
    set_props(no_signal, shading_model=unreal.MaterialShadingModel.MSM_UNLIT)
    ns_uv = MEL.create_material_expression(no_signal, unreal.MaterialExpressionTextureCoordinate, -900, 0)
    ns_time = MEL.create_material_expression(no_signal, unreal.MaterialExpressionTime, -900, 200)
    ns_noise = MEL.create_material_expression(no_signal, unreal.MaterialExpressionCustom, -400, 0)
    ns_inputs = []
    for input_name in ("UV", "T"):
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", input_name)
        ns_inputs.append(ci)
    set_props(ns_noise, output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3, description="NoSignal", inputs=ns_inputs,
              code="float2 p = floor(UV * 160 + frac(T * 7.0) * 97.0);\nfloat n = frac(sin(dot(p, float2(12.9898, 78.233))) * 43758.5453);\nreturn n.xxx * 0.35;")
    MEL.connect_material_expressions(ns_uv, "", ns_noise, "UV")
    MEL.connect_material_expressions(ns_time, "", ns_noise, "T")
    MEL.connect_material_property(ns_noise, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.recompile_material(no_signal)
    save(no_signal)

    # Focus highlight: additive white fresnel drawn over whatever the player looks at (overlay material).
    focus = new_material("M_FocusFresnel", folder)
    # Used on skeletal guns too (launchers): without the usage flag the overlay draws nothing there.
    set_props(focus, blend_mode=unreal.BlendMode.BLEND_ADDITIVE, shading_model=unreal.MaterialShadingModel.MSM_UNLIT, used_with_skeletal_mesh=True)
    fresnel = MEL.create_material_expression(focus, unreal.MaterialExpressionFresnel, -700, 0)
    set_props(fresnel, exponent=2.6, base_reflect_fraction=0.06)
    focus_color = MEL.create_material_expression(focus, unreal.MaterialExpressionVectorParameter, -700, 200)
    set_props(focus_color, parameter_name="Color", default_value=unreal.LinearColor(1.0, 1.0, 1.0, 1))
    focus_strength = MEL.create_material_expression(focus, unreal.MaterialExpressionScalarParameter, -700, 350)
    set_props(focus_strength, parameter_name="Strength", default_value=0.8)
    focus_pulse = MEL.create_material_expression(focus, unreal.MaterialExpressionCustom, -450, 350)
    focus_time = MEL.create_material_expression(focus, unreal.MaterialExpressionTime, -700, 500)
    pulse_input = unreal.CustomInput()
    pulse_input.set_editor_property("input_name", "T")
    set_props(focus_pulse, output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT1, description="Pulse", inputs=[pulse_input],
              code="return 0.8 + 0.2 * sin(T * 4.0);")
    MEL.connect_material_expressions(focus_time, "", focus_pulse, "T")
    focus_mul = MEL.create_material_expression(focus, unreal.MaterialExpressionMultiply, -250, 0)
    focus_mul2 = MEL.create_material_expression(focus, unreal.MaterialExpressionMultiply, -250, 200)
    focus_mul3 = MEL.create_material_expression(focus, unreal.MaterialExpressionMultiply, -100, 100)
    MEL.connect_material_expressions(fresnel, "", focus_mul, "A")
    MEL.connect_material_expressions(focus_color, "", focus_mul, "B")
    MEL.connect_material_expressions(focus_strength, "", focus_mul2, "A")
    MEL.connect_material_expressions(focus_pulse, "", focus_mul2, "B")
    MEL.connect_material_expressions(focus_mul, "", focus_mul3, "A")
    MEL.connect_material_expressions(focus_mul2, "", focus_mul3, "B")
    MEL.connect_material_property(focus_mul3, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.recompile_material(focus)
    save(focus)

    remote = create("MI_FocusFresnel_Remote", inst_folder, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    set_props(remote, parent=focus)
    MEL.set_material_instance_vector_parameter_value(remote, "Color", unreal.LinearColor(0.35, 0.75, 1.0, 1))
    MEL.set_material_instance_scalar_parameter_value(remote, "Strength", 2.0)
    save(remote)
    laser = create("MI_Laser", inst_folder, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    set_props(laser, parent=cone)
    MEL.set_material_instance_vector_parameter_value(laser, "Color", unreal.LinearColor(4.0, 0.05, 0.03, 0.85))
    save(laser)

    log("materials:", len(instances), "instances")
    return {"remote": remote, "laser": laser, "color": color, "cone": cone, "decal": decal, "camera_ring": camera_ring, "screen": screen, "pp": pp, "mi": instances,
            "pp_pill": pill, "pp_blind": blind, "smoke": smoke, "no_signal": no_signal, "focus": focus}


# ---------------------------------------------------------------------------------------------
# Animation
# ---------------------------------------------------------------------------------------------

ANIMS = "/Game/Characters/Mannequins/Anims"


def montage(name, source):
    seq = load(source)
    if not seq:
        log("WARN missing anim", source)
        return None
    factory = unreal.AnimMontageFactory()
    factory.set_editor_property("source_animation", seq)
    factory.set_editor_property("target_skeleton", seq.get_editor_property("skeleton"))
    m = create(name, path("Characters", "Shared", "Montages"), unreal.AnimMontage, factory)
    save(m)
    return m



FOOTSTEP_SURFACES = ("Concrete", "Stone", "Grass", "Sand", "Wood", "Metal")


def import_footstep_sounds():
    """Kenney Impact Sounds (CC0, Tools/Audio/Footsteps): five takes per surface and the landing thumps, imported once
    into Audio/SFX/Footsteps. Returns {name: [SoundWave...]} for Step_<Surface>, Land_Soft and Land_Heavy."""
    folder = path("Audio", "SFX", "Footsteps")
    ensure_folder(folder)
    source = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Tools", "Audio", "Footsteps")
    groups = ["Step_" + s for s in FOOTSTEP_SURFACES] + ["Land_Soft", "Land_Heavy"]
    tasks = []
    for group in groups:
        for i in range(5):
            name = "SW_%s_%02d" % (group, i)
            wav = os.path.join(source, name + ".wav")
            if EAL.does_asset_exist(folder + "/" + name) or not os.path.exists(wav):
                continue
            task = unreal.AssetImportTask()
            task.set_editor_property("filename", wav)
            task.set_editor_property("destination_path", folder)
            task.set_editor_property("destination_name", name)
            task.set_editor_property("automated", True)
            task.set_editor_property("replace_existing", True)
            task.set_editor_property("save", True)
            tasks.append(task)
    if tasks:
        AT.import_asset_tasks(tasks)
    return {group: [w for w in (load(folder + "/SW_%s_%02d" % (group, i)) for i in range(5)) if w] for group in groups}


# Soft dust for traversal (hands on a ledge, slides, ladders, vault landings).
TRAVERSAL_DUST = "/Game/Vefects/Flipbook_VFX/Shared/Particles/Dust/NS_Dust_Directional_Small_01"
SLIDE_SOUND = ("/Game/SFX_Essentials_FREE_SAMPLE/SFX_Essentials_20_FOOTSTEPS_02/Cues/"
               "FEETHmn_InsJ_Footsteps_Ice_Sliding_Long_01-01_Cue")


def set_traversal_fx(character_cdo, dust):
    """Traversal dust (ledge hands, slides, vault landings) and the ladder / gutter puffs up and down. The slide, ladder
    and footstep puffs only play when switched on in Project Settings -> Hitmen -> Juice."""
    set_props(character_cdo, traversal_dust_fx=dust, climb_fx=dust, ladder_descend_fx=dust, traversal_dust_scale=0.15)


# The surface table of DA_SoundSet: (row name, physical surface, step takes, noise multiplier, volume, pitch). Terrain
# tiles map their slope to grass / sand (earth) / stone (rock) in C++. Tile reuses the stone takes, higher and softer:
# a new surface needs no new recording.
SURFACE_TABLE = (
    ("Grass", "SURFACE_TYPE1", "Grass", 0.8, 1.0, 1.0),
    ("Stone", "SURFACE_TYPE2", "Stone", 1.0, 1.0, 1.0),
    ("Sand", "SURFACE_TYPE3", "Sand", 0.6, 1.0, 1.0),
    ("Wood", "SURFACE_TYPE4", "Wood", 1.1, 1.0, 1.0),
    ("Metal", "SURFACE_TYPE5", "Metal", 1.4, 1.0, 1.0),
    ("Tile", "SURFACE_TYPE6", "Stone", 1.1, 0.85, 1.18),
)


def surface_feedback(takes, noise=1.0, volume=1.0, pitch=1.0, effect=None, effect_scale=0.12):
    f = unreal.HitmenSurfaceFeedback()
    for key, value in (("sounds", takes), ("sound", None), ("noise_multiplier", noise), ("volume", volume), ("pitch", pitch),
                       ("effect", effect), ("effect_scale", effect_scale)):
        f.set_editor_property(key, value)
    return f


def set_surface_table(sound_set):
    """Footsteps and landings per physical surface, one place for every character (DA_SoundSet -> Surfaces). Each
    surface has a small dust puff, used only with Project Settings -> Hitmen -> Juice -> bFootstepFX."""
    sounds = import_footstep_sounds()
    dust = load(TRAVERSAL_DUST)
    rows = []
    for name, surface, takes, noise, volume, pitch in SURFACE_TABLE:
        row = unreal.HitmenSurfaceEntry()
        row.set_editor_property("surface", getattr(unreal.PhysicalSurface, surface))
        row.set_editor_property("name", name)
        row.set_editor_property("feedback", surface_feedback(sounds["Step_" + takes], noise, volume, pitch, dust))
        rows.append(row)
    set_props(sound_set, surfaces=rows, default_surface=surface_feedback(sounds["Step_Concrete"], effect=dust))


def set_footstep_sounds(character_cdo):
    """Landing thumps on the character's footstep component; the steps themselves come from the DA_SoundSet surface
    table (the component's own per-surface map stays empty: it only overrides a surface for one character)."""
    sounds = import_footstep_sounds()
    comp = component(character_cdo, "footstep_component")
    if not comp:
        return
    set_props(comp, surface_feedback={}, default_feedback=unreal.HitmenSurfaceFeedback(), land_thumps=sounds["Land_Soft"],
              hard_land_thumps=sounds["Land_Heavy"])

def build_animation():
    folder = path("Characters", "Shared", "Anims")
    ensure_folder(folder)
    abp_path = folder + "/ABP_HitmenCharacter"
    if not EAL.does_asset_exist(abp_path):
        EAL.duplicate_asset(ANIMS + "/Unarmed/ABP_Unarmed", abp_path)
    abp = load(abp_path)
    if abp:
        unreal.BlueprintEditorLibrary.reparent_blueprint(abp, unreal.HitmenAnimInstance.static_class())
    if abp:
        # Procedural layer: crouch / slide pose with planted feet, hands on ledges (no such animations in the project).
        unreal.HitmenAnimGraphTools.add_body_ik_node(abp, load(ANIMS + "/Unarmed/Attack/MM_Attack_01"), 0.3, True)
        unreal.BlueprintEditorLibrary.compile_blueprint(abp)
        save(abp)

    punch = montage("AM_Punch", ANIMS + "/Unarmed/Attack/MM_Attack_01")
    kill = montage("AM_StealthKill", ANIMS + "/Unarmed/Attack/MM_Attack_03")
    deaths = [montage("AM_Death_" + suffix, ANIMS + "/Death/MM_Death_" + suffix) for suffix in ("Front_01", "Back_01", "Left_01", "Right_01")]
    wave = montage("AM_Emote_Wave", ANIMS + "/Unarmed/Attack/MM_Attack_02")
    charged = montage("AM_Emote_Taunt", ANIMS + "/Unarmed/Attack/MM_ChargedAttack")
    dash = montage("AM_Emote_Hop", ANIMS + "/Unarmed/Jump/MM_Dash")
    hit_react = montage("AM_HitReact", ANIMS + "/Rifle/HitReact/MM_HitReact_Front_Lgt_01")

    anim_set = make_data("DA_AnimSet_Mannequin", path("Data", "AnimSets"), unreal.HitmenAnimSet)
    emotes = []
    for display, m in (("Wave", wave), ("Taunt", charged), ("Hop", dash)):
        e = unreal.HitmenEmote()
        e.set_editor_property("display_name", display)
        e.set_editor_property("montage", m)
        emotes.append(e)
    set_props(anim_set,
              idle=load(ANIMS + "/Unarmed/MM_Idle"),
              locomotion=load(ANIMS + "/Unarmed/BS_Idle_Walk_Run"),
              jump_start=load(ANIMS + "/Unarmed/Jump/MM_Jump"),
              fall_loop=load(ANIMS + "/Unarmed/Jump/MM_Fall_Loop"),
              land=load(ANIMS + "/Unarmed/Jump/MM_Land"),
              punch_montage=punch, stealth_kill_attacker_montage=kill, hit_react_montage=hit_react,
              first_person_unarmed_pose=load(ANIMS + "/Unarmed/MM_Idle"),
              death_montages=[d for d in deaths if d], emotes=emotes,
              menu_idles=[load(ANIMS + "/Unarmed/MM_Idle")])
    save(anim_set)

    if abp:
        # The ABP reads every animation from the anim set (UHitmenAnimInstance variables), plays
        # montages through a slot, and previews the mannequin set in the editor.
        try:
            unreal.get_default_object(abp.generated_class()).set_editor_property("anim_set", anim_set)
        except Exception as error:
            log("WARN anim set default on ABP:", error)
        unreal.HitmenAnimGraphTools.ensure_slot_before_output(abp, "DefaultSlot", False)
        wired = unreal.HitmenAnimGraphTools.bind_asset_pins_to_anim_set(abp, anim_set, True)
        log("animation: ABP asset pins bound to the anim set:", wired)
        save(abp)

    locomotion = load(ANIMS + "/Unarmed/BS_Idle_Walk_Run")
    if locomotion:
        # Only the dominant clip of the blend fires footsteps (walk and run would both step).
        try:
            set_props(locomotion, notify_trigger_mode=unreal.NotifyTriggerMode.HIGHEST_WEIGHTED_ANIMATION)
            save(locomotion)
        except Exception as error:
            log("WARN blend space notify mode:", error)
    add_footstep_notifies()
    return abp, anim_set


def add_footstep_notifies():
    """Two steps per cycle (left at 0, right at half) on every walk / jog clip; idempotent."""
    count = 0
    for gait in ("Walk", "Jog"):
        for direction in ("Fwd", "Bwd", "Left", "Right", "Fwd_Left", "Fwd_Right", "Bwd_Left", "Bwd_Right"):
            seq = load("%s/Unarmed/%s/MF_Unarmed_%s_%s" % (ANIMS, gait, gait, direction))
            if not seq or unreal.AnimationLibrary.is_valid_anim_notify_track_name(seq, "Footsteps"):
                continue
            unreal.AnimationLibrary.add_animation_notify_track(seq, "Footsteps")
            length = unreal.AnimationLibrary.get_sequence_length(seq)
            for time, bone in ((0.0, "foot_l"), (length * 0.5, "foot_r")):
                notify = unreal.AnimationLibrary.add_animation_notify_event(seq, "Footsteps", time, unreal.AnimNotify_HitmenFootstep)
                if notify:
                    notify.set_editor_property("foot_bone", bone)
            save(seq)
            count += 1
    log("animation: footstep notifies added to", count, "clips")


# ---------------------------------------------------------------------------------------------
# Projectiles, weapons
# ---------------------------------------------------------------------------------------------

FX = "/Game/Vefects/Flipbook_VFX/Shared/Particles/"
SFX = "/Game/Vefects/Flipbook_VFX/Shared/Audio/"
ESS = "/Game/SFX_Essentials_FREE_SAMPLE/"


def fx(rel):
    return load(FX + rel)


def projectile_bp(name, parent, mesh="sphere", scale=(0.1, 0.1, 0.1), material=None, rotation=None, **props):
    bp = make_blueprint(name, path("Weapons", "Projectiles"), parent)
    d = cdo(bp)
    # Cylinders are modelled along Z: lay them along the flight axis (X).
    set_mesh(component(d, "mesh"), SHAPES[mesh], scale, material, rotation=rotation or ((90, 0, 0) if mesh in ("cylinder", "cone") else None))
    movement_props = props.pop("movement", {})
    set_props(d, **props)
    if movement_props:
        set_props(component(d, "movement"), **movement_props)
    save(bp)
    return bp


# First-person motion per weapon (FHitmenFPMotion): hip / aim deltas (camera space cm), equip time, kick back (cm),
# up / side (deg) and spring stiffness. Machine guns sit lower in the hand; the sniper raises to the centre.
FP_MOTION = {
    "Pistol": dict(equip_time=0.18, kick_back=2.2, kick_up=3.5, kick_side=0.6, kick_stiffness=260.0),
    "SMG": dict(hip_offset=(0.0, 1.0, -4.0), equip_time=0.2, kick_back=0.9, kick_up=1.2, kick_side=0.5, kick_stiffness=320.0),
    "AssaultRifle": dict(hip_offset=(0.0, 1.0, -4.0), equip_time=0.22, kick_back=1.3, kick_up=1.6, kick_side=0.5, kick_stiffness=300.0),
    "Shotgun": dict(hip_offset=(0.0, 1.0, -4.0), equip_time=0.24, kick_back=4.5, kick_up=7.0, kick_side=1.2, kick_stiffness=160.0),
    "Minigun": dict(hip_offset=(0.0, 2.0, -6.0), equip_time=0.3, kick_back=0.6, kick_up=0.6, kick_side=0.4, kick_stiffness=380.0),
    # The scope comes up almost at once: a 0.08 s raise, the zoom starts right away, a short wobble on top of it.
    "Sniper": dict(hip_offset=(0.0, 0.0, -2.0), aim_offset=(0.0, -6.0, 4.0), equip_time=0.28, kick_back=5.0, kick_up=8.0, kick_side=1.0,
                   kick_stiffness=140.0, scope_raise_time=0.08, scope_wobble=0.8, scope_wobble_time=0.0),
    "Bow": dict(equip_time=0.2, kick_back=0.5, kick_up=0.5, kick_side=0.3, kick_stiffness=200.0),
    "RocketLauncher": dict(hip_offset=(0.0, 1.0, -3.0), equip_time=0.3, kick_back=4.0, kick_up=6.0, kick_side=1.0, kick_stiffness=150.0),
    "GrenadeLauncher": dict(hip_offset=(0.0, 1.0, -3.0), equip_time=0.28, kick_back=3.0, kick_up=4.5, kick_side=0.8, kick_stiffness=170.0),
    "BlackHole": dict(hip_offset=(0.0, 1.0, -3.0), equip_time=0.28, kick_back=3.0, kick_up=4.0, kick_side=0.8, kick_stiffness=170.0),
    "Goobyr": dict(hip_offset=(0.0, 1.0, -3.0), equip_time=0.28, kick_back=2.5, kick_up=3.5, kick_side=0.6, kick_stiffness=180.0),
    "Sword": dict(equip_time=0.15, kick_back=0.0, kick_up=0.0, kick_side=0.0),
}


def fp_motion(name):
    motion = unreal.HitmenFPMotion()
    for key, value in FP_MOTION.get(name, {}).items():
        if isinstance(value, tuple):
            value = unreal.Vector(*value)
        motion.set_editor_property(key, value)
    return motion


def build_weapons(mats):
    mi = mats["mi"]
    folder = path("Weapons", "Blueprints")
    hitscan = make_blueprint("BP_Weapon_Hitscan", folder, unreal.HitmenWeapon_Hitscan)
    projectile = make_blueprint("BP_Weapon_Projectile", folder, unreal.HitmenWeapon_Projectile)
    creature = make_blueprint("BP_Weapon_Creature", folder, unreal.HitmenWeapon_Creature)
    melee = make_blueprint("BP_Weapon_Melee", folder, unreal.HitmenWeapon_Melee)
    shotgun = make_blueprint("BP_Weapon_Shotgun", folder, unreal.HitmenWeapon_Hitscan)
    set_props(cdo(shotgun), pellet_spread=6.0)
    pickup = make_blueprint("BP_WeaponPickup", path("Weapons", "Pickups"), unreal.HitmenWeaponPickup)
    for bp in (hitscan, projectile, creature, melee, shotgun, pickup):
        save(bp)

    # Explosions: 3D toon fire and smoke (Anime_Stylized_VFX), never the 2D flipbook sheets (they read as comic book).
    toon = "/Game/Vefects/Anime_Stylized_VFX/VFX/Particles/"
    explosion_fx = load(toon + "NS_Bomb_Explosion")
    ground_fx = load(toon + "NS_Explosion_Fire_Ground")
    explosion_sfx = load(SFX + "SFX_ExplosionFire")
    impact_fx = fx("Impact/OneShot/NS_Impact_01_OS")
    impact_sfx = load(SFX + "SFX_Impact_01")
    smoke_trail = load("/Game/Vefects/Essential_Trails_VFX/Shared/Particles/NS_Trail_Simple_02")
    arrow = projectile_bp("BP_Projectile_Arrow", unreal.HitmenProjectile, "cylinder", (0.025, 0.025, 0.7), mi["MI_Wood"],
                          stick_on_impact=True, impact_noise_radius=300.0, impact_effect=None, impact_sound=impact_sfx,
                          movement={"projectile_gravity_scale": 0.6, "rotation_follows_velocity": True})
    rocket = projectile_bp("BP_Projectile_Rocket", unreal.HitmenProjectile, "cylinder", (0.12, 0.12, 0.6), mi["MI_Dark"],
                           explode_on_impact=True, explosion_noise_radius=1500.0, explosion_radius=500.0, explosion_damage=140.0, explosion_effect=explosion_fx,
                           explosion_sound=explosion_sfx, explosion_effect_scale=1.6, trail_effect=smoke_trail,
                           movement={"projectile_gravity_scale": 0.0, "rotation_follows_velocity": True})
    grenade = projectile_bp("BP_Projectile_Grenade", unreal.HitmenProjectile, "sphere", (0.15, 0.15, 0.15), mi["MI_Green"],
                            fuse_time=2.0, explosion_noise_radius=1500.0, explosion_radius=450.0, explosion_damage=120.0, explosion_effect=ground_fx,
                            explosion_sound=explosion_sfx, explosion_effect_scale=1.3,
                            movement={"should_bounce": True, "bounciness": 0.4})
    blackhole = projectile_bp("BP_Projectile_BlackHole", unreal.HitmenProjectile_BlackHole, "sphere", (0.3, 0.3, 0.3), mi["MI_Dark"],
                              movement={"projectile_gravity_scale": 0.0})
    # Goobyr gun: fires the critter itself (BP_Goobyr), one per shot; it hunts, leaps on and clings to its prey.
    goobyr = make_blueprint("BP_Goobyr", path("Characters", "Goobyr"), unreal.HitmenGoobyr)
    set_props(cdo(goobyr), puff_fx=fx("Dust/OneShot/NS_Dust_Directional_Small_01_OS"))
    save(goobyr)
    stone = projectile_bp("BP_Projectile_Stone", unreal.HitmenProjectile, "sphere", (0.08, 0.08, 0.08), mi["MI_Stone"],
                          impact_noise_radius=1600.0, impact_noise_type=unreal.HitmenNoiseType.DISTRACTION)
    dart = projectile_bp("BP_Projectile_SleepDart", unreal.HitmenProjectile, "cylinder", (0.02, 0.02, 0.2), mi["MI_Blue"],
                         status_on_hit=unreal.HitmenStatusEffect.ASLEEP, status_duration=25.0, movement={"projectile_gravity_scale": 0.0})
    flash = projectile_bp("BP_Projectile_Flashbang", unreal.HitmenProjectile_Flashbang, "cylinder", (0.08, 0.08, 0.15), mi["MI_White"],
                          explosion_effect=load(toon + "NS_Explosion_Ice_Omni"), explosion_sound=load(SFX + "SFX_ExplosionClassic"),
                          explosion_effect_scale=0.8, explosion_shake_intensity=1.2)
    smoke = projectile_bp("BP_Projectile_Smoke", unreal.HitmenProjectile_Smoke, "cylinder", (0.08, 0.08, 0.15), mi["MI_Metal"],
                          explosion_sound=load(SFX + "SFX_DustPuff_Cue"), explosion_shake_intensity=0.0)
    c4 = projectile_bp("BP_Projectile_C4", unreal.HitmenC4Charge, "cube", (0.15, 0.1, 0.05), mi["MI_Red"], explosion_effect=explosion_fx, explosion_effect_scale=1.6)
    # Tank shell: a glowing slug that flies straight (no gravity, near-instant), then a big blast.
    shell = projectile_bp("BP_Projectile_TankShell", unreal.HitmenProjectile, "sphere", (0.35, 0.35, 0.35), mats["laser"],
                          explode_on_impact=True, explosion_noise_radius=1500.0, explosion_radius=1200.0, explosion_damage=260.0, explosion_effect=explosion_fx,
                          explosion_sound=explosion_sfx, explosion_effect_scale=3.5, explosion_shake_intensity=6.0, trail_effect=smoke_trail,
                          movement={"projectile_gravity_scale": 0.0, "rotation_follows_velocity": True})

    # Gun pack (Weapons_Free) for firearms and melee; the launchers keep the template launcher.
    free = "/Game/Weapons_Free/Meshes/"
    pistol_mesh = load(free + "SM_pistol_001")
    rifle_mesh = load(free + "SM_rifle_001")
    shotgun_mesh = load(free + "SM_shotgun_001")
    sniper_mesh = load(free + "SM_sniper_rifle_001")
    knife_mesh = load(free + "SM_knife_001")
    pistol_skel = rifle_skel = None

    def pack(scale, yaw=90.0, loc=(0.0, 0.0, 0.0)):
        t = unreal.Transform()
        t.translation = unreal.Vector(*loc)
        t.rotation = unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw).quaternion()
        t.scale3d = unreal.Vector(scale, scale, scale)
        return t
    gl_mesh = load("/Game/Weapons/GrenadeLauncher/Meshes/SM_GrenadeLauncher")
    gl_skel = load("/Game/Weapons/GrenadeLauncher/Meshes/SKM_GrenadeLauncher")
    pistol_pose = load(ANIMS + "/Pistol/MF_Pistol_Idle_ADS")
    rifle_pose = load(ANIMS + "/Rifle/MF_Rifle_Idle_ADS")
    pistol_fire = montage("AM_Pistol_Fire", ANIMS + "/Pistol/MM_Pistol_Fire")
    rifle_fire = montage("AM_Rifle_Fire", ANIMS + "/Rifle/MM_Rifle_Fire")
    pistol_equip = montage("AM_Pistol_Equip", ANIMS + "/Pistol/MM_Pistol_Equip")
    rifle_equip = montage("AM_Rifle_Equip", ANIMS + "/Rifle/MM_Rifle_Equip")
    # NPCs in combat hold these aim poses (looped in code) between shots.
    pistol_aim = montage("AM_Pistol_Aim", ANIMS + "/Pistol/MF_Pistol_Idle_ADS")
    rifle_aim = montage("AM_Rifle_Aim", ANIMS + "/Rifle/MF_Rifle_Idle_ADS")
    # Guns carry no VFX (no muzzle flash, impact, dust or blood): the slots stay for the team's own effects.
    gun_fx = dict(muzzle_fx=None, impact_fx=None, surface_impact_fx=None, flesh_impact_fx=None,
                  fire_sound=load(SFX + "SFX_GunShot_Cue"), impact_sound=load(SFX + "SFX_Impact_01"),
                  dry_fire_sound=load(ESS + "SFX_Essentials_02_CLOCKS/Cues/CLOCKTick_InsJ_Clock-01_Ticking_Single-01_Cue"))
    # On the first-person arms the gun is turned so its barrel runs along the view and its top is up. Solved in
    # PIE by Tools/Editor/hitmen_fp_solve.py (the same for every gun, their VisualTransforms share one convention).
    fp_offset = unreal.Transform()
    fp_offset.rotation = unreal.Rotator(roll=9.5, pitch=0.9, yaw=-3.3).quaternion()
    gun_fx["first_person_attach_offset"] = fp_offset
    pistol_vis = dict(first_person_pose=pistol_pose, fire_montage=pistol_fire, equip_montage=pistol_equip, aim_montage=pistol_aim, **gun_fx)
    pistol_vis["fire_sound"] = load(SFX + "SFX_DustPuff_Cue")
    # First person, every gun uses the two-hand pistol hold (the arms offsets are tuned for it); the body keeps the
    # rifle montages. Swap first_person_pose per weapon once dedicated first-person rifle poses exist.
    rifle_vis = dict(first_person_pose=pistol_pose, fire_montage=rifle_fire, equip_montage=rifle_equip, aim_montage=rifle_aim, **gun_fx)
    # Long guns: same hold, a little smaller so the stock does not fill the view.
    long_offset = unreal.Transform()
    long_offset.rotation = fp_offset.rotation
    long_offset.scale3d = unreal.Vector(0.75, 0.75, 0.75)
    rifle_vis["first_person_attach_offset"] = long_offset
    launcher_vis = dict(rifle_vis)
    launcher_offset = unreal.Transform()
    launcher_offset.rotation = fp_offset.rotation
    launcher_offset.scale3d = unreal.Vector(0.55, 0.55, 0.55)
    launcher_vis["first_person_attach_offset"] = launcher_offset
    knife_offset = unreal.Transform()
    knife_offset.rotation = unreal.Rotator(roll=2.8, pitch=-45.2, yaw=72.1).quaternion()
    bow_offset = unreal.Transform()
    bow_offset.rotation = unreal.Rotator(roll=0.2, pitch=-8.2, yaw=86.8).quaternion()
    bow_offset.scale3d = unreal.Vector(0.5, 0.5, 0.5)
    launcher_vis["fire_sound"] = load("/Game/Weapons/GrenadeLauncher/Audio/FirstPersonTemplateWeaponFire02")

    A = unreal.HitmenFireMode
    weapons = {
        # name: (display, class bp, props). Recoil is in degrees (kick up, then recovers).
        "Pistol": ("Silenced pistol", hitscan, dict(fire_mode=A.SINGLE, rounds_per_minute=260.0, damage=34.0, headshot_multiplier=3.0,
                   silenced=True, can_holster=True, noise_radius=0.0, impact_noise_radius=300.0, start_ammo=24, max_ammo=72, ammo_per_pickup=12, hip_spread=1.2, aim_spread=0.25,
                   recoil_pitch=1.6, recoil_yaw_random=0.35, static_mesh=pistol_mesh, skeletal_mesh=None, visual_transform=pack(0.45), **pistol_vis)),
        "SMG": ("SMG", hitscan, dict(fire_mode=A.AUTOMATIC, rounds_per_minute=900.0, damage=13.0, start_ammo=90, max_ammo=240,
                ammo_per_pickup=45, hip_spread=3.0, aim_spread=1.2, noise_radius=600.0, impact_noise_radius=500.0, recoil_pitch=0.55, recoil_yaw_random=0.35,
                static_mesh=rifle_mesh, skeletal_mesh=None, visual_transform=pack(0.5), **rifle_vis)),
        "AssaultRifle": ("Assault rifle", hitscan, dict(fire_mode=A.AUTOMATIC, rounds_per_minute=620.0, damage=22.0, start_ammo=90,
                         max_ammo=210, ammo_per_pickup=30, hip_spread=2.0, aim_spread=0.5, noise_radius=700.0, impact_noise_radius=600.0, recoil_pitch=0.8,
                         recoil_yaw_random=0.3, static_mesh=rifle_mesh, skeletal_mesh=None, visual_transform=pack(0.5), **rifle_vis)),
        "Shotgun": ("Shotgun", shotgun, dict(fire_mode=A.SINGLE, rounds_per_minute=70.0, damage=25.0, pellet_count=9, range=2500.0,
                    start_ammo=16, max_ammo=40, ammo_per_pickup=6, hip_spread=1.0, aim_spread=0.6, noise_radius=800.0, impact_noise_radius=600.0,
                    recoil_pitch=3.5, recoil_yaw_random=0.6, static_mesh=shotgun_mesh, skeletal_mesh=None, visual_transform=pack(0.5), **rifle_vis)),
        "Minigun": ("Minigun", hitscan, dict(fire_mode=A.AUTOMATIC, rounds_per_minute=1100.0, damage=9.0, spin_up_time=1.2, spin_up_start_rpm=450.0, spin_down_grace=0.4, start_ammo=300,
                    max_ammo=600, ammo_per_pickup=150, hip_spread=3.0, aim_spread=2.0, noise_radius=900.0, impact_noise_radius=700.0, recoil_pitch=0.3,
                    recoil_yaw_random=0.4, static_mesh=rifle_mesh, skeletal_mesh=None, visual_transform=pack(0.5), **rifle_vis)),
        "Sniper": ("Sniper rifle", hitscan, dict(fire_mode=A.SINGLE, rounds_per_minute=40.0, damage=120.0, headshot_multiplier=3.0,
                   range=30000.0, start_ammo=10, max_ammo=30, ammo_per_pickup=5, hip_spread=4.0, aim_spread=0.0, aim_fov=20.0,
                   recoil_pitch=5.0, recoil_yaw_random=0.5, noise_radius=800.0, impact_noise_radius=700.0, scope_overlay=True,
                   static_mesh=sniper_mesh, skeletal_mesh=None, visual_transform=pack(0.55), **rifle_vis)),
        "Bow": ("Bow", projectile, dict(fire_mode=A.SINGLE, rounds_per_minute=60.0, damage=55.0, headshot_assist_radius=15.0, charge_to_fire=True, full_charge_time=1.0,
                projectile_class=gen_class(arrow), projectile_speed=5000.0, silenced=True, noise_radius=0.0, start_ammo=12, max_ammo=30,
                ammo_per_pickup=6, recoil_pitch=0.8, first_person_pose=pistol_pose, first_person_attach_offset=bow_offset)),
        "RocketLauncher": ("Rocket launcher", projectile, dict(fire_mode=A.SINGLE, rounds_per_minute=40.0, projectile_class=gen_class(rocket),
                           projectile_speed=3000.0, start_ammo=4, max_ammo=8, ammo_per_pickup=2, noise_radius=1200.0, impact_noise_radius=0.0, recoil_pitch=4.0,
                           back_blast_fx=None,
                           static_mesh=gl_mesh, skeletal_mesh=gl_skel, **launcher_vis)),
        "GrenadeLauncher": ("Grenade launcher", projectile, dict(fire_mode=A.SINGLE, rounds_per_minute=70.0, projectile_class=gen_class(grenade),
                            projectile_speed=2200.0, start_ammo=6, max_ammo=12, ammo_per_pickup=3, noise_radius=1000.0, impact_noise_radius=0.0, recoil_pitch=2.5,
                            static_mesh=gl_mesh, skeletal_mesh=gl_skel, **launcher_vis)),
        "Goobyr": ("Goobyr gun", creature, dict(fire_mode=A.SINGLE, rounds_per_minute=120.0, damage=0.0, creature_class=gen_class(goobyr),
                   creature_launch_lift=250.0, projectile_speed=1300.0, start_ammo=8, max_ammo=16, ammo_per_pickup=4, noise_radius=400.0, impact_noise_radius=0.0, recoil_pitch=2.0,
                   static_mesh=gl_mesh, skeletal_mesh=gl_skel, **launcher_vis)),
        "BlackHole": ("Black hole gun", projectile, dict(fire_mode=A.SINGLE, rounds_per_minute=20.0, projectile_class=gen_class(blackhole),
                      projectile_speed=1800.0, start_ammo=2, max_ammo=4, ammo_per_pickup=1, noise_radius=500.0, impact_noise_radius=0.0, recoil_pitch=2.0,
                      static_mesh=gl_mesh, skeletal_mesh=gl_skel, **launcher_vis)),
        "Sword": ("Knife", melee, dict(fire_mode=A.SINGLE, rounds_per_minute=90.0, damage=75.0, uses_ammo=False, melee_range=190.0,
                  melee_radius=45.0, silenced=True, noise_radius=0.0, static_mesh=knife_mesh, skeletal_mesh=None, visual_transform=pack(0.5, 0.0),
                  first_person_pose=pistol_pose, first_person_attach_offset=knife_offset)),
    }
    datas = {}
    for name, (display, bp, props) in weapons.items():
        data = make_data("DA_Weapon_" + name, path("Data", "Weapons"), unreal.HitmenWeaponData)
        set_props(data, display_name=display, weapon_class=gen_class(bp), pickup_class=gen_class(pickup), fp_motion=fp_motion(name), **props)
        set_props(data, **weapon_juice(name))
        set_props(data, **WEAPON_BALANCE.get(name, {}))
        muzzle = weapon_muzzle_offset(data)
        if muzzle:
            set_props(data, muzzle_offset=muzzle)
        save(data)
        datas[name] = data
    log("weapons:", len(datas))
    return datas, {"stone": stone, "dart": dart, "flash": flash, "smoke": smoke, "c4": c4, "shell": shell}


# ---------------------------------------------------------------------------------------------
# Abilities
# ---------------------------------------------------------------------------------------------

def build_abilities(projectiles, mats):
    mi = mats["mi"]
    actor_folder = path("Abilities", "Actors")
    smoke_cloud = make_blueprint("BP_SmokeCloud", actor_folder, unreal.HitmenSmokeCloud)
    smoke_cdo = cdo(smoke_cloud)
    set_props(smoke_cdo, puff_material=mats["smoke"], puff_mesh=load(SHAPES["sphere"]))
    smoke_effect = component(smoke_cdo, "effect")
    if smoke_effect:
        set_props(smoke_effect, asset=load("/Game/Vefects/Smoke_Bombs_VFX/Skills/Loop/NS_SmokeBomb_Classic_L"))
    save(smoke_cloud)
    trap = make_blueprint("BP_Trap", actor_folder, unreal.HitmenTrap)
    set_mesh(component(cdo(trap), "mesh"), SHAPES["cylinder"], (0.8, 0.8, 0.05), mi["MI_Metal"])
    wind = make_blueprint("BP_WindMine", actor_folder, unreal.HitmenWindMine)
    set_mesh(component(cdo(wind), "mesh"), SHAPES["cylinder"], (0.4, 0.4, 0.08), mi["MI_Blue"])
    ability_pickup = make_blueprint("BP_AbilityPickup", path("Abilities", "Pickups"), unreal.HitmenAbilityPickup)
    set_mesh(component(cdo(ability_pickup), "mesh"), SHAPES["sphere"], (0.3, 0.3, 0.3), mi["MI_Gold"], location=(0, 0, 40))
    for bp in (smoke_cloud, trap, wind, ability_pickup):
        save(bp)

    M = unreal.HitmenAbilitySlot.MOVE
    P = unreal.HitmenAbilitySlot.MANIPULATION
    abilities = [
        ("Blink", M, unreal.HitmenAbility_Blink, "Hold to aim, release to teleport.", {}),
        ("DoubleJump", M, unreal.HitmenAbility_DoubleJump, "Jump a second time in the air.", {}),
        ("Jetpack", M, unreal.HitmenAbility_Jetpack, "Hold to fly while fuel lasts.", {}),
        ("Dash", M, unreal.HitmenAbility_Dash, "Burst of speed.", {}),
        ("Hook", M, unreal.HitmenAbility_Hook, "Grapple and get pulled to a surface.", {}),
        ("Transposition", M, unreal.HitmenAbility_Transposition, "Swap places with the aimed character.", {}),
        ("Pill", M, unreal.HitmenAbility_Pill, "Damage, speed and resistance boost. Strange vision.", {}),
        ("Invisibility", M, unreal.HitmenAbility_Invisibility, "Become invisible for a while.", {}),
        ("Armor", M, unreal.HitmenAbility_Armor, "Armor plates and damage resistance.", {}),
        ("C4", M, unreal.HitmenAbility_C4, "Throw a charge, press again to detonate.", {"charge_class": gen_class(projectiles["c4"])}),
        ("Stone", P, unreal.HitmenAbility_Stone, "Throw a stone to make a noise.", {"projectile_class": gen_class(projectiles["stone"])}),
        ("RemoteDistraction", P, unreal.HitmenAbility_RemoteDistraction, "Trigger a distraction from afar.", {}),
        ("SleepDart", P, unreal.HitmenAbility_SleepDart, "Put one target to sleep.", {"projectile_class": gen_class(projectiles["dart"])}),
        ("Charm", P, unreal.HitmenAbility_Charm, "The target fights for you.", {}),
        ("Flashbang", P, unreal.HitmenAbility_Flashbang, "Stuns everyone around.", {"projectile_class": gen_class(projectiles["flash"])}),
        ("SmokeGrenade", P, unreal.HitmenAbility_SmokeGrenade, "Blocks sight.", {"projectile_class": gen_class(projectiles["smoke"])}),
        ("Lighter", P, unreal.HitmenAbility_Lighter, "Make a body vanish.", {}),
        ("MultiKill", P, unreal.HitmenAbility_MultiKill, "Mark targets: kill one, kill all.", {}),
        ("Trap", P, unreal.HitmenAbility_Trap, "Place a trap that holds whoever steps on it.", {"device_class": gen_class(trap)}),
        ("WindMine", P, unreal.HitmenAbility_WindMine, "Place a mine that blows everyone away.", {"device_class": gen_class(wind)}),
        ("PoisonVial", P, unreal.HitmenAbility_PoisonVial, "Poison a drink or a vent.", {}),
    ]
    move, manip = [], []
    for name, slot, cls, description, props in abilities:
        sub = "Move" if slot == M else "Manipulation"
        bp = make_blueprint("BP_Ability_" + name, path("Abilities", sub, name), cls)
        if props:
            set_props(cdo(bp), **props)
        save(bp)
        data = make_data("DA_Ability_" + name, path("Data", "Abilities"), unreal.HitmenAbilityData)
        display = "".join(" " + c if c.isupper() and i > 0 else c for i, c in enumerate(name))
        set_props(data, display_name=display, description=description, slot=slot, ability_class=gen_class(bp), pickup_class=gen_class(ability_pickup))
        save(data)
        (move if slot == M else manip).append(data)
    log("abilities:", len(move), "move,", len(manip), "manipulation")
    return move, manip


# ---------------------------------------------------------------------------------------------
# Cosmetics, catalog, rules, maps
# ---------------------------------------------------------------------------------------------

def build_cosmetics(mats):
    mi = mats["mi"]
    S = unreal.HitmenCosmeticSlot
    # Three slots (head / body / legs), placeholder basic shapes the team replaces with real meshes.
    items = [
        ("Fedora", S.HEAD, "cylinder", (0.32, 0.32, 0.08), "head", (0, 10, 18), mi["MI_Dark"]),
        ("Beanie", S.HEAD, "sphere", (0.24, 0.24, 0.14), "head", (0, 8, 14), mi["MI_Red"]),
        ("Cap", S.HEAD, "cylinder", (0.26, 0.26, 0.05), "head", (0, 10, 16), mi["MI_Blue"]),
        ("Moustache", S.HEAD, "cube", (0.06, 0.012, 0.012), "head", (10, 0, -3), mi["MI_Dark"]),
        ("Glasses", S.HEAD, "cube", (0.16, 0.02, 0.03), "head", (11, 0, 4), mi["MI_Glass"]),
        ("Scarf", S.BODY, "cylinder", (0.22, 0.22, 0.06), "neck_01", (0, 0, 0), mi["MI_Yellow"]),
        ("Backpack", S.BODY, "cube", (0.3, 0.15, 0.4), "spine_03", (0, -25, 0), mi["MI_Green"]),
        ("Vest", S.BODY, "cube", (0.42, 0.28, 0.45), "spine_03", (0, 0, 0), mi["MI_Dark"]),
        ("Belt", S.LEGS, "cylinder", (0.32, 0.32, 0.04), "pelvis", (0, 0, 0), mi["MI_Wood"]),
        ("Holster", S.LEGS, "cube", (0.1, 0.06, 0.2), "thigh_r", (0, 12, -10), mi["MI_Dark"]),
        ("KneePad", S.LEGS, "sphere", (0.12, 0.12, 0.12), "calf_r", (0, 8, 0), mi["MI_Metal"]),
    ]
    result = []
    for name, slot, shape, scale, socket, offset, material in items:
        data = make_data("DA_Cosmetic_" + name, path("Data", "Cosmetics"), unreal.HitmenCosmeticItem)
        transform = unreal.Transform(unreal.Vector(*offset), unreal.Rotator(0, 0, 0), unreal.Vector(*scale))
        set_props(data, display_name=name, slot=slot, static_mesh=load(SHAPES[shape]), attach_socket=socket, attach_offset=transform)
        save(data)
        result.append(data)
    return result


def build_body_container(world_folder, mi):
    """BP_BodyContainer: a hollow bin (210 x 110 x 118, built in C++ from its size) with a lid hinged on its back edge
    and a peek slit in the front wall; holds 2 bodies, and you can hide inside crouched."""
    bp = make_blueprint("BP_BodyContainer", world_folder + "/Container", unreal.HitmenBodyContainer)
    d = cdo(bp)
    set_mesh(component(d, "mesh"), SHAPES["cube"], None, mi["MI_Green"])
    set_mesh(component(d, "lid"), SHAPES["cube"], None, mi["MI_Dark"])
    save(bp)
    return bp


def difficulty_presets():
    """Per-difficulty values (also used by hitmen_patch_070). Guards hit harder than 0.6 (players have 150 HP and
    regenerate): a guard that has you in the open kills you in a few bursts."""
    D = unreal.HitmenDifficulty

    def preset(retrieval, weapons, items, sight, suspicion, damage, aim):
        p = unreal.HitmenDifficultyPreset()
        set_props(p, retrieval_point_count=retrieval, weapon_spawn_count=weapons, item_spawn_count=items, npc_sight_range_multiplier=sight,
                  npc_suspicion_rate_multiplier=suspicion, npc_damage_multiplier=damage, npc_aim_error_degrees=aim)
        return p

    return {D.EASY: preset(4, 10, 10, 0.8, 0.7, 0.35, 7.0),
            D.NORMAL: preset(3, 6, 6, 1.0, 1.0, 0.55, 4.0),
            D.HARD: preset(2, 4, 4, 1.2, 1.4, 0.8, 2.5)}


def build_rules():
    rules = make_data("DA_MatchRules_Default", path("Data", "Rules"), unreal.HitmenMatchRules)
    set_props(rules, difficulty_presets=difficulty_presets())
    save(rules)
    return rules


FONT_SOURCE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Fonts", "BarlowCondensed")
FONT_FACES = ("Light", "Regular", "Medium", "SemiBold", "Bold", "Italic", "SemiBoldItalic")


def build_fonts():
    """FNT_Barlow: Barlow Condensed (OFL, Tools/Fonts) as one composite font with named typefaces."""
    folder = path("UI", "Fonts")
    ensure_folder(folder)
    faces = []
    for face in FONT_FACES:
        asset_path = folder + "/FF_Barlow_" + face
        if not EAL.does_asset_exist(asset_path):
            task = unreal.AssetImportTask()
            set_props(task, filename=os.path.abspath(os.path.join(FONT_SOURCE, "BarlowCondensed-%s.ttf" % face)),
                      destination_path=folder, destination_name="FF_Barlow_" + face, automated=True, replace_existing=True, save=True)
            AT.import_asset_tasks([task])
        faces.append(load(asset_path))
    if not all(faces):
        log("WARN font faces missing", [f for f, a in zip(FONT_FACES, faces) if not a])
        return None
    font = unreal.HitmenContentTools.build_composite_font(folder + "/FNT_Barlow", faces, list(FONT_FACES))
    save(font)
    log("fonts: FNT_Barlow with", len(faces), "typefaces")
    return font


def build_sound_set():
    """DA_SoundSet: placeholder sounds for every EHitmenSound (Project Settings > Hitmen > Sound Set)."""
    S = unreal.HitmenSound
    hb = "/Game/HeartBeats/"
    clock = ESS + "SFX_Essentials_02_CLOCKS/Cues/CLOCKTick_InsJ_Clock-01_Ticking_Single-0"
    chains = ESS + "SFX_Essentials_04_CHAINS/Cues/CHAINImpt_InsJ_Chains_Metal_"
    whoosh = ESS + "SFX_Essentials_08_SWOOSH/Cues/WHSH_InsJ_Whooshing_Bamboo_01-01_Cue"
    machine = ESS + "SFX_Essentials_12_MACHINES/Cues/MACHOffi_InsJ_Machine-01_Turning-On_01_Cue"
    steps = ESS + "SFX_Essentials_20_FOOTSTEPS_02/Cues/FEETHmn_InsJ_Footsteps_"
    entries = {
        S.UI_HOVER: (clock + "2_Cue", 0.35), S.UI_CLICK: (clock + "1_Cue", 0.6), S.UI_BACK: (whoosh, 0.35),
        # Confirm (team change, ready): the same short tick as a click, a little softer. No match-start sting.
        S.UI_CONFIRM: (clock + "1_Cue", 0.45), S.COUNTDOWN: (clock + "1_Cue", 0.9),
        S.HEARTBEAT: (hb + "Action/Cue/LowHealth_Cue", 0.8), S.PUNCH_WHOOSH: (whoosh, 0.7),
        S.DOOR_OPEN: (chains + "Lifting_Close_02-01_Cue", 0.35), S.DOOR_CLOSE: (chains + "Dropping_Close_01-01_Cue", 0.35),
        S.WINDOW_OPEN: (chains + "Lifting_Close_02-01_Cue", 0.3), S.CONTAINER_OPEN: (chains + "Dropping_Close_01-01_Cue", 0.4),
        S.LOCKER_ENTER: (chains + "Dropping_Close_01-01_Cue", 0.45), S.LOCKER_EXIT: (chains + "Lifting_Close_02-01_Cue", 0.45),
        S.ZIPLINE_RIDE: (whoosh, 0.8), S.CLIMB_GRAB: (steps + "Wood_Jogging_Trainers_02-01_Single_01_Cue", 0.6),
        S.KEYCARD_PICKUP: ("/Game/Vefects/Item_Pickup_VFX/Audio/SND_Item_Rare_L_Cue", 0.5),
        S.WEAPON_PICKUP: (chains + "Lifting_Close_02-01_Cue", 0.4), S.ITEM_PICKUP: ("/Game/Vefects/Item_Pickup_VFX/Audio/SND_Item_Common_L_Cue", 0.5),
        S.EXPLOSION: (SFX + "SFX_ExplosionFire", 1.0), S.SPOTTED: (hb + "Action/Cue/Adrenaline1_Cue", 0.6),
        S.CAMERA_ALARM: (hb + "Futuristic/Cue/AICorePulse1_Cue", 0.7), S.BREAKER_SWITCH: (machine, 0.8),
        S.HACK: (hb + "Futuristic/Cue/Cybernetic1_Cue", 0.6), S.PICKPOCKET: (whoosh, 0.4),
        S.SIGHTROOM_ON: (hb + "Ambient/Cue/ReversedEcho1_Cue", 0.6), S.SIGHTROOM_OFF: (hb + "Ambient/Cue/ReversedEcho2_Cue", 0.4),
        S.LANDING: (path("Audio", "SFX", "Footsteps") + "/SW_Land_Soft_00", 0.6), S.PARACHUTE: (whoosh, 0.6),
        S.DEATH: (hb + "Action/Cue/Slowdown1_Cue", 0.8), S.TURRET_LOCK_ON: (hb + "Futuristic/Cue/NeonPulse1_Cue", 0.6),
        S.HEADSHOT_HIT: (hb + "FX_Heartbeats/Cue/MetalHeartbeat1_Cue", 0.6), S.HACK_LOOP: (hb + "Futuristic/Cue/Cybernetic1_Cue", 0.45),
        S.HACK_COMPLETE: ("/Game/Vefects/Item_Pickup_VFX/Audio/SND_Item_Rare_L_Cue", 0.55),
        S.RADIO_LOOP: (ESS + "SFX_Essentials_05_GLITCH/Cues/COMRadio_InsJ_Radio_Noise_Long-Wave_01-01_LOOP_Cue", 0.7),
        S.MOUNTED_GUN_FIRE: (SFX + "SFX_GunShot_Cue", 0.8), S.TANK_FIRE: (SFX + "SFX_ExplosionClassic", 1.0),
        S.LANDING_HARD: (path("Audio", "SFX", "Footsteps") + "/SW_Land_Heavy_00", 0.9), S.SLIDE: (SLIDE_SOUND, 0.45),
        S.TARGET_ELIMINATED: (hb + "Action/Cue/Slowdown3_Cue", 0.9),
        # Synthesized (Tools/Audio/hitmen_synth_sfx.py, imported by hitmen_patch_0110.py step "zipline").
        S.ZIPLINE_ENTER: ("/Game/Hitmen/Audio/SFX/Synth/SW_ZiplineEnter", 0.7),
        S.ZIPLINE_LOOP: ("/Game/Hitmen/Audio/SFX/Synth/SW_ZiplineLoop", 0.4),
    }
    data = make_data("DA_SoundSet", path("Data"), unreal.HitmenSoundSet)
    sounds, volumes = {}, {}
    for event, (asset_path, volume) in entries.items():
        asset = load(asset_path)
        if asset:
            sounds[event] = asset
            volumes[event] = volume
        else:
            log("WARN missing sound", asset_path)
    G, W, F = unreal.HitmenSoundSpace.GUNSHOT, unreal.HitmenSoundSpace.WORLD, unreal.HitmenSoundSpace.FOOTSTEP
    spaces = {S.EXPLOSION: G, S.TANK_FIRE: G, S.MOUNTED_GUN_FIRE: G, S.LANDING: F, S.LANDING_HARD: F}
    set_props(data, sounds=sounds, volumes=volumes, attenuations=build_attenuations(), spaces=spaces)
    set_surface_table(data)
    save(data)
    build_voice_attenuation()
    return data


def build_voice_attenuation():
    """SA_Hitmen_Voice: proximity chat falloff (Project Settings > Hitmen > Watchers > VoiceAttenuation): full voice
    within 4 m, gone at 25 m, muffled through walls."""
    asset = create("SA_Hitmen_Voice", path("Audio", "Attenuation"), unreal.SoundAttenuation, unreal.SoundAttenuationFactory())
    if not asset:
        return None
    settings = asset.get_editor_property("attenuation")
    set_props(settings, attenuate=True, spatialize=True, attenuation_shape=unreal.AttenuationShape.SPHERE,
              attenuation_shape_extents=unreal.Vector(400.0, 0.0, 0.0), falloff_distance=2100.0,
              distance_algorithm=unreal.AttenuationDistanceModel.NATURAL_SOUND, enable_occlusion=True,
              occlusion_trace_channel=unreal.CollisionChannel.ECC_VISIBILITY, occlusion_low_pass_filter_frequency=1500.0,
              occlusion_volume_attenuation=0.5, occlusion_interpolation_time=0.2)
    asset.set_editor_property("attenuation", settings)
    save(asset)
    return asset


# NPC barks per alert reason (Hitman-style: every change of awareness is said out loud). Subtitles only until the
# team records voices (DA_Barks Voices, same index as the line).
BARKS = {
    "GLIMPSE": ("Hm?", "What was that?", "Someone there?", "Did something just move?"),
    "APPROACH": ("I'm going to check that out.", "Who's there? Show yourself.", "Hold on, let me take a look."),
    "NOISE": ("What was that noise?", "Did you hear that?", "Something's off over there."),
    "GUNFIRE": ("Shots fired!", "Gunfire! Over there!", "That was a gunshot!"),
    "BODY": ("Man down! We've got a body!", "Body here! Call it in!", "Oh no... Lock this place down!"),
    "SLEEPER": ("Hey! Wake up!", "Sleeping on duty? Get up!", "Come on, on your feet."),
    "EVIDENCE": ("Who left a weapon lying here?", "That shouldn't be here. I'll take it."),
    "DAMAGE": ("I'm hit!", "Taking fire!", "Where's that coming from?"),
    "CALL": ("Copy, on my way!", "Heading there now!", "Understood, moving in."),
    "SPOTTED": ("Intruder!", "There! Hostile spotted!", "Stop right there!"),
    "LOST_TARGET": ("Lost visual!", "Where did they go?", "Spread out, find them!"),
    "SEARCH_OVER": ("Nothing. Stay sharp.", "They're gone... for now.", "Back to positions, eyes open."),
    "ALL_CLEAR": ("Must have been nothing.", "All clear.", "Guess I'm hearing things."),
    "TAKE_COVER": ("Get down!", "Sniper! Take cover!", "Where's that coming from? Cover!"),
    "PANIC": ("They're picking us off!", "I'm not dying here!", "Somebody help! They're everywhere!"),
}


def build_barks():
    """DA_Barks (Project Settings > Hitmen > AI > Bark Set). Lines are only written while the asset has none, so the
    team's edits survive a re-run."""
    data = make_data("DA_Barks", path("Data"), unreal.HitmenBarkSet)
    if data and not data.get_editor_property("lines"):
        lines = {}
        for reason, texts in BARKS.items():
            entry = unreal.HitmenBarkLines()
            entry.set_editor_property("lines", [unreal.Text(t) for t in texts])
            lines[getattr(unreal.HitmenAlertReason, reason)] = entry
        data.set_editor_property("lines", lines)
        save(data)
        log("barks:", len(lines), "reasons")
    return data


# Sound spaces: every 3D sound goes through one of these (falloff + occlusion), so a guard's steps across
# the map are not heard. (inner radius, falloff distance, low-pass with distance, occlusion)
ATTENUATIONS = {
    "World": (200.0, 1800.0, False, True),
    "Footstep": (150.0, 1450.0, False, True),
    "Gunshot": (600.0, 7000.0, True, True),
    "Impact": (150.0, 2400.0, True, True),
}


def build_attenuations():
    """SA_Hitmen_* attenuation assets, one per EHitmenSoundSpace; returns {space: asset} for DA_SoundSet."""
    folder = path("Audio", "Attenuation")
    result = {}
    for name, (inner, falloff, lpf, occlusion) in ATTENUATIONS.items():
        asset = create("SA_Hitmen_" + name, folder, unreal.SoundAttenuation, unreal.SoundAttenuationFactory())
        if not asset:
            continue
        settings = asset.get_editor_property("attenuation")
        set_props(settings, attenuate=True, spatialize=True, attenuation_shape=unreal.AttenuationShape.SPHERE,
                  attenuation_shape_extents=unreal.Vector(inner, 0.0, 0.0), falloff_distance=falloff,
                  distance_algorithm=unreal.AttenuationDistanceModel.NATURAL_SOUND, enable_occlusion=occlusion,
                  occlusion_trace_channel=unreal.CollisionChannel.ECC_VISIBILITY, occlusion_low_pass_filter_frequency=1200.0,
                  occlusion_volume_attenuation=0.45, occlusion_interpolation_time=0.15, attenuate_with_lpf=lpf,
                  lpf_radius_min=inner * 2.0, lpf_radius_max=falloff, lpf_frequency_at_min=20000.0, lpf_frequency_at_max=2500.0)
        asset.set_editor_property("attenuation", settings)
        save(asset)
        result[getattr(unreal.HitmenSoundSpace, name.upper())] = asset
    log("sound: attenuations", len(result))
    return result


def build_catalog(weapons, move, manip, cosmetics):
    catalog = make_data("DA_Catalog", path("Data"), unreal.HitmenCatalog)
    set_props(catalog, weapons=list(weapons.values()), loot_weapons=[w for k, w in weapons.items() if k != "Pistol"],
              move_abilities=move, manipulation_abilities=manip, cosmetics=cosmetics)
    save(catalog)
    return catalog


def build_maps():
    maps = []
    for name, display, carousel, half in (("LDTest", "San Lazaro", True, 12800.0), ("Empty_01", "Empty 01", True, 10000.0),
                                          ("Empty_02", "Empty 02", True, 10000.0), ("Gym", "Debug gym", False, 3800.0)):
        data = make_data("DA_Map_" + name, path("Data", "Maps"), unreal.HitmenMapDefinition)
        level = unreal.SoftObjectPath(path("Maps", "L_" + name) + ".L_" + name)
        bounds = unreal.Box2D(unreal.Vector2D(-half, -half), unreal.Vector2D(half, half))
        set_props(data, display_name=display, show_in_carousel=carousel, world_bounds=bounds)
        try:
            data.set_editor_property("level", level)
        except Exception as error:
            log("WARN map level", name, error)
        save(data)
        maps.append(data)
    return maps


# ---------------------------------------------------------------------------------------------
# Characters, controllers, game modes, HUD, widgets
# ---------------------------------------------------------------------------------------------

def build_widgets():
    folder_menu = path("UI", "Menus")
    folder_hud = path("UI", "HUD")
    w = {}
    for name, cls, folder in (("WBP_TitleScreen", unreal.HitmenTitleScreenWidget, folder_menu), ("WBP_Lobby", unreal.HitmenLobbyWidget, folder_menu),
                              ("WBP_Options", unreal.HitmenOptionsWidget, folder_menu), ("WBP_PauseMenu", unreal.HitmenPauseMenuWidget, folder_menu),
                              ("WBP_Results", unreal.HitmenResultsWidget, folder_menu), ("WBP_HUD", unreal.HitmenHUDWidget, folder_hud),
                              ("WBP_EmoteWheel", unreal.HitmenEmoteWheelWidget, folder_hud), ("WBP_Spectator", unreal.HitmenSpectatorWidget, folder_hud),
                              ("WBP_AlertIndicator", unreal.HitmenAlertIndicatorWidget, folder_hud)):
        bp = make_widget(name, folder, cls)
        if bp:
            unreal.BlueprintEditorLibrary.compile_blueprint(bp)
            save(bp)
        w[name] = bp
    return w


def build_framework(actions, imc, spectator_imc, abp, anim_set, widgets, mats, weapons):
    core = path("Core")
    pc = make_blueprint("BP_PlayerController", core, unreal.HitmenPlayerController)
    # Last-known-position silhouette: a translucent mannequin ghost in an idle pose.
    ghost_mi = create("MI_LastKnownGhost", path("Materials", "Instances"), unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    if ghost_mi:
        MEL.set_material_instance_parent(ghost_mi, mats["cone"])
        # Hitman-like: a faint white silhouette.
        MEL.set_material_instance_vector_parameter_value(ghost_mi, "Color", unreal.LinearColor(0.95, 0.97, 1.0, 0.15))
        save(ghost_mi)
    marker = make_blueprint("BP_LastKnownGhost", path("Characters", "Player"), unreal.SkeletalMeshActor)
    skel = component(cdo(marker), "skeletal_mesh_component")
    if skel:
        manny_ghost = load("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple")
        set_props(skel, skeletal_mesh_asset=manny_ghost, cast_shadow=False, mobility=unreal.ComponentMobility.MOVABLE,
                  animation_mode=unreal.AnimationMode.ANIMATION_SINGLE_NODE)
        skel.set_collision_profile_name("NoCollision")
        idle = load("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle")
        if idle:
            data = unreal.SingleAnimationPlayData()
            set_props(data, anim_to_play=idle, saved_looping=True, saved_playing=False)
            set_props(skel, animation_data=data)
        if ghost_mi and manny_ghost:
            set_props(skel, override_materials=[ghost_mi] * max(1, len(manny_ghost.get_editor_property("materials"))))
    save(marker)

    # The agent standing in the front-end scene (title backdrop, "Your agent" screen).
    preview = make_blueprint("BP_AgentPreview", path("Characters", "Player"), unreal.HitmenAgentPreview)
    preview_body = component(cdo(preview), "body")
    if preview_body:
        set_props(preview_body, skeletal_mesh_asset=load("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple"))
    set_props(cdo(preview), idle_animation=load("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle"))
    save(preview)

    set_props(cdo(pc), gameplay_mapping_contexts=[imc], spectator_mapping_context=spectator_imc,
              move_action=actions["IA_Move"], look_action=actions["IA_Look"], jump_action=actions["IA_Jump"],
              crouch_action=actions["IA_Crouch"], sprint_action=actions["IA_Sprint"], fire_action=actions["IA_Fire"],
              aim_action=actions["IA_Aim"], interact_action=actions["IA_Interact"], move_ability_action=actions["IA_MoveAbility"],
              manipulation_ability_action=actions["IA_ManipulationAbility"], switch_slot_action=actions["IA_SwitchSlot"],
              sightroom_action=actions["IA_Sightroom"], emote_wheel_action=actions["IA_EmoteWheel"], pause_action=actions["IA_Pause"],
              spectator_mode_action=actions["IA_SpectatorMode"], spectator_up_action=actions["IA_SpectatorUp"],
              spectator_down_action=actions["IA_SpectatorDown"], spectator_fast_action=actions["IA_SpectatorFast"],
              confirm_action=actions["IA_Confirm"], last_known_position_marker_class=gen_class(marker),
              **watcher_actions(actions))
    save(pc)

    manny = load("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple")
    quinn = load("/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple")
    fp_abp = build_first_person_abp(manny)

    player = make_blueprint("BP_PlayerCharacter", path("Characters", "Player"), unreal.HitmenPlayerCharacter)
    pcdo = cdo(player)
    body = component(pcdo, "mesh")
    if body:
        set_props(body, skeletal_mesh_asset=manny, anim_class=gen_class(abp))
    fp = component(pcdo, "first_person_mesh")
    if fp:
        set_props(fp, skeletal_mesh_asset=manny, anim_class=gen_class(fp_abp) if fp_abp else gen_class(abp))
    set_props(pcdo, anim_set=anim_set)
    set_footstep_sounds(pcdo)
    set_traversal_fx(pcdo, load(TRAVERSAL_DUST))
    interaction = component(pcdo, "interaction_component")
    if interaction:
        set_props(interaction, focus_overlay_material=mats["focus"])
    abilities_comp = component(pcdo, "ability_component")
    if abilities_comp:
        set_props(abilities_comp, hint_overlay_material=mats["remote"])
    sight = component(pcdo, "sightroom_component")
    if sight:
        set_props(sight, post_process_material=mats["pp"])
    status = component(pcdo, "status_effect_component")
    if status:
        set_props(status, pill_post_process_material=mats["pp_pill"], blind_post_process_material=mats["pp_blind"])
    save(player)

    ai = make_blueprint("BP_AIController", path("AI"), unreal.HitmenAIController)
    bt = load(path("AI", "BehaviorTrees", "BT_NPC"))
    if bt:
        set_props(cdo(ai), behavior_tree=bt)
    save(ai)
    # A charmed player is possessed by the same behavior-tree controller as the NPCs.
    set_props(cdo(player), charmed_controller_class=gen_class(ai))
    save(player)

    npc = make_blueprint("BP_NPC_Guard", path("Characters", "NPC"), unreal.HitmenNPC)
    ncdo = cdo(npc)
    nbody = component(ncdo, "mesh")
    if nbody:
        set_props(nbody, skeletal_mesh_asset=quinn, anim_class=gen_class(abp))
    keycard_bp = load(path("World", "Interactables", "Keycard", "BP_KeycardPickup"))
    set_props(ncdo, anim_set=anim_set, ai_controller_class=gen_class(ai), default_weapon=weapons["Pistol"],
              keycard_pickup_class=gen_class(keycard_bp) if keycard_bp else None)
    set_mesh(component(ncdo, "aim_laser"), SHAPES["cylinder"], None, mats["laser"])
    set_props(ncdo, glint_material=build_glint_material())
    set_mesh(component(ncdo, "keycard_mesh"), SHAPES["cube"], None, mats["mi"]["MI_Blue"])
    alert = component(ncdo, "alert_widget")
    if alert and widgets.get("WBP_AlertIndicator"):
        set_props(alert, widget_class=gen_class(widgets["WBP_AlertIndicator"]))
    save(npc)
    sniper = make_blueprint("BP_NPC_Sniper", path("Characters", "NPC"), gen_class(npc))
    set_props(cdo(sniper), is_sniper=True, default_weapon=weapons["Sniper"])
    save(sniper)
    vip = make_blueprint("BP_NPC_VIPCandidate", path("Characters", "NPC"), gen_class(npc))
    set_props(cdo(vip), vip_candidate=True, default_weapon=None)
    vbody = component(cdo(vip), "mesh")
    if vbody:
        set_props(vbody, skeletal_mesh_asset=manny)
    save(vip)
    build_guard_loadouts()
    # Civilians do not exist in Hitmen: every NPC is a guard (patrol, stationary, sentry, sniper) or a VIP candidate.
    civilian_path = path("Characters", "NPC", "BP_NPC_Civilian")
    if EAL.does_asset_exist(civilian_path):
        EAL.delete_asset(civilian_path)

    huds = {}
    hud_folder = path("UI", "HUD")
    for name, props in (("BP_HUD_Menu", dict(primary_widget_class=gen_class(widgets["WBP_TitleScreen"]), primary_is_menu=True, options_class=gen_class(widgets["WBP_Options"]))),
                        ("BP_HUD_Lobby", dict(primary_widget_class=gen_class(widgets["WBP_TitleScreen"]), primary_is_menu=True, options_class=gen_class(widgets["WBP_Options"]))),
                        ("BP_HUD_Match", dict(primary_widget_class=gen_class(widgets["WBP_HUD"]), pause_menu_class=gen_class(widgets["WBP_PauseMenu"]),
                                              options_class=gen_class(widgets["WBP_Options"]), emote_wheel_class=gen_class(widgets["WBP_EmoteWheel"]),
                                              spectator_class=gen_class(widgets["WBP_Spectator"]), results_class=gen_class(widgets["WBP_Results"])))):
        bp = make_blueprint(name, hud_folder, unreal.HitmenHUD)
        set_props(cdo(bp), **props)
        save(bp)
        huds[name] = bp

    game_state = make_blueprint("BP_GameState", core, unreal.HitmenGameState)
    save(game_state)
    player_state = make_blueprint("BP_PlayerState", core, unreal.HitmenPlayerState)
    save(player_state)
    spectator_pawn = make_blueprint("BP_SpectatorPawn", core, unreal.HitmenSpectatorPawn)
    set_spectator_pawn(spectator_pawn)
    save(spectator_pawn)
    build_game_instance(core)

    modes = {}
    for name, cls, hud, pawn in (("BP_GM_Menu", unreal.HitmenMenuGameMode, "BP_HUD_Menu", None), ("BP_GM_Lobby", unreal.HitmenLobbyGameMode, "BP_HUD_Lobby", None),
                                 ("BP_GM_Match", unreal.HitmenMatchGameMode, "BP_HUD_Match", player), ("BP_GM_Gym", unreal.HitmenGymGameMode, "BP_HUD_Match", player)):
        bp = make_blueprint(name, core, cls)
        props = dict(hud_class=gen_class(huds[hud]), player_controller_class=gen_class(pc),
                     game_state_class=gen_class(game_state), player_state_class=gen_class(player_state),
                     spectator_class=gen_class(spectator_pawn))
        if pawn:
            props["default_pawn_class"] = gen_class(pawn)
        set_props(cdo(bp), **props)
        save(bp)
        modes[name] = bp
    log("framework: game modes", len(modes))
    return modes, {"player": player, "npc": npc, "sniper": sniper, "vip": vip}


def build_first_person_abp(manny):
    """ABP_FirstPersonArms: hold pose (weapon in hand) -> DefaultSlot (fire, equip, punch) -> output."""
    abp_path = path("Characters", "Player", "Anims", "ABP_FirstPersonArms")
    abp = load(abp_path)
    if not abp:
        factory = unreal.AnimBlueprintFactory()
        factory.set_editor_property("target_skeleton", manny.get_editor_property("skeleton"))
        factory.set_editor_property("parent_class", unreal.HitmenFirstPersonAnimInstance)
        abp = create("ABP_FirstPersonArms", path("Characters", "Player", "Anims"), unreal.AnimBlueprint, factory)
    if not abp:
        return None
    preview = load(ANIMS + "/Pistol/MF_Pistol_Idle_ADS")
    unreal.HitmenAnimGraphTools.build_pose_slot_graph(abp, preview, "HoldPose", True)
    # Procedural layer: hands on ledges, guard and jabs, closed fists.
    unreal.HitmenAnimGraphTools.add_body_ik_node(abp, load(ANIMS + "/Unarmed/Attack/MM_Attack_01"), 0.3, True)
    try:
        unreal.get_default_object(abp.generated_class()).set_editor_property("default_hold_pose", preview)
    except Exception as error:
        log("WARN fp default pose:", error)
    save(abp)
    return abp


def build_game_instance(core):
    """BP_GameInstance with the Options volume mix (engine Master / Music / SFX / Voice classes)."""
    mix = create("SCM_Volume", path("Audio", "Mixes"), unreal.SoundMix, unreal.SoundMixFactory())
    save(mix)
    for sub_folder in ("SFX", "Ambience", "Music"):
        ensure_folder(path("Audio", sub_folder))
    gi = make_blueprint("BP_GameInstance", core, unreal.HitmenGameInstance)
    set_props(cdo(gi), volume_sound_mix=mix,
              master_sound_class=load("/Engine/EngineSounds/Master"), music_sound_class=load("/Engine/EngineSounds/Music"),
              sfx_sound_class=load("/Engine/EngineSounds/SFX"), voice_sound_class=load("/Engine/EngineSounds/Voice"))
    save(gi)
    return gi


# ---------------------------------------------------------------------------------------------
# World fixtures (placeholder engine shapes)
# ---------------------------------------------------------------------------------------------

# Keycard doors: id -> colour (1 blue, 2 red, 3 yellow), the keycard pickups take the same colour.
KEYCARD_COLORS = {1: "MI_Blue", 2: "MI_Red", 3: "MI_Yellow"}
# The weapon chest's random pool.
CHEST_WEAPONS = ("SMG", "AssaultRifle", "Shotgun", "Sniper")


def build_ld_fixtures(mi):
    """0.9.0 fixtures: the light switch, the weapon chest, keycard doors 2 and 3 (and their pickups)."""
    W = path("World", "Interactables")
    made = {}
    switch = make_blueprint("BP_LightSwitch", W + "/Power", unreal.HitmenLightSwitch)
    d = cdo(switch)
    set_mesh(component(d, "mesh"), SHAPES["cube"], (0.1, 0.03, 0.15), mi["MI_White"], (0, 0, 130))
    set_mesh(component(d, "lever"), SHAPES["cube"], (0.025, 0.05, 0.06), mi["MI_Dark"], (0, -2, 130))
    save(switch)
    made["BP_LightSwitch"] = switch
    base = load(W + "/Container/BP_Container_Random")
    if base:
        chest = make_blueprint("BP_WeaponChest", W + "/Container", gen_class(base))
        pool = []
        for name in CHEST_WEAPONS:
            data = load(path("Data", "Weapons") + "/DA_Weapon_" + name)
            if data:
                entry = unreal.HitmenContainerEntry()
                entry.set_editor_property("weapon", data)
                pool.append(entry)
        set_props(cdo(chest), width=120.0, depth=70.0, height=75.0, display_name=unreal.Text("Weapon chest"), random_pool=pool)
        mesh = component(cdo(chest), "mesh")
        if mesh:
            mesh.set_material(0, mi["MI_Dark"])
        unreal.BlueprintEditorLibrary.compile_blueprint(chest)
        save(chest)
        made["BP_WeaponChest"] = chest
    for card in (2, 3):
        door = make_blueprint("BP_Door_Keycard%d" % card, W + "/Door", unreal.HitmenDoor)
        set_mesh(component(cdo(door), "mesh"), SHAPES["cube"], (1.1, 0.1, 2.3), mi[KEYCARD_COLORS[card]], (55, 0, 115))
        set_props(cdo(door), required_keycard=card)
        save(door)
        made[door.get_name()] = door
    return made


def build_world(mats, weapons):
    mi = mats["mi"]
    W = path("World", "Interactables")
    S = path("World", "Spawning")
    V = path("World", "Vehicles")
    bps = {}

    def fixture(name, cls, folder, meshes=None, props=None):
        bp = make_blueprint(name, folder, cls)
        d = cdo(bp)
        for comp_name, (shape, scale, material, location) in (meshes or {}).items():
            set_mesh(component(d, comp_name), SHAPES[shape], scale, material, location)
        if props:
            set_props(d, **props)
        save(bp)
        bps[name] = bp
        return bp

    # Doors fill the 110 x 230 openings the level builder cuts.
    fixture("BP_Door", unreal.HitmenDoor, W + "/Door", {"mesh": ("cube", (1.1, 0.1, 2.3), mi["MI_Wood"], (55, 0, 115))})
    fixture("BP_Door_Keycard1", unreal.HitmenDoor, W + "/Door", {"mesh": ("cube", (1.1, 0.1, 2.3), mi["MI_Blue"], (55, 0, 115))}, {"required_keycard": 1})
    window = fixture("BP_Window", unreal.HitmenWindow, W + "/Window", {"mesh": ("cube", (1, 1, 1), mi["MI_White"], None)})
    for leaf in ("left_shutter", "right_shutter"):
        set_mesh(component(cdo(window), leaf), SHAPES["cube"], None, mi["MI_Glass"])
    save(window)
    fixture("BP_VentHatch", unreal.HitmenVentHatch, W + "/Vent", {"mesh": ("cube", (1.2, 0.05, 1.2), mi["MI_Metal"], (0, 0, 60))})
    fixture("BP_KeycardPickup", unreal.HitmenKeycardPickup, W + "/Keycard", {"mesh": ("cube", (0.15, 0.1, 0.02), mi["MI_Blue"], (0, 0, 10))})
    fixture("BP_Ladder", unreal.HitmenLadder, W + "/Ladder", {"mesh": ("cube", (0.1, 0.6, 4.0), mi["MI_Metal"], (5, 0, 200))})
    fixture("BP_Gutter", unreal.HitmenLadder, W + "/Ladder", {"mesh": ("cylinder", (0.12, 0.12, 4.0), mi["MI_Metal"], (5, 0, 200))})
    fixture("BP_Zipline", unreal.HitmenZipline, W + "/Zipline", {"mesh": ("cylinder", (0.05, 0.05, 1.0), mi["MI_Dark"], None)})
    fixture("BP_JumpPad", unreal.HitmenJumpPad, W + "/JumpPad", {"mesh": ("cylinder", (1.6, 1.6, 0.1), mi["MI_Yellow"], (0, 0, 5))})
    fixture("BP_Teleporter", unreal.HitmenTeleporter, W + "/Teleporter", {"mesh": ("cylinder", (1.4, 1.4, 0.05), mi["MI_Blue"], (0, 0, 2))})
    fixture("BP_Locker", unreal.HitmenLocker, W + "/Locker", {"mesh": ("cube", (1, 1, 1), mi["MI_Metal"], None)})
    fixture("BP_Container", unreal.HitmenContainer, W + "/Container", {"mesh": ("cube", (1, 1, 1), mi["MI_Wood"], None)},
            {"contents_mode": unreal.HitmenContainerContents.FIXED})
    fixture("BP_Container_Random", unreal.HitmenContainer, W + "/Container", {"mesh": ("cube", (1, 1, 1), mi["MI_Wood"], None)},
            {"contents_mode": unreal.HitmenContainerContents.RANDOM})
    build_body_container(W, mi)
    fixture("BP_TallGrass", unreal.HitmenTallGrass, W + "/Grass", {"mesh": ("cube", (6.0, 6.0, 1.1), mi["MI_Grass"], (0, 0, -5))})
    build_distractions(W + "/Distraction")
    fixture("BP_SecurityCamera", unreal.HitmenSecurityCamera, W + "/Security",
            {"body": ("cube", (0.4, 0.2, 0.2), mi["MI_White"], None), "view_cone": ("cone", (1, 1, 1), mats["cone"], None)})
    decal_comp = component(cdo(bps["BP_SecurityCamera"]), "floor_decal")
    if decal_comp:
        decal_comp.set_decal_material(mats["camera_ring"])
    save(bps["BP_SecurityCamera"])
    fixture("BP_SecurityMonitor", unreal.HitmenSecurityMonitor, W + "/Security", {"screen": ("cube", (0.8, 0.05, 0.5), mats["screen"], None)},
            {"no_signal_material": mats["no_signal"]})
    console = fixture("BP_ControlConsole", unreal.HitmenControlConsole, W + "/Security", {"mesh": ("cube", (0.7, 1.4, 0.9), mi["MI_Dark"], (0, 0, 45))},
                      {"no_signal_material": mats["no_signal"]})
    set_mesh(component(cdo(console), "screen"), SHAPES["cube"], None, mats["screen"])
    save(console)
    turret = fixture("BP_Turret", unreal.HitmenTurret, W + "/Security",
                     {"base": ("cylinder", (0.5, 0.5, 1.0), mi["MI_Metal"], (0, 0, 50)), "head": ("cube", (0.6, 0.45, 0.35), mi["MI_Dark"], (0, 0, 110))},
                     {"muzzle_fx": None, "impact_fx": None,
                      "fire_sound": load(SFX + "SFX_GunShot_Cue")})
    tcdo = cdo(turret)
    set_mesh(component(tcdo, "barrel"), SHAPES["cylinder"], None, mi["MI_Metal"])
    set_mesh(component(tcdo, "laser"), SHAPES["cylinder"], None, mats["laser"])
    save(turret)
    fixture("BP_HackPanel", unreal.HitmenHackPanel, W + "/Security", {"mesh": ("cube", (0.5, 0.1, 0.6), mi["MI_Yellow"], (0, 0, 130))})
    fixture("BP_CircuitBreaker", unreal.HitmenCircuitBreaker, W + "/Power", {"mesh": ("cube", (0.6, 0.2, 0.9), mi["MI_Metal"], (0, 0, 130))})
    fixture("BP_LightFixture", unreal.HitmenLightFixture, W + "/Power", {"mesh": ("sphere", (0.3, 0.3, 0.3), mi["MI_White"], None)})
    bps.update(build_ld_fixtures(mi))
    fixture("BP_BlackoutVolume", unreal.HitmenBlackoutVolume, W + "/Power")
    fixture("BP_RoomVolume", unreal.HitmenRoomVolume, W + "/Vent")
    fixture("BP_PoisonableDrink", unreal.HitmenPoisonableDrink, W + "/Drink", {"mesh": ("cylinder", (0.08, 0.08, 0.15), mi["MI_Glass"], (0, 0, 8))})
    fixture("BP_ExplosiveBarrel", unreal.HitmenExplosiveBarrel, W + "/Barrel", {"mesh": ("cylinder", (0.6, 0.6, 1.0), mi["MI_Red"], (0, 0, 50))},
            {"explosion_effect": load("/Game/Vefects/Anime_Stylized_VFX/VFX/Particles/NS_Explosion_Fire_Ground"), "explosion_effect_scale": 1.6})
    fixture("BP_BreakableWall", unreal.HitmenBreakableWall, W + "/Breakable", {"mesh": ("cube", (3.0, 0.3, 3.0), mi["MI_Stone"], (0, 0, 150))})
    # Chandelier: the actor sits at the ceiling hook; the chandelier hangs RopeLength under it on a rope stretched to it.
    # Sounds and effects: hitmen_patch_0120.py step "chandelier" (synthesized placeholders, swap them on the BP).
    fixture("BP_Chandelier", unreal.HitmenChandelier, W + "/Chandelier",
            {"mesh": ("cylinder", (1.5, 1.5, 0.3), mi["MI_Gold"], (0, 0, -15)), "rope": ("cylinder", (0.03, 0.03, 1.0), mi["MI_Dark"], None)})
    mounted = fixture("BP_MountedGun", unreal.HitmenMountedGun, V, {"mesh": ("cylinder", (0.12, 0.12, 1.4), mi["MI_Dark"], (70, 0, 0)),
                                                          "tripod": ("cone", (0.9, 0.9, 0.85), mi["MI_Metal"], (0, 0, -35)),
                                                          "shield": ("cube", MOUNTED_GUN_SHIELD[1], mi["MI_Metal"], MOUNTED_GUN_SHIELD[0])})
    # The barrel cylinder is modelled along Z: pitch it onto the gun's forward axis.
    mounted_mesh = component(cdo(mounted), "mesh")
    if mounted_mesh:
        mounted_mesh.set_editor_property("relative_rotation", unreal.Rotator(pitch=-90.0, yaw=0.0, roll=0.0))
    set_props(cdo(mounted), impact_fx=load(TOON + "NS_Gunshot_Hit"))
    save(mounted)
    tank = fixture("BP_Tank", unreal.HitmenTank, V, {"mesh": ("cube", (6.0, 3.6, 1.6), mi["MI_Green"], None), "turret": ("cube", (2.6, 2.0, 0.8), mi["MI_Green"], None),
                                                    "barrel": ("cylinder", (0.32, 0.32, 3.4), mi["MI_Dark"], None)},
                   {"shell_class": gen_class(load(path("Weapons", "Projectiles", "BP_Projectile_TankShell"))), "shell_speed": 20000.0})
    fixture("BP_RetrievalPoint", unreal.HitmenRetrievalPoint, S, {"mesh": ("cylinder", (4.0, 4.0, 0.1), mi["MI_Yellow"], (0, 0, 5))})
    build_retrieval_variants(S, mi)
    fixture("BP_LootSpawn_Weapon", unreal.HitmenLootSpawnPoint, S, None, {"category": unreal.HitmenLootCategory.WEAPON})
    fixture("BP_LootSpawn_Item", unreal.HitmenLootSpawnPoint, S, None, {"category": unreal.HitmenLootCategory.ANY_ITEM})
    fixture("BP_TeamStart", unreal.HitmenTeamStart, S)
    fixture("BP_PatrolRoute", unreal.HitmenPatrolRoute, path("AI"))
    fixture("BP_GuardGroup", unreal.HitmenGuardGroup, path("AI"))
    log("world fixtures:", len(bps))
    return bps


def run():
    actions, imc, spectator_imc = build_input()
    physical = build_physical_materials()
    mats = build_materials(physical)
    abp, anim_set = build_animation()
    weapons, projectiles = build_weapons(mats)
    move, manip = build_abilities(projectiles, mats)
    cosmetics = build_cosmetics(mats)
    rules = build_rules()
    build_sound_set()
    build_barks()
    build_fonts()
    catalog = build_catalog(weapons, move, manip, cosmetics)
    maps = build_maps()
    if not EAL.does_asset_exist(path("AI", "BehaviorTrees", "BT_NPC")):
        unreal.HitmenEditorTools.build_npc_behavior_trees(path("AI", "BehaviorTrees"))
        EAL.save_directory(path("AI", "BehaviorTrees"), only_if_is_dirty=False)
    widgets = build_widgets()
    modes, characters = build_framework(actions, imc, spectator_imc, abp, anim_set, widgets, mats, weapons)
    world = build_world(mats, weapons)
    build_map_markers()
    return {"weapons": weapons, "move": move, "manip": manip, "modes": modes, "characters": characters, "world": world,
            "rules": rules, "catalog": catalog, "maps": maps, "mats": mats}
