# Hitmen — Conventions

## Asset prefixes
| Prefix | Asset | Prefix | Asset |
|---|---|---|---|
| `BP_` | Blueprint class | `WBP_` | Widget Blueprint |
| `ABP_` | Animation Blueprint | `BPI_` | Blueprint interface |
| `BFL_` | Blueprint function library | `BPML_` | Blueprint macro library |
| `IA_` | Input action | `IMC_` | Input mapping context |
| `BT_` | Behavior tree | `BB_` | Blackboard |
| `BTT_` | BT task (BP) | `BTS_` | BT service (BP) |
| `BTD_` | BT decorator (BP) | `EQS_` | Env query |
| `DA_` | Data asset | `DT_` | Data table |
| `E_` | Enum (BP) | `F_` | Struct (BP) |
| `CV_` | Curve | `M_` | Material |
| `MI_` | Material instance | `MF_` | Material function |
| `PP_` | Post-process material | `T_` | Texture |
| `RT_` | Render target | `SM_` | Static mesh |
| `SK_` | Skeletal mesh | `SKEL_` | Skeleton |
| `PHYS_` | Physics asset | `AM_` | Anim montage |
| `AS_` | Anim sequence | `BS_` | Blend space |
| `AO_` | Aim offset | `AN_` | Anim notify |
| `NS_` | Niagara system | `NE_` | Niagara emitter |
| `SW_` | Sound wave | `SC_` | Sound cue / MetaSound source |
| `SA_` | Sound attenuation | `SCL_` | Sound class |
| `PM_` | Physical material | `L_` | Level |
| `FNT_` | Font | `FF_` | Font face |
| `CR_` | Control rig | `SCM_` | Sound control bus mix |
| `PCG_` | PCG graph | | |

C++ classes use the `Hitmen` prefix after the Unreal letter: `AHitmenWeaponBase`,
`UHitmenAbility`, `FHitmenTeam`, `EHitmenAlertState`.

## Content folders
```
Content/Hitmen/
  Core/            BP_GM_*, BP_GameInstance, BP_GameState, BP_PlayerState, BP_PlayerController, BP_SpectatorPawn
  Characters/      Player/ (BP_PlayerCharacter, BP_LastKnownGhost, Anims/ABP_FirstPerson)  NPC/  Shared/Anims/
  Weapons/         Blueprints/ (family BPs)  Projectiles/  Pickups/   (weapon data: Data/Weapons/DA_Weapon_*)
  Abilities/       Move/<Name>/  Manipulation/<Name>/  Actors/  Pickups/
  World/           Interactables/<Type>/  Spawning/  Vehicles/
  AI/              BP_AIController, BP_PatrolRoute, BehaviorTrees/ (BT_* and BB_NPC, generated together)
  UI/              Menus/  Lobby/  HUD/   (WBP_* are value carriers over C++ default layouts)
  Input/           Actions/  Contexts/
  Maps/            L_FrontEnd, L_Gym, L_LDTest, L_Empty_01, L_Empty_02
  Materials/       Master/  Instances/ (MI_<Colour> props, MI_Grid_<Colour> checker LD)  PostProcess/ (PP_*)
  VFX/             <Category>/                       (created by the team with the first asset)
  Audio/           Mixes/ (SCM_Volume)  SFX/<Category>/  Music/  Ambience/
  Data/            Rules/  Maps/  Weapons/  Abilities/  AnimSets/  Cosmetics/  DA_Catalog
  Physics/         PM_ physical materials
```
The Content root holds only `Hitmen/` and source packs: engine templates (`Characters/` mannequins,
`LevelPrototyping/` checker materials, `Weapons/` template guns) and marketplace packs (`Vefects/`,
`Weapons_Free/`). Level geometry uses the checker materials (`MI_PrototypeGrid_*`, `MI_Grid_*`).

## C++ source folders
```
Source/Hitmen/
  Core/ Framework/ Online/ Characters/ Components/ Movement/ Inventory/ Weapons/
  Abilities/{Move,Manipulation}/ StatusEffects/ Interaction/ World/{Interactables,Spawning,Vehicles}/
  AI/{Tasks,Services,Decorators}/ UI/ Spectator/ Debug/
```

## Blueprint graphs
- Split event graphs into named graphs: **Init**, **Gameplay**, **Juice**, **UI**, **Debug**.
- Bind delegates with **Create Event** (pick the function by name) instead of dragging a red
  event wire across the graph.
- Collapse repeated logic into functions or macros; keep graphs formatted with
  Blueprint Assistant (`F` on a selection).
- `UHitmenBlueprintGraphTools::LayOutConventionGraphs` (editor Python / MCP) adds an **Init**
  graph (BeginPlay, green box) and a **Juice** graph with one stub per `Juice_On…` hook of the
  native parents (purple box) to a Blueprint; Blueprint children of Blueprints inherit their
  parent's graphs instead. Hooks declared on components (inventory, melee, carry…) are overridden
  in a Blueprint subclass of the component.
- `UHitmenBlueprintGraphTools::OrganizeBlueprint` does it for a whole Blueprint: the convention graphs, a comment box
  sized to every event chain that has none (coloured by kind: Juice_On... purple, BeginPlay / Construct green, input
  red, replicated events and OnRep_ cyan, widgets orange, Debug grey, the rest blue), a grey "NOT WIRED" box around
  leftovers, off-code colours snapped to the code. `Tools/Editor/hitmen_check_blueprints.py` audits every Blueprint
  (`AuditBlueprint`: prefix, Event Tick in use, game mode casts, nodes outside boxes, colours off the code, binds
  outside Init, widgets reaching gameplay actors, a missing Juice graph) and must end with `problems 0`; with
  `ORGANIZE = True` it organizes and saves each one first. Blueprint Assist (`F`) then formats inside the boxes.
- Group every block with a comment box using the project colour code:

| Block | Colour | RGB |
|---|---|---|
| Init / BeginPlay / binding | Green | (0.15, 0.55, 0.20) |
| Input / incoming events | Red | (0.70, 0.15, 0.15) |
| Gameplay logic | Blue | (0.15, 0.35, 0.75) |
| UI | Orange | (0.85, 0.45, 0.10) |
| **Juice** (VFX, SFX, camera shake, feedback) | Purple | (0.55, 0.20, 0.70) |
| Networking / replication | Cyan | (0.10, 0.60, 0.65) |
| Debug | Grey | (0.35, 0.35, 0.35) |

## Juice hooks
Every C++ gameplay class exposes `BlueprintImplementableEvent`s named `Juice_On<Event>`
(e.g. `Juice_OnFired`, `Juice_OnHit`, `Juice_OnAlertChanged`). They are cosmetic only: never
put gameplay logic in them. They run on every machine that sees the event.

**How a hook reaches every machine** (the server decides, every machine shows):
1. **Replicated state + OnRep** for anything that lasts or a late joiner must see (a weapon equipped, a camera
   broken, a Goobyr clinging or gone): the server sets the property and calls the OnRep itself (the host is a
   player too); the OnRep plays the juice.
2. **NetMulticast** for a moment (a shot, an impact, an alarm, a pickpocket, an ammo pickup): `Unreliable` for pure
   feedback, `Reliable` when it must not be lost (a takedown, a hack). Name `Multicast_<Event>`; it calls
   `Juice_On<Event>`. Never `Destroy()` right after an unreliable multicast: set a state and a short life span.
3. **Predicted** actions (a dash, a punch, a jump pad) play at once on the owning client; the server's multicast
   (or OnRep, `COND_SkipOwner`) plays them for everyone else and skips the machine that already did.
4. **Never from a game mode alone**: it only exists on the server. Match juice is on the game state
   (`Juice_OnMatchPhaseChanged`, `Juice_OnCharacterKilled`, in `BP_GameState`).
5. **Local by design** (only the player concerned): aim, sightroom, hit confirmation, damage taken, ability failed,
   aim preview, the death camera, the outside view. Say so in the hook's comment.

| Hook | Path |
|---|---|
| Weapon fire / impacts | predicted on the shooter, unreliable multicast for the others |
| Equip / drop, minigun spin | `ApplyWeaponState` (OnRep), `bSpinning` (`COND_SkipOwner`) |
| Projectile impact / blast, black hole | reliable multicast |
| Takedown, takedown from above | reliable multicast |
| Ability activated / ended | `Multicast_AbilityActivated` / `Multicast_AbilityEnded` |
| Ammo pickup, pickpocket, body stowed, camera alarm | unreliable multicast |
| Turret hacked | reliable multicast |
| Jump pad | both overlaps locally, multicast for the others |
| Goobyr | replicated state and cling spot |
| Chandelier rope cut / crash | replicated cut time, the fall replayed on every machine (`Juice_OnRopeCut`, `Juice_OnCrashed`) |
| Match phase, kills | game state OnRep / multicast |

## C++ style
- Unreal coding standard; header comment `// Hitmen — <one-line purpose>`.
- `UPROPERTY(EditDefaultsOnly/EditAnywhere, BlueprintReadOnly, Category="Hitmen|<Area>")` for
  tunables; no magic numbers in .cpp.
- Gameplay code never includes a game mode header nor calls `GetAuthGameMode`: it broadcasts to (and asks)
  `UHitmenGameEventSubsystem`; game modes bind it in `BindGameEvents`. Only the framework (controller RPCs to the lobby,
  the session) talks to a game mode.
- Delegates: `DECLARE_DYNAMIC_MULTICAST_DELEGATE_*` named `FOnHitmen<Something>` and exposed as
  `BlueprintAssignable` properties named `On<Something>`.
- Server RPCs `Server_`, client RPCs `Client_`, multicasts `Multicast_`, rep notifies `OnRep_`.
