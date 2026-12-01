# Changelog

All notable changes to Hitmen. Format: [Keep a Changelog](https://keepachangelog.com/en/1.1.0/).
Versions before 0.1.0 belong to the Unity prototype (see git history before the Unreal port).

## [Unreleased]

### Fixed
- `BuildGame.bat` works on a fresh clone: with the editor closed, `package_builds.ps1` builds the `HitmenEditor`
  target before BuildCookRun (the cook runs the editor, and `-NoCompileEditor` skipped building it, so the cook failed
  on a missing `HitmenEditor.target`). With the editor open it packages with the editor's current binaries.

## [0.12.0] - 2026-11-18

### Added
- `UHitmenGameEventSubsystem`: gameplay broadcasts kills, VIP delivery and VIP carrier changes and asks for the damage
  policy and the rules; game modes bind them (`BindGameEvents`). No gameplay code calls a game mode any more. The
  rules are replicated on the game state (clients read the real ones).
- `AHitmenGameSession` (every game mode): players register with the online room, its size caps logins, the match phase
  is advertised in the room's settings.
- `UHitmenCosmeticPool`: tracers, smoke trails and light bursts are reused instead of spawned per shot.
- Blueprint conventions tooling: `OrganizeBlueprint`, `CommentEventChains`, `AuditBlueprint`, `GetBlockColor` (all 7
  colours) on `UHitmenBlueprintGraphTools`; `Tools/Editor/hitmen_check_blueprints.py` (all 128 Blueprints organized,
  `problems 0`).
- Chandeliers (`AHitmenChandelier`, `BP_Chandelier`): shoot the rope (or blast next to it) and it falls, killing whoever
  stands under it (credited to the shooter); the snap and the crash are heard (guards come to look), its light goes
  out, a Hazard on the maps. The fall replays from a replicated start time on every machine; late joiners find it
  down. Gym: a gantry in the AI pen with a guard under one of two; San Lazaro: six, over VIP spots and guard starts
  indoors (`place_chandeliers`). Synthesized snap and crash (`SW_RopeSnap`, `SW_ChandelierCrash`).
- Goobyr gun fires a Goobyr itself, one per shot (`AHitmenWeapon_Creature`, weapon data `CreatureClass`,
  `CreatureLaunchLift`; `BP_Weapon_Creature`). The critter (`AHitmenGoobyr`, was `AHitmenHamster`; `BP_Goobyr` in
  `Characters/Goobyr`) hops up ledges toward its prey, leaps on (`LeapRange`, `LeapArc`) and clings to a bone
  (`ClingBones`) biting; guards shake it off (`NPCShakeOffTime`, `ShakeOffSpeed`, `StunTime`), players tear it off with
  `F` ("Shake off"). Replicated state and cling spot; no Tick (timers). Juice hooks `Juice_OnLaunched`, `_OnLanded`,
  `_OnLeap`, `_OnLatched`, `_OnBite`, `_OnShakenOff`, `_OnVanished`.
- Cover: `AHitmenCoverBarrier` (`BP_CoverBarrier`, styles `DA_CoverStyle_Jersey`, `_Sandbags`, `_Crates`,
  `_MetalBarrier`, `_Planter`; `UHitmenCoverStyle`), 115 cm; `UHitmenCoverSubsystem` cover slots (barriers and any
  actor tagged `HitmenCover`, Project Settings -> Hitmen -> Cover); `UHitmenCoverComponent` on the player (in-cover mark
  under the crosshair, aiming pops you over it: `bAimPopsOverCover`); LD tab button "Cover 115"; a cover range in the
  gym (one barrier of each style, two guards on duty) and 18 barriers in San Lazaro (market, plain, gate court,
  estate, garden, cave hall and den).
- NPC vertical sight: `MaxSightElevationUp` (20°), `AlertedSightElevationUp` (45°), `MaxSightElevationDown` (60°),
  `UpwardFocalElevation`, `UpwardRateMultiplier`; applied to every sight cone test of an NPC
  (`AHitmenAIController::GetSightElevationLimits`).
- Takedown from above (`UHitmenMeleeComponent::FindAirTakedownTarget` / `TryAirTakedown`, `Server_AirTakedown`,
  `Multicast_PlayAirTakedown`, `Juice_OnAirTakedown`): falling onto an unaware NPC, or standing on a ledge over one,
  `F` drops you onto it (`bAirTakedowns`, `AirTakedownMaxHorizontal`, `AirTakedownLedgeReach`, `AirTakedownMinDrop`,
  `AirTakedownMaxDrop`, `AirTakedownDropSpeed`, `AirTakedownRecoverTime`, `AirTakedownLandingShake`); prompt
  "Takedown from above".
- Debug outside view: `F10`, the debug tools (VIEWS) and the console `HitmenOutsideView`, where cheats are allowed;
  a third-person camera behind you (`OutsideViewDistance`, `OutsideViewOffset`, `OutsideViewBlendTime` on the player),
  your body and your gun in its hand as the others see them, aim through the camera from the eye
  (`AHitmenPlayerCharacter::GetOutsideViewAim`); a row in the cheat panel.
- Systemic explosions: `UHitmenCombatLibrary::Explode` / `ExplodeWithDestruction` is the one explosion: damage,
  impulses, chained barrels, breakable walls, noise, and now destruction and craters (`FHitmenBlastDestruction`, from
  the explosion by default: `BlastDestructionRadiusShare`, `BlastCraterRadiusShare`, `BlastCraterDepthShare`,
  `MinCraterBlastDamage`). Tank shells, rockets, grenades, C4, barrels and a destroyed tank all go through it.
- Destruction: `UHitmenDestructibleComponent` (category Wall / Cover / Prop, per-piece toggle, blast strength,
  bullets, juice; instanced owners break piece by piece; replicated), `UHitmenDestructionSubsystem`,
  `AHitmenDestructibleProp` (`BP_DestructibleCrate`, `BP_DestructibleFence`); cover barriers are destructible and
  give up the slots of broken pieces. Switches in Project Settings -> Hitmen -> Destruction (`bDestroyWalls`,
  `bDestroyCover`, `bDestroyProps`, `bGroundCraters`).
- Craters: `AHitmenTerrainTile` (`BP_TerrainTile`, GeometryFramework dynamic mesh): San Lazaro's 25 heightfield tiles
  dig, a generated dirt mound in the gym's new destruction yard; replicated crater list on the game state
  (`MaxCraters`, `CraterMaxDepthRatio`).
- Tank: engine, tracks and turret loops, start-up, shut-down, reload clank and ricochet sounds (synthesized,
  `Tools/Audio/hitmen_synth_sfx.py`); a destroyed vehicle blows up like an explosive (`DestroyedExplosionRadius`,
  `DestroyedExplosionDamage`, `DestroyedExplosionFX`, `DestroyedExplosionSound`).
- Gym destruction yard behind the tank (dirt mound, a block wall, cover, crates, a fence).
- Map floors: `DA_Map` -> `Floors` (`FHitmenMapFloor`: name, mode above the ground / absolute / underground, cut
  height, depth, band, region, image) and `MapResolution`; `UHitmenContentTools::DetectMapFloors` (storeys from indoor
  floors, underground levels from passages the navmesh reaches) / `BakeMapFloors` / `GenerateMapForEditorLevel`, LD
  tab buttons **Detect floors + map** and **Generate map**; the minimap follows your floor, the pause map has floor
  tabs and PageUp / PageDown (`UHitmenMapFloorSubsystem`, `MapTerrainGridCell`, `MapUndergroundCover`,
  `MapOtherFloorOpacity`). San Lazaro bakes 7 floors (2 underground, ground, 4 up).
- San Lazaro: the way up the ridge to its vents (`build_ridge_route`: a 23 m service tower with a ladder and a railed
  catwalk onto the plateau).
- `Tools/Editor/hitmen_check_walls.py`: no wall top you can stand on within reach (`problems 0`).
- `Tools/Editor/hitmen_patch_0120.py` (steps goobyr, gym_armoury, cover, cover_gym, cover_ldtest, cover_rebuild, tank_sound, destruction,
  destruction_gym, terrain_ldtest, sanlazaro, gym_walls) and `Tools/Editor/hitmen_check_labels.py` (labels
  printed on top of each other; `problems 0`).

- Window vault through a low opening: a vault, climb-over or hang whose top has a lintel lower than a standing body
  crouches on the way through and stands up past it (`bCrouchThroughLowOpenings`, `LowOpeningClearance` on the
  movement component, `LowOpeningEyeMargin` on the player; `IsLowOpeningPass`). `HitmenTraverse` logs its plan.

- `BuildGame.bat` (double-click: both player builds, the Shipping zip for the release, the last 3 symbol folders),
  `Tools/Packaging/publish_release.ps1` (GitHub release of the Shipping build; older releases removed) and
  `GetLatestBuild.bat` (downloads the latest release; no Unreal, no login).

### Changed
- Ticks: the VIP tracker, the stone and the NPCs' server checks run on timers; the footstep fallback no longer ticks
  for the local player; watcher avatars tick only while shown or voicing; the spectator stops tracing its bounds while
  still; the vehicle HUD view rides on the HUD refresh; the circuit breaker never ticks.
- `EQ_HitmenSearch` is `EQS_HitmenSearch` (the EQS_ prefix); `CR_`, `SCM_`, `PCG_` in the prefix table.
- Builds are no longer committed (`Builds/` is ignored): the Shipping build is a GitHub release, the Development
  build stays local. The repository history no longer holds old builds nor the Unity-era binaries (Git LFS from
  29.8 GB to about 2 GB).
- Walls are 30 cm thick (estate, bell tower, start shelters, the gym's low wall): thinner than the 40 cm a top needs to
  stand on, so they are climbed over, never walked along (`THIN_WALL`); the hedge maze is 30 cm thick and 3.5 m high
  (out of reach of a jump and a grab: it stays a maze).
- Guards take cover at cover slots first (`UBTTask_HitmenFindCover`: `SlotSearchRadius`, `SlotPathTests`,
  `MaxPathDetour`; a claimed slot is never shared; out of range they advance to a slot nearer their target), also when
  hiding from an unseen shooter; the crouched test height is 108 cm.
- Crouch pose deeper (`CrouchPelvisDrop` 56, `CrouchSpineLean` 26): the crouched body, hit boxes included, stays
  under the 110 cm crouched capsule (it reached 131 cm).
- PCG cover line: 115 cm cover (was 110), new lines are tagged `HitmenCover`.
- Head bob: walking forward or back bobs the view up and down only; strafing sways it left / right (and rolls) only;
  a diagonal mixes both (the sway used to follow every step, so walking forward bobbed and swayed at once). The
  first-person arms follow the same split.
- Goobyr gun: 8 / 16 ammo, +4 per pickup, 120 rpm (one critter per shot instead of a canister of five).
- NPCs aim small targets (a Goobyr) at their middle, not 40 cm above.

### Removed
- `AHitmenProjectile_Goobyr` / `BP_Projectile_Goobyr` (the canister: it still played the grenade's fire blast).

### Fixed
- On a dedicated server, guards never went back to their calm walk when on edge ended, nor drew their gun for a threat
  investigation without a state change (their checks lived in a tick dedicated servers turn off): they run on a timer.
- The Blueprint layout tool left its comment boxes white and titled "Comment" (the editor's defaults were applied after
  ours): 141 boxes repaired.
- San Lazaro: the village kiosk's keycard door was too narrow to walk through on the navmesh (its shaft rim stuck out
  under the doorway); the rim's north block stops at the shaft.
- Terrain tiles converted from the heightfield no longer keep a generated mound (`AHitmenTerrainTile::RefreshTile`).
- Map bakes right after loading a level (the builders) missed the ground: its tile meshes were still compiling. The
  bake waits for them (`PrepareTerrain`).
- San Lazaro: the ridge over the cave (`CaveRoof`) is tagged `HitmenTerrain` like the rest of the ground (footsteps,
  the spectator's floor, the maps).
- Juice seen and heard on every machine: ability end (`Multicast_AbilityEnded`, `PlayEndedJuice`: jetpack, hook,
  multi-kill), ammo pickup, pickpocket (the sound too), body stowed, camera alarm (unreliable multicasts), turret
  hacked (reliable), minigun spin-up (`bSpinning`, skip owner), the dash's sound and streak for the others, the jump
  pad for the others; match juice moves to the game state (`Juice_OnMatchPhaseChanged`, `Juice_OnCharacterKilled`
  via `Multicast_CharacterKilled`) since the game mode only exists on the server. The rule is in Conventions.md.
- Vaulting through a window put the head and the view into the wall above the opening (a standing body was moved
  through it unswept); the body now goes through crouched, the view under the lintel.
- The Goobyr's puff only plays when it goes, on every machine (it played at spawn too, and the unreliable multicast
  sent right before `Destroy` could be lost on clients).
- Gym armoury: the Sword and the Goobyr gun shared one pedestal and their labels overlapped; the Sword has its own
  pedestal again.

## [0.11.0] - 2026-11-16

### Added
- Emotes: picking one on the wheel moves the view to a third-person orbit in front of you (`EmoteCamera*` on the
  player, the mouse turns it) while its animation loops (`bLoopEmotes`); `R` again, moving, jumping, firing, aiming,
  interacting, an ability or a hit ends it. The emote is replicated state (`ActiveEmote`, `OnEmoteChanged`,
  `Juice_OnEmoteEnded`); the wheel has its own mouse pointer and the view no longer turns while it is open.
- Zipline sounds: a clamp as the ride starts (`EHitmenSound::ZiplineEnter`) and one steady cable loop for the whole
  ride (`ZiplineLoop`, pitch following the speed), synthesized in `Tools/Audio/hitmen_synth_sfx.py`.
- Gunshots heard close by only: `UHitmenAISubsystem::ReportShot` (near misses within `NearMissRadius` 3 m always react;
  impacts and loud reports as before); three close shots within 20 s make an NPC panic (`PanicShotsHeard`,
  `ShotsHeardWindow`).
- Sounds are checked from a reachable spot (`UHitmenAlertComponent::ResolveSoundSpot`: off the wall, on the floor, on
  the navmesh, the end of a partial path): guards walk around walls and through mazes to what they heard.
- NPC hands and hips: `WeaponCarry` (Holstered / InHands), `HolsterSide`, `HolsterTransform`; weapon data
  `bCanHolster` (the pistol); weapon state `OnHip`. Holstered pistols are drawn for real threats and put back when calm;
  keycards ride on the other hip; `F` pickpockets the keycard or the holstered pistol (`EHitmenPickpocketItem`,
  `PickpocketReach`, `CrouchedPickpocketMaxDot`). Stationary guards keep their gun in their hands (level builder, patch).
- Security cameras: gradual meter (`DetectionTime` 3 s, `NearDetectionMultiplier`, `FarDetectionMultiplier`,
  `DetectionDecayRate`); the cone turns red as it fills.
- Cheats: `CheatAccess` on every game mode (Never / DevelopmentBuilds / Always; the gym is Always); `F9` / console
  `Revive` brings a dead player back where it died (`AHitmenMatchGameMode::DebugRevivePlayer`); the cheat panel also on
  the spectator screen while dead.
- Watchers: players can see them as ghosts (`WatcherGhostMesh`, `WatcherGhostAnimation`, `WatcherGhostMaterial`,
  `WatcherGhostColor`, with `bPlayersSeeWatchers`); voice rules (`bDeadCanTalkToLiving`, off: the living never hear the
  dead; `bWatcherProximityVoice`: a flying watcher's voice comes from where it flies); `VoiceAttenuation`
  (`SA_Hitmen_Voice`) for every proximity talker.
- `DefaultGuardWeapon` (Project Settings -> Hitmen -> AI): the weapon of a VIP candidate that becomes a guard without
  one of its own.
- `Tools/Editor/hitmen_patch_0110.py` (steps zipline, voice, holster, carry).

### Changed
- A fight against someone an NPC has not seen yet shows as a search on every HUD; red and UNDER FIRE only once it has
  seen you (`GetDisplayAlertState`, replicated `bTargetSighted`). Cameras never show as a fight (white meter, yellow
  after the alarm).
- Sixth sense: walking or running right behind an NPC is heard (sprinting x2); crouched or standing still never
  (`SixthSenseCrouchScale` 0, `SixthSenseSprintScale` 2).
- Pickpocketing: from behind, or beside the NPC when crouched, within 2.2 m of an NPC not looking at you.
- Keyboard layout read from the keyboard itself (the top-left letter key), not the Windows language; Options ->
  Controls -> Defaults places the keys for the keyboard again.
- Ability keys: an empty slot shows no key (HUD cards, agent screen rows); the agent screen and the debug tools show the
  picked ability's own key (Shift for the dash, Space for the jetpack).

### Fixed
- Watching: 1 / 2 / 3 work on AZERTY (the number row types & é " without Shift; the numpad works too) and for dead
  players (their keys no longer went to their body); with nobody alive to watch, free fly comes on by itself.
- No Unreal debug UI in game: the Gameplay Debugger key (the apostrophe, the AZERTY 4) is cleared, so Tab no longer
  opens its debug camera; the engine's debug camera (`;`), debug target keys and F9 screenshot are cleared too.
- VIP candidates that become guards are always armed (fallback weapon) and walk like guards.
- Pause menu debug tools: the toggle follows the game state when the menu opens (it could stay hidden on clients).
- `bThreatInvestigation` is set before the state change is broadcast (guard groups and the holster read it).
- Remote players coming back to life leave spectator mode (`Client_ExitSpectatorMode`).

## [0.10.0] - 2026-11-15

### Added
- Juice switches `bMantleHandsFX` and `bMantleLandFX` (off): no particles on climbs and vaults by default.
- Sound-set events MeleeHit, KnifeWhoosh, WallBreak, BodyBurn, HamsterSqueak, HamsterBite, Dash, BlinkArrive; a
  synthesized headshot cue (`Tools/Audio/hitmen_synth_sfx.py`, `Audio/SFX/Synth`).
- Punch juice: a whoosh on the swing; on a hit a puff (`PunchHitFX`), a thump, a view shake, a short field-of-view
  kick and a hit stop, predicted for the puncher. Knife (and any melee weapon): hits predicted on the attacker
  (`HitShake`, `HitFOVKick`, `HitStop` in the weapon data), slash whoosh, blood hit.
- AI: distance curve for the white fill (`SuspicionRateByDistance`: near instant point blank, 4 s at 20 m), sixth
  sense (`SixthSenseRadius` 250 cm), console `HitmenAI.Cones 1`.
- AI cover and panic: shot by an unseen shooter or seeing a colleague drop, an NPC takes cover from where it seemed
  to come from (`UnseenThreatCoverDuration` 6 s); two deaths within 30 s make it panic (`PanicDuration` 12 s); barks
  TakeCover / Panic; BB key `TakeCover`, `UBTTask_HitmenHoldCover`, `UBTTask_HitmenFindCover::bHideFromLastKnown`.
- AI loses a hunted pawn that teleports, blinks or swaps 6 m or more out of its sight (`LoseAggroTeleportDistance`,
  `UHitmenAISubsystem::NotifyTeleport`).
- Turrets break like cameras (`TurretHealth` 80, `BrokenFX`). Breakable walls: `BreakFX`, `BreakSound`, debris
  chunks (`DebrisCount`).
- `bCameraFeedWhenSeen` (Project Settings -> Hitmen -> HUD, off): the picture top left shows what a security camera
  sees while it sees you (`AHitmenEventCamera::ShowFrom`).
- NPC option `bGuest` (off): a neutral, unarmed guest that runs from danger. `CandidateGuardWeapon` for VIP
  candidates.
- HUD: rings above the crosshair for timed effects (invisibility, pill, armor); a small "F  Throw" hint bottom right
  while aiming; ability cards show the key that triggers them (Space for the jetpack, Shift for the dash; new key
  label Sprint).
- `bSpectatorsCanFreeFly` (Project Settings -> Hitmen -> Watchers, on): dead players and everyone at match end may
  free fly. Fly cheat: Shift flies faster (`CheatFlyFastMultiplier` x3, server-synced).
- QA: `HitmenEditorTools.take_pie_screenshot` (PIE picture with widgets, whatever window PIE plays in).
- Dash rebuilt Celeste-like and predicted (custom movement mode, saved-move flag): `DashSpeed` 3000 for
  `DashDuration` 0.12 s, no gravity, then `DashExitSpeed` 700; one air dash between landings (`bAirDash`); a view
  kick, a streak (`TrailFX`), a whoosh.
- Blink, Dishonored-like: a ground ring where you land (`MarkerFX`), release or left click to blink, right click / F
  / Esc cancel (Esc still pauses); ledge-up onto what you aim at (`LedgeUpMaxHeight` 350 cm, an arrow over the
  ring); `MaxGroundDrop`; generic aim confirm / cancel on the ability component; `ActivatedSound` on abilities.
- Goobyr gun (`DA_Weapon_Goobyr`, `BP_Projectile_Goobyr`, `AHitmenHamster` / `BP_Hamster`): five hamsters that bite
  the shooter's enemies; in the catalog, the loot and the gym armoury.
- Bow from basic shapes (`SM_Bow`), a 110 cm arrow (`SM_Arrow`); weapon data `HeadshotAssistRadius` (bow 15 cm).
- Lighter: fire on the body for the burn (`BurnFX`, attached to the ragdoll), ash after (`AshFX`), `BurnTime` 2 s, a
  burning sound.
- `SprintDirections` (ForwardOnly / ForwardAndSides / AllDirections, default AllDirections), `WindowVaultMaxHeight`
  135 cm, `ClimbSideJumpSpeed` / `ClimbSideJumpOut` / `ClimbSideJumpUp`.
- QA consoles `HitmenPress` / `HitmenRelease` (input actions and move input) and `HitmenTraverse`.
- Translation sheet: every text of the game comes from `Content/Hitmen/Localization/HitmenText.csv` (Excel, one
  column per language, English and French), read by `UHitmenTextSubsystem` through `HITMEN_TEXT`; Options ->
  Gameplay -> Language; consoles `HitmenText.Language` / `HitmenText.Reload`; `Tools/Localization` keeps the sheet
  in step with the code. Recipe in `docs/Pipelines.md`.
- Level design tool: structures at the gym metrics (`AHitmenLDBlock`, `AHitmenLDWall`, `AHitmenLDStairs`,
  `AHitmenLDBuilding`, `AHitmenLDVentDuct`) with real door / window / hatch / gutter / lamp actors and a bake to static
  meshes; PCG lines (`AHitmenLDPCGLine`) and three generated graphs (`PCG_Hitmen_CoverLine`, `PCG_Hitmen_Rocks`,
  `PCG_Hitmen_RoofDressing`; PCG plugin on); the "Hitmen LD" tab (Window menu, level toolbar) to place them and the
  builder pieces, rebuild the navmesh and run the reach / door checks (`UHitmenLDTools`). Recipe in `docs/Pipelines.md`.
- Ladders: `bAllowTopEntry` / `TopEntryReach` (a shaft ladder catches whoever steps or drops in from above).
- Keyboard layout: on a QWERTY keyboard (from the Windows layout) the AZERTY defaults move to the same places (W A S
  D, Q) unless rebound; `KeyboardLayoutOverride` in Project Settings -> Hitmen -> Input.

### Changed
- A gunshot (report and impact alike) draws guards to where the bullet landed: they turn to the impact, never to the
  shooter (`UHitmenAISubsystem::ReportNoiseHeardAt`).
- NPCs never walk backward: the body follows the controller, which faces the walking direction whenever the focus is
  more than `MaxStrafeAngle` (100°) off it; turning to a noise or staring now turns the body too; stale shooting /
  noise focus cleared; an unseen target is faced where it was last known.
- Snipers show their red star only while they aim at someone they see (`bGlintOnlyWhileAiming`), like the red line.
- Explosions: four responders, `ExplosionOcclusionMultiplier` 0.8, barrels heard 40 m away (`ExplosionNoiseRadius`).
- VIP candidates not picked become guards at match start (named Guard, armed); the VIP reads "Target".
- Security cameras: white cone, red while they see someone (`IdleColor`, `DetectingColor`, `AlertColor`), the sweep
  stops where they see someone (`bFreezeSweepWhileSeeing`); the floor ring is off.
- Event cameras top left are off by default (`bEventCameraOnTargetKill`, `bEventCameraOnDistraction`).
- Inventory bar: the held weapon is always the left card; switching makes the cards trade places (`SwapTime` 0.12
  s).
- Watcher keys line: only for spectators, views first (1 / 2 / 3, free fly listed), WASD on QWERTY.
- Agent screen: look counters read 0 / N for the base look; the arrows wait for the camera to arrive in the room,
  then fade in.
- Hiding spots holding a body: no "Look inside"; F only hides you (room) or stows the body you carry.
- Shotgun pellets 25 (12) and pellets on one target add up into one hit; bow 55 (90), a headshot kills.
- Ladders and gutters follow the camera by default (facing the ladder: forward up; facing away: forward down); the
  Options row keeps "Forward is up" (setting `bLadderForwardAlwaysUp`). Jumping off follows the move keys (left /
  right: a hop along the wall).
- Remote distraction only sets off distractions (`AllowedTargetClasses`, default the distraction class).
- Invisibility view fades in and out (`InvisibilityFadeInTime` / `InvisibilityFadeOutTime`).
- First-person punch: wind-up, a longer jab to the crosshair, the other fist tucks in. Knife and bow grips solved
  again (`hitmen_fp_solve.py`: `HOLD_TILT` raises the blade into view, `AUTHORED_FRAME` for the bow).





- San Lazaro: shaft rims 45 cm with a coping you step onto, ladders caught from above (the cave vents and tunnel
  shafts could not be entered); crawl hatches behind real ducts with an outer hatch; ravine rocks are flat-topped
  blocks on a parkour line at the gym metrics; turrets in sight on the gatehouse roof and before the control room.

### Fixed
- Radios and TVs fell silent after one play of their clip: the clip restarts as long as the distraction is on.
- Muzzle light: at the barrel as drawn (first person), and other players no longer see the host's flash at its
  first-person gun.
- Punches flagged headshots (red cross and sound without a kill). The Shift-tap dash with toggle sprint on.
- Prompt info line: one line under the key, clear of the hold ring; spectator info no longer drawn over living
  players' prompts.
- Sprint never worked backward or sideways (only within 60 degrees of forward).
- Vaulting from a window ledge back in through the window (the sill is 121 cm above the ledge, over the 120 cm
  vault).
- Transposition: bodies swapped under the floor or into walls; a living target could be left 20 m up when the swap
  failed.
- Arrows never scored headshots (they hit the capsule, not the head bone).
- Pill and blinding post-process defaults pointed at assets that do not exist (`PP_Pill`, `PP_Blind`).

## [0.9.0] - 2026-11-15

### Added
- Juice switches in Project Settings → Hitmen → Juice, every effect keeping its asset slot: `bLadderClimbFX`,
  `bLadderDescendFX` (new `LadderDescendFX` slot on characters: a puff going down a ladder or gutter), `bSlideFX`,
  `bSlideSound`, `bFootstepFX`.
- One surface table for footsteps and landings in `DA_SoundSet` (`Surfaces`, `DefaultSurface`; volume, pitch, puff,
  noise multiplier per surface) instead of a copy per character; a Tile surface (`SurfaceType6`, `PM_Tile`, the stone
  takes higher and softer). Recipe for a new surface in `docs/Pipelines.md`.
- Weapon data: `bHeadshotKills` per weapon (on), `FalloffStartRange` / `FalloffEndRange` (falloff used to start at half
  the range), `PelletSpread` / `AimPelletSpread` / `bFixedPelletPattern` (moved from the shotgun class),
  `CrouchSpreadMultiplier`, `MovingSpreadMultiplier` / `MovingSpreadSpeed`, `NPCEngageRange`. Arrows apply the bow's
  `HeadshotMultiplier`.
- The player's sniper shot leaves a white smoke trail that lingers 2.2 s (`TracerStyle` smoke values,
  `M_Hitmen_SmokeTrail`).
- Snipers show a red star glint at the scope at any distance (`ScopeGlint`, `M_Hitmen_Glint`).
- Hiding spots (`AHitmenHidingSpot`, the base of lockers and body containers): hide inside with a view arc
  (`ViewArcDegrees` 180, pitch limits), stow carried bodies in slots (`BodyCapacity`: locker 1, container 2), bodies stay
  visible inside and are never found, `bBlockHidingWhenBodyInside` (on; `F` then opens it to look inside).
- Body container: hide inside crouched, looking out through a slit in the front wall; rebuilt as a hollow bin.
- Info line under the prompt (`IHitmenInteractable::GetInteractionInfo`, `DisplayName` on fixtures): name and state of what
  you look at, also when it cannot be used (highlighted, no key).
- Carry variables on the carry component: `bCanSprintWhileCarrying` (off), `WalkSpeedPenaltyPercent` and
  `SprintSpeedPenaltyPercent` (0); they replace the match rules' `CarrySpeedMultiplier` (0.65).
- Mounted gun: an impact puff and tracers show where the bullets go (`ImpactFX`, `TracerChance`).
- `AHitmenVehiclePawn::ExitVehicle` (server; scripts and QA).
- VIP death for everyone: a toast ("TARGET ELIMINATED", `UHitmenMatchEventsWidget`), a sound
  (`EHitmenSound::TargetEliminated`) and an event camera top left filming the body (`AHitmenEventCamera`); the same camera
  shows you the guard who comes to look at your distraction. Variables in Project Settings → Hitmen → HUD.
- `PP_Markers` (always on): the dead VIP in yellow through walls, live while in your view, else a ghost at the newest
  known place (your last sighting or the last sonar ping; `UHitmenVIPTrackerComponent`, `AHitmenBodyGhost`); active
  retrieval points in gold once the VIP is dead (`bShowRetrievalPointsAfterVIPDeath`).
- Retrieval points: `F` extracts the carried VIP (`Extract the target`), a model from `ModelParts` with a
  `DepartureStyle`, a `CinematicCamera`; `BP_RetrievalPoint_Helicopter`, `_Car`, `_Crate` from basic shapes.
- End cinematic: everyone watches the extraction leave (letterbox, HUD hidden), then becomes a watcher.
- AI turns toward what it hears before walking over (`UBTTask_HitmenTurnToNoise`); a shot fired near a guard turns it
  toward the shooter.
- Body found: the finder searches around the body (`BodySearchDuration`), calms down, then carries it to the nearest
  body container / locker with room and stows it (`bNPCsDisposeBodies`, `MaxBodyDisposalDistance`, `BT_DisposeBody`);
  snipers and guards holding a post hand the job over; the VIP's body is never carried by a guard.
- The search runs on EQS: `EQ_HitmenSearch` with `UEnvQueryGenerator_HitmenSearchSpots`, `UEnvQueryTest_HitmenSearchFree`,
  `UEnvQueryTest_HitmenNearHidingSpot`, `UEnvQueryContext_HitmenSearchCenter` and engine trace / distance / path tests.
- Patrol groups: NPCs assigned to one patrol route (`AssignedNPCs`, or sharing `PatrolRoute`) walk it as one group
  (`bAssignedNPCsPatrolAsGroup`, `GroupFollowDistance`, `GroupFollowSpacing`, `GroupColumns`); the leader waits for
  followers (`LeaderWaitPace`, `LagDistance`); guard groups get `Columns`.
- Gym AI pen: one of each kind, labelled (static sentry, stationary rifleman with a radio, lone patroller, a group of 4
  on one route, keycard guard, sniper, VIP candidate); `hitmen_levels.gym_ai_pen`.
- Guards per weapon (`BP_NPC_Guard_SMG`, `_Rifle`, `_Shotgun`), `NPCEngageRange`, NPC `DisplayName` and an info line
  (name, weapon, keycard), `bPickpocketRequiresCrouch`; NPCs carry a body carry component.
- Security turret: `VisionArcDegrees` (180) and `RoundsPerMinute` (200, replaces `FireInterval`). Mounted gun:
  `YawArcDegrees` (180, 360 turns all the way; replaces `MaxYaw`) and `RoundsPerMinute` (660, replaces `FireInterval`).
- Map layers (Project Settings -> Hitmen -> Maps): NPCs, vision cones (fading fans) and interactables, separately for
  the minimap and the pause map (`bMinimapShowNPCs` on, everything else off; `bPauseMapShowTeammates` on). Marker kinds
  get a `Layer`; every interactable has a `MapMarker` component; new kinds `DA_MapMarker_HidingSpot`, `_Distraction`,
  `_Container`, `_Keycard`, `_Device`, `_Hazard` set on their Blueprints (`hitmen_patch_090` step `map_layers`).

### Changed
- `F` throws the held weapon only while aiming (`bThrowRequiresAim`), with a `[F] Throw` prompt.
- Minigun damage 16 (9) and tighter spread (2.2 / 1.4); per-weapon falloff ranges (shotgun 7 → 25 m down to x0.25).
- Mounted gun: the shield plate sits lower so the barrel shows; vehicle cameras use your field of view.
- Empty vehicles take no damage by default (`bEmptyVehicleTakesDamage`): the tank no longer starts damaged.
- The sniper's red aim line keeps about two pixels wide at any distance.
- Carrying a body: no sprint, no slowdown by default (was 0.65x and sprint allowed).
- The sonar runs from the VIP's death (it ran only while the body was carried) and pings the body itself; minimap rings
  are yellow.
- Walking into a retrieval point no longer delivers the VIP (`F` does).
- Unsilenced gunshots carry 20-35 m (6-9 m) and their impacts 8-15 m; three guards answer a gunshot (two before).
- The keycard sits in the guard's right pocket.
- Results: "Back to the lobby" / "Waiting for the host" sit bottom right.
- The minimap shows every NPC (calm ones in dark grey), as diamonds; the pause map shows you, the VIP and the retrieval
  points by default and its legend lists only what is drawn (cameras join it with the NPC layer, as triangles).
- The overhead diamond pulses while an NPC calls for backup (the red "!" is gone).
- The cheat panel hides while the pause menu is open.
- Free fly: `A` down / `E` up (was the reverse), `Shift` x2 (x3); the mouse wheel no longer changes the grid size (the
  split screen shows every player).
- Stiff ledges (`bStiffLedges`, `StiffLedgeMaxDrop` 120 cm, `bCanJumpOffStiffLedges`): walking stops at deep drops,
  jumping still leaves them; players only, predicted.
- Walkable window ledges (70 cm) on every upper floor (`building()`, the mansion): vault out of a window onto them, walk
  to the next window, crouch under the sills; the vault planner tries a landing just past the sill first.
- Doors take `Width` / `Height` / `Thickness` (the mansion gets a double front door); `BP_Door_Keycard2` / `3`;
  `BP_LightSwitch` (`AHitmenLightSwitch`) and lamps with an info line; `BP_WeaponChest`; `MI_Tile` / `MI_Grid_Tile`
  (PM_Tile); builder helpers `vent_duct`, `vent_hatch`, `light_switch`, `building(gutter_side, vents, switch,
  floor_material, ground_blind)`, `tunnel(ceiling_holes)`.
- San Lazaro: gutters, ledges, vents (alley houses, the mansion's high vent, cave shafts), the smugglers' tunnel with
  four shafts and a keycard 3 door, keycards 1-3 with carriers and pickups, weapon chests, lockers and containers in
  every zone, a light switch per building, about 70 tall grass fields, mixed guard loadouts, patrol groups of 3-4 on
  routes, retrieval models, wood / tile / metal / sand floors.
- `hitmen_check_doors.py`, `hitmen_check_features.py`.
- Watcher mode: `1` player view (`V` first / third person), `2` split screen (up to 8 players, responsive, captures
  staggered at 20 Hz), `3` free fly through walls and under the ground inside the map's box, `E` up / `A` down, `Shift`
  x2, mouse wheel speed. Players outlined through walls with their name for watchers (`N`), other watchers as orbs with
  their name (`B`), the info line of what a watcher looks at, `Tab` scan for watchers. Project Settings -> Hitmen ->
  Watchers holds every rule (tri-state `WatcherSeePlayers` / `WatcherSeeWatchers`, players' name tags, seeing watchers,
  the watched line: off). Watcher views replicate on the PlayerState (`FHitmenWatcherView`, `Server_ReportWatcherView`).
- QA: console `HitmenWatch` (gym / dev builds); editor `HitmenEditorTools.get_pie_worlds` and `run_pie_console_command`
  (RPCs from editor Python otherwise run locally) for multiplayer PIE scripts.
- Sightroom: highlights fade in and out instead of popping: `PP_Sightroom` lights each pixel from the object's distance
  to you (from its custom depth), with soft edges at the enemy / object radii (`HighlightSoftEdge`) and behind the wave
  front; interactables no longer need a line-of-sight trace (the per-pixel depth test decides, so a corner in view lights
  only that corner); highlights fade out with the look on release (`CandidateMargin`; patch step `sightroom`).
- Ladder and gutter puffs, slide dust and footstep puffs are off by default (switches above); the slide scrape stays.
- Muzzle lights are half as strong (2.5-15 cd).

### Fixed
- San Lazaro: the gatehouse door sat 110 cm beside its opening; the control room's keycard door was embedded in the
  wall next to its opening (a plain door filled it); ground-floor windows opened onto cross-alley stairs; the estate
  perimeter patrol started inside the garage.
- Alerts after a body never ended: the finder's repeated radio call restarted every investigation timer (the same place
  now keeps its timer, `SameInvestigationRadius`).
- A carried body no longer goes into walls in your view (drawn like your gun) and a dropped body is never left inside a
  wall or the floor; putting a body down no longer pushes it with the killing hit again.
- Mounted gun and tank shots land where the crosshair points (they ran parallel to the view, under it).
- Guns no longer glow while held: showing the first-person arms (a propagating `SetVisibility`) switched the muzzle light
  on for as long as the gun was in hand. The light is now off at zero intensity and only lives with a muzzle flash; a
  per-shot timer always turns it off (its time guard could fail on input-fired shots).

## [0.8.0] - 2026-11-14

### Added
- `UHitmenEditorTools::SetBackgroundThrottling`: PIE recordings from scripts run at full rate while the editor is in
  the background.
- Procedural body layer `FAnimNode_HitmenBodyIK` (in a new UncookedOnly module `HitmenUncooked` for its graph node)
  in the body and first-person anim blueprints: crouched and sliding bodies (your shadow too) are really crouched
  with planted feet, climbing bodies put their hands on the ledge, the first-person arms punch and climb by IK.
  `UHitmenAnimGraphTools::AddBodyIKNode` inserts it.
- First-person punch: a guard with closed fists and jabs driven to the crosshair (the arms used to hang and the
  whole mesh was shoved). First-person climb: the hands land on the ledge and the view dips toward it.
- Traversal juice: dust where the hands land on a ledge (seen by others), on vault landings and along slides, a
  slide scrape sound (`EHitmenSound::Slide`).
- `UHitmenEditorTools::SetPIENetMode` (QA: listen server + clients in one process from scripts).
- Sniper trail: the whole shot appears at once and fades in 0.12 s, with debris thrown out of the surface it hits
  (`FHitmenTracerStyle`, `ImpactBurstFX` in the weapon data); misses make no impact effect.
- Hitman-like AI (all NPCs stay hostile): graded vision (focal cone at full rate, peripheral vision slower, partial
  cover slower; crouch-walking, sliding, climbing and hanging in view are alarming), "Hm?" then a walk over to what
  was glimpsed (the investigation timer starts on arrival), shared knowledge in `UHitmenAISubsystem` (bodies and
  sleepers reported once map-wide, the latest sighting of a target shared every second), on-edge routine after an
  alert (faster suspicion, brisk walk, gun ready, look-around at each patrol point), sleepers woken, weapons left
  lying around confiscated.
- Guards take cover near their target (`UBTTask_HitmenFindCover`) and duck behind it between bursts.
- VIP evacuation: an unarmed VIP in danger runs to the nearest `AHitmenVIPSafeSpot` (new marker for LD; fallback:
  far from the threat, out of its sight) with its two nearest guards as escorts.
- Barks: every change of awareness is said out loud (`DA_Barks`, `UHitmenBarkSet` in Project Settings -> Hitmen ->
  AI; optional voices; `Juice_OnBark`), subtitles bottom centre for players within 15 m (`UHitmenSubtitlesWidget`),
  derived from replicated state (no RPC).

### Changed
- Momentum crouch and slides rebuilt on the common FPS rules: crouching while moving keeps your direction and brakes
  down to crouch speed (a 0.35 s lunge from a walk, a 0.75 s / 3.9 m slide from a sprint, 4.4 m before); crouch +
  Shift slides at once from any pace; the view widens and rolls with the slide. Client-predicted (slide state in the
  saved moves).
- Walk 420 (480), sprint 720 (820), crouch 210 (240).
- Head bob and sway: two steps a second walking (the steps were three times too fast), 3.2 cm bob, 2.4 cm left /
  right sway with a 0.7 degree roll (the sway ran at half speed), stronger arms sway, bob, strafe tilt and walk lag;
  low ledges are climbed without the view dip.
- Footsteps and landings: Kenney Impact Sounds (CC0) with five takes per surface played at random without repeats
  (the jogging takes sounded wrong); landings play the step of the surface you land on plus a body thump, through
  the same surface query as the steps (they used a fixed stone sound); San Lazaro's terrain sounds like grass, earth
  or rock by slope, like its colour; rocks and mountains are stone.
- Aiming is faster: the view zooms at 22 (14), the gun leaves the hip at once on a stiffer spring (settled in about
  0.15 s), and the sniper scope sequence takes about 0.2 s (raise 0.08 s, the zoom no longer waits for the wobble)
  instead of 0.8 s.
- Ladders and gutters puff soft dust (they used the gunshot puff), never in your own first-person view.
- Weapon light: the warm full-screen wash on every shot came from the toon muzzle flash drawn in first person: your
  own gun now shows only a small glow (others still see the toon flash). The muzzle light is ~100x weaker (5-35 cd
  instead of 400-3000), direct only (no Lumen bounce or volumetric scattering), 0.035 s and at most once every 0.09
  s.
- Sightroom works like Hitman's Instinct: the scan look covers the whole map, enemies show through walls only within
  20 m (they were map-wide), the target anywhere, usable objects only where they are really in view (depth-tested,
  never through walls); stencils are cleared when the pawn goes away. Strictly local.
- Pause map: the wheel zooms toward the cursor (it zoomed onto the player), a left drag pans, markers and labels
  stay inside the map square; security cameras are no longer on the pause map or its legend (the minimap keeps
  them).
- Gym: the HITMEN GYM title floats high over the middle of the hall, facing the spawn (it stood like a sign against
  the south wall).
- Open patrol routes are walked back and forth; an interrupted patrol resumes the point it was heading to.
- Server checks: `Server_Fire` refuses dead or stunned shooters, shots starting away from the shooter's eye
  (`MaxFireOriginError`) or going away from where the server sees it look (`MaxFireAngleError`); loadouts and
  cosmetics must come from `DA_Catalog`.
- Network: cheat flags replicate to their owner only; mounted gun and tank aim sent at most 20 times a second and
  only when it moved (a final send when the mouse stops, a forced one on fire); projectile impacts are a reliable
  multicast (the blast could be lost before the destroy).
- Mounted gun and tank muzzle lights: candelas (40 / 150 cd, `MuzzleLightIntensity`) without bounce light or fog,
  instead of 30000 / 200000 units.

### Fixed
- Jumping while walking or running no longer turns into a slow climb onto the floor, a curb or a step (the air ledge
  grab caught the next floor tile): the jump is instant, rising ledge grabs need a ledge at least 45 cm above the
  feet, and the view lifts on takeoff instead of dipping.
- After death the third-person death camera shows your body (it was hidden: the engine always hides a first-person
  world-space body from its owner).
- Crouching showed a standing body and shadow (there is no crouch animation).
- The tank damaged itself (and its driver) with its own shells: a vehicle now ignores damage from itself, its driver
  and its own projectiles.
- A driven tank or mounted gun was Neutral (the stowed driver lost its player state): it now takes its driver's
  team, so other players can damage it.
- Ziplines only worked from the start post: the server measured the interaction range from the actor origin (the
  start post). Range is now measured to the nearest colliding part, so F at the bottom post rides up. Held
  interactions (hacking) also check that range.
- Radio calls sent responders to a stale or world-origin position: they now go where the caller knows something
  happened. Guard groups shared the target's real position and turned a footstep into a group search.
- The unarmed VIP threw punches from 15 m (unarmed NPCs now fight within `UnarmedReach`).
- Bodies are seen where the ragdoll lies, not where the character died.

## [0.7.0] - 2026-11-12

### Added
- San Lazaro rebuilt as one organic map on hills (about 240 x 210 m): a favela on five terraces (houses of 1 to 3
  floors, alleys, stairs, yards, roofs reached from the terrace above), a dry ravine with two arched bridges and a high
  walkway, the mansion on a plateau with grounds about 40 % smaller, and a real cave dug into a ridge with a tunnel
  to the mansion basement. The ground is a heightfield (`UHitmenContentTools::BuildHeightfieldMesh`).
- Every facade of a generated building has vaultable windows and a ledge band under them from the first floor up.
- `hitmen_check_patrols.py`: every patrolling guard has a route (or a group leader) and walks.
- Cheats on F1-F8 with a panel on the right (gym always, dev builds elsewhere): invulnerable, infinite ammo, no
  cooldown, invisible to AI, respawn NPCs as placed, kill all, reload the map, fly.
- Gym: ladder behind the ladder block with a path on the right and a stair up to the zipline tower; room in front of
  the zipline start and a 5 x 12 m landing; TV and alarm distractions, a body container; the mounted gun on its tripod.
- Options rebuilt: a centred panel with Gameplay / Controls / Graphics / Audio tabs, a description column, `[Esc] Back`
  and `[R] Defaults`; Escape closes them from the title too. Controls by section with conflicts in red; graphics
  presets, auto-detect (also on the first launch), resolution, window mode, vsync, frame cap, render scale and every
  quality; an Interface volume.
- Match end without a timer: a result banner, everyone flies free, the host goes back to the lobby with Enter (or the
  pause menu); the others wait for the host.
- Free fly like the Unreal editor (ZQSD, Shift faster, Space / A up, Ctrl / E down) with its own rebindable keys,
  kept inside the map bounds and under a ceiling.
- Watchers: a watching host gets Start; alone, the match starts at once; in "Your agent" they see who is ready.
- "3 / 8" counters under the agent's look arrows.
- Vehicle HUD: health bar at the top, reload ring around the crosshair, `[F] Exit` bottom right; keycards moved bottom
  right above it.
- Security cameras can be shot to pieces (30 health): sparks, the head drops, the feed is lost for good.
- Distraction variants (radio, TV, alarm clock) as data-only Blueprints with toon notes on every pulse.
- Carry any body in your arms (it takes the left weapon slot; no shooting while carrying; F or the wheel puts it
  down); hide bodies in a body container (BP_BodyContainer, 2 per container by default; never the VIP).
- Remote abilities target the best candidate in an 8° cone with a line of sight (fresnel + `[A] action`): the remote
  distraction works at range again; transposition swaps with bodies too.
- Lighter: `[A] Lighter` on a body you look at nearby; it burns (toon fire) and is gone.
- Multi-kill: hold A to mark up to 5 enemies in view one after another (red glow, red links); release confirms.
- Stone rests where it lands with a toon "noise" effect; a guard who comes to look picks it up.
- Wind grenade (the wind mine, now thrown): bursts on impact and blows everyone away, the thrower too.
- Trap catches anyone, you too once armed; players mash the move keys to break free.
- Sleep dart: the target goes limp (ragdoll) with "Z z z" over its head, then stands up.
- Picking up an ability with the slot taken swaps them; screen effects while invisible and armored.
- Toon weapon juice (no blood): muzzle flash (Anime_Stylized), muzzle light and soft glow, toon impacts on walls and
  bodies, tracers (AHitmenTracer) for shotgun pellets, sniper shots and part of the machine-gun bullets, explosion
  flashes (AHitmenFlashBurst; the flashbang is a big white flash), jetpack smoke, ladder / gutter puffs and grab
  sounds, zipline sparks and cable sound, tank muzzle blast / hull rock / 120 cm barrel recoil, turret flash and
  red tracers.
- Taking a hit: a red arc toward the shooter, a colour fringe and red tint, a small shake; the view greys with low
  health.
- First-person motion, procedural and per weapon (`FHitmenFPMotion` in DA_Weapon_*): camera head bob with the
  footstep on each low point, mouse sway, walk lag and strafe tilt, a fast equip from below, a spring kick per shot,
  a spring hip <-> aim travel toward the centre, the sniper's raise / wobble / zoom sequence with a breathing aim,
  alternating punch jabs, knife slash, throw wind-up, takedown lunge, minigun shake, bow draw, and a pull-back near
  walls. Body montages no longer play on the first-person arms (no torso in view when punching).
- Thrown weapons really fly and spin; a head hit stuns 3 s; an empty gun vanishes after its throw.
- UHitmenDebugLibrary: Start / Stop / Inject Enhanced Input actions from editor scripts (QA).
- Hang: thin ledges (the ledge under every window, roof edges) can be hung from with Space in the air; shimmy left /
  right (Shift faster), Space climbs into the window above or onto the ledge, Ctrl lets go. Vaulting out of an upper
  window over a drop hangs from the ledge under it.
- `HitmenNoTraversal` actor tag: barrels, hack panels, turrets, cameras, mounted guns, the tank and distractions are
  never vaulted or climbed.
- Sound spaces: every 3D sound goes through an attenuation per space (SA_Hitmen_World, _Footstep, _Gunshot, _Impact
  in DA_SoundSet), with falloff and occlusion. Guards' steps across the map are no longer heard; gunshots carry far
  and are muffled with distance.
- Headshots always kill (bullets and arrows), Project Settings -> Hitmen -> Combat (`bHeadshotKills`; NPC shots are
  excluded by `bHeadshotKillsFromNPCs`).
- NPC `ShootingRange` (15 m): guards only shoot within it and walk closer when farther.

### Changed
- Rendering: room for 32 shadowed lights per pixel in the virtual shadow map projection (the default 16 overflowed with an
  on-screen warning); Lumen in software by default (hardware ray tracing stays available).
- Packaged builds (Shipping and Dev) never print engine messages on screen.
- Room lamps in lumens, two per room; only one per room casts shadows (estate and cave), fixtures cast none by default.
- The map bake cuts roofs at a height above the terrain under each point; the reach check's "ladder only" is relative to
  the ground.
- HUD: the ability cards show their key (A / E as bound), a stronger divider, the bar is centred (it was 12 px off);
  prompt keys (F, SPACE, Exit) follow the rebinding.
- Sightroom: the wave takes 0.35 s (0.8) and highlights follow it every frame (no 0.15 s steps); when it ends the whole
  map turns to the scan look and every enemy on the map shows; highlights are anti-aliased with a thin outline (no more
  pixel blocks); line of sight aims at an interactable's middle, so windows light up.
- Doors, vent hatches and lockers hinge on the other edge.
- Cameras: one colour (yellow); the zone is the camera's shadowed spotlight (walls cut it), much brighter; the floor ring
  decal tests the global distance field so walls hide it too; the monitor keeps the last frame (dimmed, NO SIGNAL).
- Distractions stay on until a guard who comes to look switches them off (or you, with F or remotely).
- Hacking: a ring fills around the F key (the bar under the crosshair overlapped the prompt).
- Circuit breaker lever with sparks; bulbs go dark with the power; room lamps never glow in volumetric fog.
- Mounted gun: free-standing tripod, gun higher, view above it. Tank reload 1.25 s (2.5).
- Gun sounds: one recording pitched and levelled per weapon (FireSoundPitch / FireSoundVolume); the silenced pistol is
  a quiet high snap (it played a dust puff); dry fire is a metal click instead of a clock tick.
- The smoke grenade shows the Smoke_Bombs toon cloud (its path was wrong: grey spheres were drawn) and plays 1.8x faster.
- First-person scale 0.35 (0.6) with a 3 cm near plane, so the arms stay clear of walls; machine guns sit lower.
- Slides always brake (friction + deceleration), left / right only bend them, they last about 0.5 s from a walk and
  0.7 s from a sprint, and Ctrl must be released before the next one: no more endless sideways slides or chained
  sprint slides. Releasing the keys after a sprint stops you crisply.
- Ledge grab: probes the centre and 25 cm to each side, reaches further (76 cm) and, in the air, catches ledges down to
  the feet with any input toward the wall: jumping at the edge of a ledge grabs it.
- Dash on a tap of Shift (cooldown 1.5 s); jetpack on Space held in the air; the second jump goes 1.35x higher;
  holding E with the blink shows the landing spot; the hook climbs the ledge at its anchor.
- Ziplines ride at 16 m/s (9) and reach full speed in 0.25 s; the parachute drop falls at 15 m/s (5.2) in a 3 s intro.
- Guards hold their ground in a fight: they stand and shoot while in range, close in when out of range or sight, and
  never back away (they used to retreat to a flank point 7 m from the player every 1.5 s). They turn to face their
  target while shooting (strafing when they move).
- Hearing: steps are heard 4 m away walking and 9 m sprinting (1.5 / 4.5), and a height difference within one storey
  no longer counts (a step right behind a guard was 1.5 m below its ear and never heard).
- Players have 150 health (300); guards hit harder (difficulty multipliers 0.35 / 0.55 / 0.8).
- Picked-up weapons always go to the left slot; the other weapon slides right.
- Minigun: fires at once at 450 rpm and ramps to 1100 rpm over 1.2 s (0.4 s grace on release) instead of 0.8 s of
  silence then 1500 rpm.
- A silenced bullet into a body is only heard 1.5 m away.
- Footsteps: volume per gait and a random pitch; your own steps are quieter.
- The overhead alert marker is the hatched diamond again.
- Tools find the engine through the Epic launcher's install list (UE_ROOT still wins).

### Removed
- Every Flipbook (comic book) effect on weapons: blood, dust and muzzle smoke.
- The burst rifle (data asset, catalog, gym pedestal).

### Fixed
- After entering a vehicle the "F Use" prompt stayed on screen: a new pawn always starts without a prompt.

## [0.6.1] - 2026-11-11

### Added
- Headshots play a metallic hit sound for the shooter (HeartBeats MetalHeartbeat1, the HeadshotHit sound of
  DA_SoundSet) with the red hit ticks.
- Guard state animations from the Mannequin pack: searching guards draw their gun (weapon equip animation) and hold
  it ready (its aim pose) when they stop to look around; hit guards play a hit reaction (AM_HitReact from
  MM_HitReact_Front_Lgt_01). The look-around and reinforcement-call montages are multicast so clients see them.
- Lobby log lines (LogHitmen): who asked to start and how many players are ready, to diagnose Ready in player
  builds.

### Changed
- Create Room on one 8 px grid: 112 px side margins, a fixed title band, the map tile and the players panel start on
  the same line and the panel ends on the same edge as Choose your agent; the player name has room again; a dim line
  says how friends join.
- Overhead alert marker redrawn Hitman-like: a small triangle pointing at the head, white and filling from the tip
  while suspicion builds, solid yellow or red with a dark "!" once alerted, two pulsing arcs while calling for
  backup (it was a hatched diamond).

### Fixed
- A network or travel failure of one game instance no longer closes another's room: the handlers only act on their
  own world (with several players in one process, the PIE client dropping its first connection closed the host's
  room and cleared the room code).

## [0.6.0] - 2026-11-11

### Added
- Tools/Editor/hitmen_check_reach.py: LD check for the map open in the editor. Every door must be walkable and every
  loot spawn, NPC and retrieval point reachable on foot from a team start (snipers and roof points are listed as
  ladder-only).
- Gym parkour run: ten numbered rooftops along the west and north walls (vault, jump and mantle, gap, jump and grab,
  beam, ledge grab onto the gutter tower, a zipline north, step-ups, a plank and an overlook above the AI pen); a
  ladder on the back of the north roofs.
- Map marker pipeline: a HitmenMapMarker component on any actor shows it on the minimap and the pause map, drawn and
  named by its kind (DA_MapMarker_* data asset: legend name, colour, shape or icon, size, maps, legend order). The
  pause legend builds its rows from the kinds on the map. Retrieval points and cameras use it (retrieval points now
  show on the minimap, pinned to the frame when out of range). Recipe in docs/Pipelines.md.
- Security cameras draw a Hitman-like electronic ring on the floor exactly where their light ends (the decal
  material tests the camera's own cone per pixel): a crisp edge, a turning dashed inner ring and faint scanlines; it
  fills from the edge inward with the detection meter (replicated), and the light and the ring go white, then yellow
  to red as the meter fills (M_Hitmen_CameraRing).
- Hook: a small marker where it will grab while it is ready and in range, and a thin cable (1.2 cm) from the hand to
  the anchor while it pulls, seen by every player. Abilities can ask for both (GetAimMarker, GetCableAnchor); the
  ability component draws them.

### Changed
- Navmesh: 10 cm cells (from 19) so every 110 cm doorway is walkable by the AI, and 16384 A* search nodes (from
  2048) so long patrol legs on a big map are not cut short. L_Empty_01 and L_Empty_02 are re-baked.
- L_LDTest is rebuilt as San Lazaro, about 3x the area: a village (market street, 20 houses with rooftop planks,
  plaza, church bell tower), a river with two bridges, a walled mansion estate (three-floor house, sealed dining
  room, control room, basement down an outside stair well, a seeded hedge maze, greenhouse, garage with the tank,
  graveyard and chapel) and a cliff zone with three caves, a tunnel to the basement and a cove. Every room is lit;
  the minimap texture is 1536 px.
- Map thumbnails are rendered from a fixed camera in the editor (hitmen_map_shots.py capture), no longer from the
  PIE spawn view, so the shot has no HUD, arms or screen effects; ue_map_shot.sh is gone. New San Lazaro thumbnail.
  docs/Pipelines.md has the map recipe (build, bake, check, minimap, thumbnail).
- Vent hatches open like small doors: a vertical hinge on their side edge, swinging away from the opener (they
  flapped up on their top edge).
- hitmen_check_reach.py also checks pickups: each needs a reachable standing spot within grabbing range (a pedestal
  top is a navmesh island of its own).

### Fixed
- Generated buildings: door openings match the door (110 x 230), stairs leave room to step on and switch back on
  three-floor houses (upper floors were unreachable); the ground has holes for stair wells instead of covering them.
- Gym vent: the sealed room overlapped the AI pen wall, so the hatch opened onto a 50 cm gap. The room moved east;
  the hatch sits in a hole in the pen wall and a crouch duct leads into the room.
- Gym: the zipline landing and its stairs covered the armor and C4 pickups; the zipline now runs north from the
  gutter tower. The builder logs any pickup that overlaps geometry. The camera cover wall added by hand is
  generated.

## [0.5.0] - 2026-11-11

### Added
- Health regeneration: players heal back 30 per second after 6 s without being hit (UHitmenHealthComponent
  RegenDelay / RegenRate).
- Hold to interact: interactables can ask for F to be held (IHitmenInteractable GetInteractHoldTime). Hacking the
  turret panel takes 3 s and the security console 2 s; a bar fills under the crosshair with a hacking sound;
  releasing F or looking away cancels; the server times the hold too.
- Landing sounds on every landing by fall speed (soft / hard), a view dip on hard landings.

### Changed
- UI red is pure red (sRGB 215, 0, 0) everywhere: menus, alert red, HUD. It was a linear colour shown as pink.
- Menu buttons: hover snaps (no fade, no sliding label) and a lit block turns white with a dark label; the red bar
  that grew on the left of the title buttons is gone.
- Arrows (map carousel, difficulty, agent look) are plain solid white triangles, red while hovered or pressed: no
  square block, no shaft.
- Pause menu: just PAUSE with big square Resume / Options / Leave match blocks (no 'contract in progress' or 'the
  match keeps running' lines); the legend moved to the right and shows the real marker colours (guards white /
  yellow / red as on the map and the minimap, no more orange); the map is dimmed so white markers read; debug tools
  are closed behind a 'Debug tools' button and open over the legend.
- Changing team (and other confirms) plays a soft tick instead of a machine start-up; no thunder sting when the
  match starts.
- Your agent: the arrows sit twice as far from the body (AgentArrowSpacing) and, with the codename and Randomize,
  are placed from the agent's axis and reference pose: they no longer sway with the idle animation; the codename box
  is wider.
- Loadout: Hitman-like tiles, 112 px squares with a big icon and the full name on one or two lines (no more cut
  names such as 'SILENCED PI.'); hover snaps with a white frame, the pick gets a red name band.
- Icons are sorted into /Game/Hitmen/UI/Icons/Weapons, Abilities/Move and Abilities/Manipulation (references kept);
  docs/Pipelines.md explains how to swap one; the importer and hitmen_organize_icons.py keep the folders.
- HUD inventory: the four cards (two weapons, two abilities) have one size and fixed places; switching weapon snaps
  (no sliding); every card shows the item's icon and its full name (font shrinks to fit, no overflow); ammo reads
  'current / max' (e.g. 2 / 15) instead of 'N rounds'; abilities show no key letter and no 'ready', a cooldown
  shade, charge pips, and the jetpack a fuel gauge.
- Crosshair: Hitman-like awareness arcs replace the chevrons: one arc per guard or camera noticing you, toward it,
  filling with its suspicion (white) then yellow / red; cameras that see you get an arc with a camera mark. Headshot
  hits get red, longer hit ticks (not only headshot kills).
- Minimap: your own view cone is gone; the status (Suspicious ... Under fire) is a solid banner inside the top of
  the map that opens with a white flash; Under fire is taller, red and pulses.
- AI hearing is far smaller and never reveals you: footsteps 1.5 m walking / 4.5 m running; a gunshot report is
  heard 6-9 m around the shooter (was 26-60 m), the bullet impact is what draws guards (they investigate where it
  landed); each wall cuts the radius again (more than 3 walls: silence); explosions 15 m.
- Guards fire much less: a 0.6 s raise, bursts of 3 shots at 2.5x the weapon's interval, a 1.2 s pause (match rules,
  NPC fire); difficulty damage multipliers 0.25 / 0.4 / 0.6. A fight in the open now lasts about half a minute
  instead of a few seconds.
- The turret tower itself is no longer interactable: only its hack panel hacks it.
- Lockers: no more instant teleport: the door opens and you step in over 0.5 s turning to face out, then it closes;
  stepping out is the reverse (every machine animates it).
- Radio distraction: once turned on it plays a radio loop for 8 s with a pulsing light (visible and audible
  indicator), and makes its noise (10 m) on every beat.
- Explosive barrels: explosion sound and view shake (effect slot for the toon explosion), chain reactions; the
  default explosion noise is 15 m (was 40 m).
- Silent takedown from any side, standing or crouched, as long as the guard is not looking at you (it used to need
  you behind it); the attacker blends in and the view turns over 0.25 s instead of snapping (also for clients).
- Crouching while walking does a short slide (a sprint gives the long one).
- Thrown weapons no longer tumble as physics bodies: they land at once as a floating pickup a little ahead (before
  any wall).
- First-person arms sit further right; aiming keeps the gun low on the right (it re-centred and filled the screen);
  sprinting with a weapon lowers and tilts it instead of losing it; unarmed arms are higher so punches cross the
  view.
- Mounted gun shots are felt: sound, muzzle light flash, view shake. Tank: a real cannon barrel that follows the aim
  pitch and kicks back; the shell glows, flies straight and near-instantly (no gravity, 20000 cm/s) and blasts 12 m
  wide (was 6.5 m); fire sound, muzzle flash, view shake.
- Explosions (rocket, tank shell, C4, grenade, barrels, flashbang) use 3D toon fire and smoke from
  Anime_Stylized_VFX instead of the 2D flipbook sheets that read as comic book; every slot stays swappable in the
  data.
- Last-known-position ghost: a faint white silhouette (15 % opacity, was 35 %), Hitman-like.

### Fixed
- First person: guns point along the view. The 0.4.0 hold fix was never saved into the weapon data assets (the pistol
  and launchers were still turned -90 degrees, the rifles pitched 45 degrees). `hitmen_fp_solve.py` now solves the
  rotation in each mesh's own frame (its 0.4.0 guess laid guns on their side); launchers are drawn at 0.55 and long
  guns at 0.75 as intended, the placeholder bow at 0.5.
- Guards knew where you were: a gunshot within 9 m or any hit made them lock onto your real position and shoot
  through walls (the target stayed 'visible' forever). Now noise only sends them to the sound or impact, a hit from
  an unseen shooter puts them on alert toward the shot, and only sight reveals you; in the dark a hostile heard
  within 2.5 m is attacked.
- Doors swung toward or away from you depending on which end you stood at (the side test used the axis along the
  door): they now always open away from you, and fill their 110 x 230 openings (a 10 cm gap at the side and 20 cm on
  top before). The NPC door trigger is centred.
- Vent hatches spun inside their own plane like a pendulum: they now swing open on their top edge like a small door,
  away from the opener.
- Window flicker: the frame faces were coplanar with the wall's opening and the closed shutters overlapped in one
  plane; the frame now sits inside the opening, the shutters at two depths, and they open 80 degrees (105 cut into
  the wall).
- Ladders: Space pressed just before or right after grabbing a ladder no longer jumps you straight off it (0.35 s
  grace).
- Mounted gun: its barrel pointed straight up (unrotated cylinder) and it turned 2.5x slower than the player's view
  (raw look input); it now points forward and matches the player's sensitivity.
- Arriving on a map, the image slowly brightened or darkened (default eye adaptation): every match map now has one
  fixed exposure (MatchExposure post process volume, also made by the level builder).
- Guards in combat now raise their weapon (aim pose): only snipers ticked, so the others never played it; and the
  additive fire montage no longer replaces the aim pose on each shot (arms dropping).
- Security camera footage showed a white floor: the feed looked down at the camera's own light pool through a
  34-degree view, untonemapped, at 512 x 288. It now looks ahead with a 90-degree view (FeedFOV), tonemapped at the
  match exposure, at 1024 x 576. The 'no signal' screen works on consoles too (wrong material path, unset on the
  console).
- Footsteps were silent (the per-surface sound slots were empty): players and NPCs now play a footstep per surface
  (grass, stone, dirt, wood, metal, concrete by default).
- Gym: the armor and C4 pickups sat inside blocks (they could not be picked up): they now rest on top.

### Removed
- Every weapon VFX (muzzle flashes, impact puffs, surface dust, blood, rocket back blast, turret and arrow impacts):
  the comic-book flipbooks are gone; the data slots stay for the team's own effects.
- The launch countdown (5-4-3-2-1) and the intro 3-2-1: when everyone is ready the match starts a second later; the
  drop only shows 'Dropping in' and the map name.
- The health line and the health text: health shows only through the red screen edges and the heartbeat.
- The 'TV / silent hack with F' hackable distraction, everywhere: class, Blueprint, its Gym placement and label,
  builders and docs.
- The Gym slide lane (blue strip and label): sliding is a move of the character, not a fixture.

## [0.4.1] - 2026-11-11

### Fixed
- **Crash about one minute after launch** (all 20 reports of the 0.4.0 playtest). The minimap, the Create Room map
  tile and the pause map drew textures through `FSlateBrush` members that were not `UPROPERTY`: the first garbage
  collection (about 61 s in) freed the textures and the next paint read freed memory. PIE never showed it because the
  editor keeps the assets loaded. Every brush is now a `UPROPERTY(Transient)`.
- Related hardening from a GC audit of the whole module: the UI font is kept loaded once found (it silently fell back to
  the engine font after a GC), the barrel chain-explosion timer holds its instigator weakly, the lobby's local loadout
  copies are `UPROPERTY`, retrieval-point markers skip destroyed points.

### Removed
- The version line in the bottom-left corner of the title screen.

### Added
- `Tools/Debug/hitmen_crash_report.py`: groups the crash reports of a build and symbolizes their stacks with the
  build's PDB (checks that the crashed exe matches it).
- `Tools/Packaging/package_builds.ps1`: packages the Dev and Shipping player builds, keeps each build's `Saved` folder
  (crash reports) and archives the PDB per version in `Builds/_Symbols/<version>/`.

## [0.4.0] - 2026-11-10

### Fixed
- Crash candidates from the playtest (no log was available): a voice talker stayed bound to a destroyed body after
  a respawn (now released with the body); Steam searches ran in parallel on Steam's single search slot (public
  rooms, then friends' rooms, now one query at a time through one queue, refresh spam ignored); session delegates
  are cleared when the subsystem goes away; the UI folder is always cooked (font loaded by path).

### Changed
- Front end lit at one fixed exposure (unbound post process volume, min = max brightness): no more dark briefing
  room that slowly brightens, no overexposed agent stage. Briefing fills added, stage key / rim softened.
- Title: the HITMEN wordmark alone (no tagline, no red underline); square menu blocks top to bottom Join room
  (dashed outline), Create room, Options, Quit. Space or Escape goes back on every menu page; menu buttons never
  take keyboard focus (Space no longer re-presses the last button).
- Create Room: the players panel runs from the map to the screen edge; three nested blocks (players panel, opaque
  team blocks with a tinted header, a solid block per player); team role is a square ATTACK / PROTECT block,
  remove is a cross; the watcher toggle is an eye (open / struck) shown when hovering a player; the map tile fills
  its frame with the map image (cropped, never letterboxed) with the whole map small in the top-left corner.
- Arrows are real arrows (shaft and head) on square blocks; fast clicks all count (double clicks are steps).
- Your agent: framed further left, codename above the head, Randomize under the feet, no slot labels; the look
  changes on the stage at once and is sent once clicks pause (no lobby rebuild per click, unchanged cosmetic
  slots are skipped).
- Loadout: three always-visible rows of square tiles (weapon, move, manipulation) with a None tile each; a click
  picks, hover is instant, names stay inside their tile, no hint text. Default loadout: silenced pistol, no
  abilities. The launch countdown is one big number in a square block.

- Traversal: steps up to 55 cm are walked up; Space counts for 0.25 s after the press (late ledge / ladder
  grabs); jumping at a ladder grabs it at once (only the ladder just left keeps its cooldown); vault / climb hints
  only show on the ground; a block wall (top at least 40 cm deep) is climbed onto and walked along, a thinner wall
  is climbed over.
- Doors and vent hatches swing on a hinge (their edge), not around their centre.
- Security cameras: the view is a shadowed spotlight (walls cut it, it spreads on the floor), no translucent cone
  or halo; a player is seen only through open air (visibility and static geometry tested to the head and chest).
- Guards see 35 % less far (sight 1950 / lose 2250, suspicion falloff 1600, instant detection 300).
- Players have 300 health (guards unchanged). Default mouse sensitivity 0.25 (migrated once).
- Minimap is north-up; your arrow turns.
- Parachute: the move keys steer the canopy; guards and cameras cannot see a player under the canopy or for 2 s
  after landing.
- Stealth takedown: the attacker steps in behind the victim, both are held, the attack plays on the body and the
  first-person arms (camera shake), the victim plays its reaction, and dies on the strike (0.55 s of 1 s).
- Swapped / dropped weapons become a floating pickup at once (no physics tumble) at their real size; the focus
  glow works on skeletal guns (rocket / grenade launchers, black hole gun).
- Containers hide their contents while their doors are closed.
- First person: the arms hold guns on the right (BP hip offset was left of centre) and every gun points along the
  view (the old -90 yaw turned them sideways); rotations solved in PIE by `Tools/Editor/hitmen_fp_solve.py`.
  Launchers are drawn smaller; the knife and the bow use the hold pose (the knife sat at the hip).
- Punches are seen: without a weapon the arms move to chest height (`ArmsUnarmedOffset`) so the fists cross the view.
- Windows lie in their wall (they were spawned across it): 100 windows turned in the Gym and LDTest
  (`Tools/Editor/hitmen_patch_levels_040.py`), the level builder spawns them turned. A closed window can no
  longer be vaulted (the shutters left a 1 cm gap on the centre line; the passage check is a sweep on the pawn
  channel), and the vault probe finds the sill under a lintel.
- LDTest: 8 of the 16 spawn points were removed, the ones within guard sight (two had a guard 3 to 5 m away).
  Gym: the guard group keeps one follower.
- Bullet impacts: a dust puff thrown back toward the shooter on surfaces, blood on characters.
- The interaction prompt keeps its target 0.2 s when the trace grazes a frame (no flicker on windows).

### Added
- Placeholder icons for every weapon and ability (`Tools/Icons/make_icons.py` draws them, `hitmen_import_icons.py`
  imports them into `/Game/Hitmen/UI/Icons` and sets each data asset's Icon); shown on the loadout tiles.
- Map previews (`Tools/Editor/ue_map_shot.sh` + `hitmen_map_shots.py`): a spawn-view screenshot per map as its
  Thumbnail, shown full-bleed on the Create Room tile.
- NPC aim pose: guards in combat hold their weapon's aim montage (AM_Pistol_Aim / AM_Rifle_Aim, looped) while
  standing or walking slowly; the fire montage plays over it on each shot.
- Hidden vignette: dark soft edges and an eye-off mark while concealed (tall grass).
- Room codes: every room gets a 6-character code (no 0/O/1/I/L), shown on Create Room; Join has a code field.
- Join: the Steam friends list (playing Hitmen / online / offline, click a friend in a room to join), then the
  rooms with a refresh button beside the header and the messages inside the list.

## [0.3.0] - 2026-11-09

### Added
- First-person arms (`ABP_FirstPersonArms`, `UHitmenFirstPersonAnimInstance`): shown only with a weapon in hand
  or while punching / acting, holding the weapon's pose, with sway, walk bob and hip / aim offsets. The body is
  hidden from its owner but still casts its shadow.
- Recoil spring: the view kicks up and comes back down smoothly; explosion view shake.
- Death camera: the view leaves the head and orbits the body.
- Traversal metrics: vault up to 120 cm, ledge grab up to 250 cm, climb over thin walls; cubic eased paths with a
  view dip; `[SPACE] Vault / Climb / Climb over` hint at the crosshair; windows (openings in walls) are vaultable.
- Ladders / gutters end with a smooth pull-up over the top; climb enter / exit, zipline, locker, pickpocket and
  parachute montage slots in the anim set.
- Ziplines are used with `F` at a post and ride on their own to the other end (direction option: both ways,
  start to end, end to start), letting go before the anchor.
- Locker: a hollow cabinet with a slitted door; you stand inside and look out; the door opens and closes.
- Window: a thin frame with two shutters that swing open sideways.
- Container (`BP_Container`, `BP_Container_Random`): two-door cabinet with a shelf; fixed contents or a random
  weighted pick (catalog loot when the pool is empty); items float in their slots.
- Security station: the console has a screen cycling through its cameras ("no signal" when off).
- Turret: red laser while locking on, lock-on delay before the first shot, barrel kick, muzzle / impact effects,
  hackable with `F` on the turret itself.
- Mounted gun usable from any side; tripod and shield plate.
- Remote-ability targets glow (blue fresnel) with `[A] Charm` / `[A] Activate remotely` / `[E] Swap places` under them.
- White fresnel highlight on whatever `F` would act on.
- Dropped weapons settle, then float and turn (no physics) instead of lying on the floor.
- VFX from the Vefects packs: muzzle flashes, impacts, explosions (rockets, grenades, tank shells, barrels),
  smoke grenade cloud, flashbang, rocket smoke trail and launcher back-blast.
- `DA_SoundSet` (`EHitmenSound`, Project Settings > Hitmen > Sound Set): placeholder sounds from HeartBeats,
  SFX Essentials and Vefects for UI, doors, lockers, zipline, pickups, explosions, heartbeat, Sightroom, turret.
- AI: spline (curved) patrol routes, guard groups (`BP_GuardGroup`: leader + followers in formation, shared
  alerts), keycards visible on the hip and pickpocketed with `F` from behind, red aiming laser for snipers.
- HUD: action prompt under the crosshair (`[F]` key cap, locked reason in red), damage vignette and heartbeat at
  low health, sniper scope overlay, inventory bar (weapon cards with dimmed ammo, sliding on switch, A / E ability
  cards, keycard chips, health line), threat arrows around the crosshair, minimap on the baked map with an outline
  and status (Suspicious / Alerted / Searching / Spotted / Under fire).
- Map baker (`UHitmenContentTools::BakeMapTexture`): top-down schematic textures `T_Map_*` for every map.
- Sightroom: scan wave from the player, floor grid behind it, cool desaturated world, fade in / out.
- Front end in one scene (`L_FrontEnd`, replaces `L_TitleScreen` and `L_Lobby`): title, room and agent screens
  blend between tagged cameras (`Shot_<Phase>`) with no level load; creating a room listens in place.
- Your agent: the mannequin on the stage with look arrows beside its head, body and legs (live), name editing,
  loadout cards with a hover carousel.
- Ready-only start: when every non-watcher is ready a 5 s countdown launches the match.
- Match intro: parachute drop above your spawn (canopy, slight steering, control on landing) with a
  "Dropping in" / 3-2-1 overlay; spawn clusters (random point per team, teammates next to each other); 16 spread
  spawn points in LDTest.
- Pause map: the baked schematic at two thirds of the screen, wheel zoom, a clickable legend to toggle each marker
  type; debug tools flush right.
- UI font: Barlow Condensed (OFL, `Tools/Fonts`) as `FNT_Barlow`; menu kit (`HitmenMenuKit`): menu buttons with an
  accent bar, arrow buttons, toggles, cards, choice carousel, backdrop.

### Changed
- Gym rebuilt as a compact walled hall (74 x 74 m): movement course, armoury, abilities, fixtures and an AI pen,
  labels just above each station.
- Faster player (walk 480, sprint 820, crouch 240); crouch lowers the view smoothly; slides only start from a sprint.
- Lower default mouse sensitivity (0.45, migrated once) and zoom-compensated aiming sensitivity; no mouse smoothing.
- Firing never widens the spread (no bloom); crosshair is a thin "+" that turns into an "x" on a kill.
- Weapons use the Weapons_Free gun pack (pistol, rifles, shotgun, sniper, knife), scaled and turned by
  `VisualTransform`; one mesh per weapon.
- NPCs hit softer (difficulty damage x0.3 / x0.45 / x0.7) and walk / run with path acceleration (locomotion plays).
- Security cameras: shorter, narrower cone aimed at the floor with a round footprint that follows the sweep.
- Civilians removed (`BP_NPC_Civilian` deleted).
- Lobby: player rows without letter glyphs, white names, whole-row drag & drop, Watcher checkbox, large map tile
  with square arrow buttons; options reduced to proximity chat and difficulty. The retrieval-point count moved
  into the difficulty presets; sonar timings are designer-only (match rules).
- Title screen: logo and buttons vertically centred on the left. All menus restyled (pause, options, results).

### Fixed
- `F` did nothing after a respawn (the focus trace only started when the pawn was already possessed).
- Front-end screens lost the mouse cursor (Escape toggled an invisible pause; the input mode was set in two places).
- Dead NPC capsules blocked the dropped gun and the body; dropped keycards were invisible and could not be taken.
- The locker teleported you into its solid mesh; window lintels stopped the vault probe.
- The chosen loadout and look were lost after a non-seamless travel (PIE, reconnects): the game instance keeps them
  and re-sends them after every travel; a pawn spawned before they arrive is equipped during the intro.
- Long guns (rifles, shotgun, sniper) were held sideways in first person; every gun now uses the two-hand hold.
- Menu input mode tried to focus a non-focusable widget.

## [0.2.0] - 2026-11-08

### Added
- `Tools/Editor/ue_rebuild.ps1` / `Rebuild.bat`: compiles C++ with Live Coding when only `.cpp`
  files changed, otherwise saves, closes, builds and always reopens the editor.
- Two NPC types: **Patrol** (route) and **Stationary** (holds its post and facing, `BT_Guard`).
  New options: React To Noises (off = sight and damage only) and Hold Position (never moves;
  shoots on sight, searches by looking around). Sentries at the LDTest manor gate; gym pens for
  every type.
- `Report Noise` Blueprint node (`UHitmenCombatLibrary::ReportNoise`).
- `ue_rebuild.ps1 -RunPython <script>` runs editor Python headless between the build and the
  reopen; `Tools/Editor/hitmen_build_ai.py` regenerates the behavior trees that way.
- Lobby sonar timing options (first interval, fastest interval, speed-up time), hideable like
  every option; match rules sanitize lobby settings in one place.
- Steam friends' rooms: friend-session query for online friends playing Hitmen, merged with the
  public search; join failures are shown on the Join screen.
- Spectator grid size on the mouse wheel (1, 2, 3… all players); grid captures owned by the
  player controller.
- HUD view models on `UHitmenUIEventSubsystem` (inventory, abilities, vitals, carry, alert blips,
  emotes, spectator views) pushed by the player controller.
- Options apply live: FOV and ladder direction on the character, volumes through `SCM_Volume`
  and the engine Master / Music / SFX / Voice classes (`BP_GameInstance`).
- Placeholder player icons (colour + glyph) until icon textures exist; placeholder cosmetics per
  slot (cap, glasses, vest, holster, knee pad).
- `BP_GameInstance`, `BP_GameState`, `BP_PlayerState`, `BP_SpectatorPawn`.
- `UHitmenMoveAbility` / `UHitmenManipulationAbility` base classes; ability failure feedback
  (`Client_AbilityFailed`, `Juice_OnFailed`).
- Pill and flashbang screen effects (`PP_Pill`, `PP_Blind`) on the local player; visible smoke
  puffs for players (`M_Smoke`).
- Vehicles have health (`DriverDamageShare` reaches the driver, ejected when destroyed); the
  mounted gun is used from behind only.
- AI: white → yellow investigation, C++ search scoring over hiding spots with claims, shared sight
  test (`CanObserverSee`), floor-aware flanking, alert snapshots and delegates for UI,
  `DefaultBehaviorTree` fallback (charmed players), reference-counted last-known ghost
  (`BP_LastKnownGhost`).
- Weapons: one actor for a weapon's whole life (the thrown weapon is the pickup), fire / equip
  montages, dry-fire sound; death, hit-react, mantle, vault, throw and interact montages from
  the anim set; `ABP_HitmenCharacter` reads every animation from `DA_AnimSet` (via
  `UHitmenAnimGraphTools`) and has a montage slot.
- Footstep notifies on the walk / jog clips; default per-surface footstep entries.
- "No signal" material on monitors of disabled cameras.
- Blueprint graphs laid out by convention through the Unreal MCP and
  `UHitmenBlueprintGraphTools`: every Blueprint has an Init graph (BeginPlay) and a Juice graph
  with one stub per `Juice_On…` hook, in colour-coded comment boxes.
- Gym AI row: alert states and search, camera alarm with responders, bodies.

### Changed
- `ue_remote.py` targets the Hitmen editor when several Unreal editors are open.
- Work in the open editor: Live Coding for `.cpp`, one batched header build, Blueprint graphs and
  LD through the Unreal MCP. `L_Gym` / `L_LDTest` are hand-edited; the level builder only creates
  them when missing (`HITMEN_FORCE_MAPS` regenerates).
- Cosmetics use three slots: Head, Body, Legs.
- Minimap moved to the bottom left; abilities and health to the bottom right; the compass letters
  N / S / E / W only.
- Noise responders capped at 2 for every noise type; reinforcement calls come from alerted NPCs
  that are not shooting (never relayed by default); only sentries ignore bodies.
- VIP candidates beyond 15 are drawn at random.
- Content root tidied: the template first-person ABP moved to
  `Hitmen/Characters/Player/Anims/ABP_FirstPerson`; unused template input and touch assets removed.
- LDTest reconnected (basement, tunnel, upper floor), 130 cm doorways, secret shed passage, vent
  duct, breaker rooms, street lamps, checker materials (`MI_Grid_*`).

### Fixed
- Rebuilding a behavior tree over an existing one lost decorators (one per old decorator), so
  NPCs neither moved nor shot; the builder now purges the old tree first.
- `ue_rebuild.ps1` closes leftover crash reporters and retries a link blocked by a locked DLL.
- Spectator free fly did nothing (input went to the null pawn); dead players now switch to
  spectating on their client too.
- Charmed players stood still (no behavior tree on their controller).
- Tank driving / aim and jetpack thrust only worked for the host.
- Vehicle drivers could not be damaged.
- Lobby player icon stuck on #1; typing a name was lost when the lobby refreshed.
- Behavior-tree "target visible" checks did not abort running branches.
- Kills were witnessed in the dark or by NPCs that could not see the killer.
- Difficulty sight range multiplier was never applied.
- Poison vial spent a charge on unsealed rooms; Hook stopped pulling on clients after one use.
- Auto ammo and VIP delivery only triggered when entering the area.
- HUD, crosshair, minimap, compass, emote wheel and spectator widgets read gameplay components
  directly.

### Known gaps (next)
- Lobby / session flow not yet tested with real clients (Null in PIE multi-client, Steam friends'
  rooms in the packaged Development build with two Steam accounts). Charm, spectator, camera
  alarm and the attack chain were verified on the listen-server host only; tank / jetpack client
  prediction needs a two-client PIE session.
- `Juice_On…` graphs are empty stubs for the team to fill; component hooks need Blueprint
  subclasses of the components.
- Title-screen ambience slot still has no sound (no usable engine ambience asset).
- Placeholder art only (engine shapes, checker material, mannequins); no SFX/VFX assigned yet.

## [0.1.0] - 2026-11-08

### Added
- Unreal Engine 5.7 project replacing the Unity prototype; Unreal `.gitignore` and LFS
  `.gitattributes` (LFS for `.uasset`/`.umap`, media and build binaries).
- `docs/GAME.md` (design + architecture invariants), `docs/Conventions.md` (prefixes, folders,
  Blueprint colour code), this changelog, `CLAUDE.md`.
- Module `Hitmen` (C++): core types, team rules, interfaces, `Project Settings > Hitmen`, player options, data assets (match rules, maps, weapons, abilities, cosmetics, anim sets, catalog); Steam/voice/trace-channel/surface config.
- Framework: menu/lobby/match/gym game modes, replicated game/player state, input-owning player controller with lobby RPCs and spectator modes, HUD widget manager, UI event hub, Steam session subsystem.
- Characters: shared base, predicted movement (sprint, slide, ledge grab, vault, ladders, ziplines), health, status effects, footsteps per surface with AI noise, cosmetics, anim instance + anim set.
- Inventory (2 slots, throw rules, ammo merge, keycards) and data-driven weapons: hitscan/projectile/melee families, projectiles incl. black hole, flashbang, smoke; weapon pickups.
- Ability system (E move / A manipulation) with blink, double jump, jetpack, dash, hook, transposition, pill, invisibility, armor, C4, stone, remote distraction, sleep dart, charm, flashbang, smoke, lighter, multi-kill, trap, wind mine, poison vial.
- Player character: interaction prompt, fists + stealth kill, body carry, Sightroom (Tab), emotes, charm takeover, proximity voice.
- AI: alert state machine, sight perception, capped/occluded hearing, kill witnesses, reinforcement calls, flanking, NPC class, patrol routes, C++ BT tasks and decorator.
- World: doors/keycards, windows, vents + sealed-room poison, ladders, ziplines, jump pads, teleporters, lockers, tall grass, distractions, cameras + control rooms, turrets, breakers/lights/blackouts, barrels, breakable walls, drinks, mounted gun, tank, retrieval/loot/team-start candidates with spread selection.
- UI: title/join, lobby (carousel, options, drag-and-drop teams, roles, watchers), customization + loadout, HUD (compass, crosshair + alert arcs + headshot cross, prompt, inventory, abilities, minimap), alert indicator, pause + map + debug panel, options + key rebinding, emote wheel, spectator grid, results.
- `HitmenEditor` module: Python-callable builder for BB_NPC and the NPC behavior trees (real editable graphs); camera cone floor footprint; remote Python execution, custom depth stencil, runtime navmesh.
- Generated content (`Tools/Editor/hitmen_build_all.py`): input (AZERTY, rebindable), materials incl. Sightroom post-process, data for 12 weapons / 21 abilities / cosmetics / rules / maps, BP_ children of every class, WBP_ widgets, behavior trees, and maps L_TitleScreen, L_Lobby, L_Empty_01/02, L_Gym, L_LDTest.
- Editor tooling: `ue_remote.py` (Python in the open editor), `ue_shot.sh` (PIE capture), `ue_bake_nav.sh`; baked navmeshes; level builder fixes (rotations, in-place rebuild, title lighting, labels, team starts).
- NPC walk speed per alert state (calm/alert/combat) and NPC damage scaled by the difficulty preset
- Packaged player builds: Shipping in `Builds/Windows`, Development in `Builds/Windows Dev`

### Removed
- Unity project, template Horror/Shooter variants, marketplace demo maps.
