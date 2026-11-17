// Hitmen — GD tool: Project Settings -> Game -> Hitmen

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "HitmenGameSettings.generated.h"

class UHitmenMatchRules;
class UHitmenMapDefinition;
class UHitmenCatalog;
class UHitmenSoundSet;
class UHitmenBarkSet;
class UBehaviorTree;
class UMaterialInterface;
class UHitmenWeaponData;
class USkeletalMesh;
class UAnimationAsset;
class USoundAttenuation;

/**
 * Project-wide defaults editable from Project Settings. Gameplay code reads these through
 * UHitmenGameSettings::Get(); no class should hard-code an asset path.
 */
/** What watchers see of players / other watchers (Project Settings -> Hitmen -> Watchers). */
UENUM(BlueprintType)
enum class EHitmenWatcherVisibility : uint8
{
	Hidden,
	Shown,
	/** Shown, and the watcher can hide them (N players, B watchers). */
	ShownToggleable
};

/** Keyboard layout of the default keys (Project Settings -> Hitmen -> Input). */
UENUM(BlueprintType)
enum class EHitmenKeyboardLayout : uint8
{
	/** Read from the machine: French / Belgian = AZERTY, anything else = QWERTY. */
	Auto,
	Azerty,
	Qwerty
};

UCLASS(Config=Game, DefaultConfig, meta=(DisplayName="Hitmen"))
class HITMEN_API UHitmenGameSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UHitmenGameSettings();

	static const UHitmenGameSettings* Get() { return GetDefault<UHitmenGameSettings>(); }

	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	// ---- Data ----
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Data")
	TSoftObjectPtr<UHitmenMatchRules> DefaultRules;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Data")
	TSoftObjectPtr<UHitmenCatalog> Catalog;

	/** Every placeholder sound (UI, fixtures, explosions, heartbeat...). */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Data")
	TSoftObjectPtr<UHitmenSoundSet> SoundSet;

	/** Maps in carousel order. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Data")
	TArray<TSoftObjectPtr<UHitmenMapDefinition>> Maps;

	// ---- AI ----
	/** Tree run by an AHitmenAIController that has none of its own (charmed players possessed by the
	 *  bare C++ controller). NPC controller Blueprints set their own tree. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="AI")
	TSoftObjectPtr<UBehaviorTree> DefaultBehaviorTree;

	/** What NPCs say when their awareness changes (subtitles for nearby players, optional voices). */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="AI")
	TSoftObjectPtr<UHitmenBarkSet> BarkSet;

	/** Weapon of a VIP candidate that was not picked and has no CandidateGuardWeapon / DefaultWeapon of its own: every
	 *  such candidate becomes an armed guard with the normal guard behaviour. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="AI")
	TSoftObjectPtr<UHitmenWeaponData> DefaultGuardWeapon;

	// ---- Destruction (blasts break pieces and dig craters; each piece also has its own toggle) ----
	/** Walls with a destructible component (and breakable walls) break. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Destruction")
	bool bDestroyWalls = true;

	/** Cover barriers break, piece by piece. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Destruction")
	bool bDestroyCover = true;

	/** Destructible props (crates, fences) break. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Destruction")
	bool bDestroyProps = true;

	/** Blasts dig craters in deformable ground (terrain tiles). */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Destruction")
	bool bGroundCraters = true;

	/** Craters kept (the oldest stay dug; new ones are refused past this, for the network and the frame time). */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Destruction", meta=(ClampMin="0", ClampMax="256"))
	int32 MaxCraters = 64;

	/** Every explosion breaks destructible pieces within its radius times this... */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Destruction", meta=(ClampMin="0", ClampMax="2"))
	float BlastDestructionRadiusShare = 0.6f;

	/** ...and, when it does at least MinCraterBlastDamage, digs a crater its radius times this wide... */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Destruction", meta=(ClampMin="0", ClampMax="2"))
	float BlastCraterRadiusShare = 0.3f;

	/** ...and the crater's radius times this deep. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Destruction", meta=(ClampMin="0", ClampMax="1"))
	float BlastCraterDepthShare = 0.25f;

	/** Weaker explosions leave the ground alone. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Destruction", meta=(ClampMin="0"))
	float MinCraterBlastDamage = 100.f;

	/** A crater is never deeper than its radius times this (its sides stay a walkable slope). */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Destruction", meta=(ClampMin="0.05", ClampMax="1"))
	float CraterMaxDepthRatio = 0.3f;

	// ---- Cover (guards and players crouch behind low cover) ----
	/** Low cover gives guards slots this far apart along its faces (barriers and blocks tagged HitmenCover). */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Cover", meta=(ClampMin="30", Units="cm"))
	float CoverSlotSpacing = 100.f;

	/** A slot is this far out from the cover's face (where a crouched guard's feet go). */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Cover", meta=(ClampMin="20", Units="cm"))
	float CoverSlotStandOff = 40.f;

	/** Only cover from this high (to hide a crouched body) up to MaxCoverHeight (still shot over standing) gets slots. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Cover", meta=(ClampMin="0", Units="cm"))
	float MinCoverHeight = 80.f;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Cover", meta=(ClampMin="0", Units="cm"))
	float MaxCoverHeight = 170.f;

	// ---- Visuals ----
	/** Unlit additive material for bullet tracers (vector "Color", scalar "Opacity"). */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Visuals")
	TSoftObjectPtr<UMaterialInterface> TracerMaterial;

	/** Unlit additive material for muzzle glows and flashes (vector "Color", scalar "Opacity"). */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Visuals")
	TSoftObjectPtr<UMaterialInterface> FlashMaterial;

	/** Translucent material for the smoke trail a shot leaves (weapon TracerStyle.SmokeLifetime; scalar "Opacity"). */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Visuals")
	TSoftObjectPtr<UMaterialInterface> SmokeTrailMaterial;

	// ---- Input ----
	/** Layout of the default keys: the bindings are authored AZERTY (Z Q S D, A, E) and moved to the same places on a
	 *  QWERTY keyboard (W A S D, Q, E) on first launch, unless the player rebound them. Auto reads the machine. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Input")
	EHitmenKeyboardLayout KeyboardLayoutOverride = EHitmenKeyboardLayout::Auto;

	// ---- Juice (every effect keeps its asset slot; these switches decide whether it plays) ----
	/** A puff at the hands at each step up a ladder or gutter (the grab sound always plays). */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Juice")
	bool bLadderClimbFX = false;

	/** A puff while going down a ladder or gutter (LadderDescendFX on the character). */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Juice")
	bool bLadderDescendFX = false;

	/** Dust along a slide. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Juice")
	bool bSlideFX = false;

	/** The scrape loop while sliding (EHitmenSound::Slide). */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Juice")
	bool bSlideSound = true;

	/** A puff under the foot on each step and landing (the Effect of each surface in DA_SoundSet). */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Juice")
	bool bFootstepFX = false;

	/** Dust where the hands land on a ledge when climbing or vaulting (the grab sound always plays). */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Juice")
	bool bMantleHandsFX = false;

	/** Dust under the feet when a vault or a climb ends. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Juice")
	bool bMantleLandFX = false;

	// ---- HUD ----
	/** A small camera top left shows the VIP's body for a few seconds when it dies (everyone). */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="HUD")
	bool bEventCameraOnTargetKill = false;

	/** A small camera top left shows the guard who comes to look at a distraction you switched on (you only). */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="HUD")
	bool bEventCameraOnDistraction = false;

	/** While a security camera's meter fills on you, the small picture top left shows what that camera sees. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="HUD")
	bool bCameraFeedWhenSeen = false;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="HUD", meta=(ClampMin="1", Units="s"))
	float EventCameraDuration = 4.f;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="HUD")
	FIntPoint EventCameraResolution = FIntPoint(480, 270);

	/** Once the VIP is dead, active retrieval points show gold through walls for everyone. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="HUD")
	bool bShowRetrievalPointsAfterVIPDeath = true;

	/** Always-on post process drawing the VIP marker (yellow) and retrieval points (gold) through walls. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="HUD")
	TSoftObjectPtr<UMaterialInterface> MarkerPostProcessMaterial;

	// ---- Maps (minimap and pause map layers; the pause map legend lists only what is drawn) ----
	/** Minimap: every living NPC as a diamond (grey calm, white suspicious, yellow alerted, red in combat) and the
	 *  security cameras (marker kinds on the NPCs layer). */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Maps")
	bool bMinimapShowNPCs = true;

	/** Map floors measured above the ground read it from a grid of this cell size (traced once per map). */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Maps", meta=(ClampMin="100", Units="cm"))
	float MapTerrainGridCell = 200.f;

	/** You are on an underground map floor (tunnels, caves) only with the ground at least this far above your feet. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Maps", meta=(ClampMin="0", Units="cm"))
	float MapUndergroundCover = 150.f;

	/** Markers and NPCs on another floor than the one shown are drawn this faint. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Maps", meta=(ClampMin="0", ClampMax="1"))
	float MapOtherFloorOpacity = 0.3f;

	/** Minimap: a vision cone in front of each NPC drawn, fading out toward its sight radius. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Maps", meta=(EditCondition="bMinimapShowNPCs"))
	bool bMinimapShowVisionCones = false;

	/** Minimap: marker kinds on the Interactables layer (hiding spots, distractions, containers, keycards, devices,
	 *  hazards). */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Maps")
	bool bMinimapShowInteractables = false;

	/** Pause map: NPCs and cameras, as on the minimap. Off: the pause map shows you, the VIP and retrieval points. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Maps")
	bool bPauseMapShowNPCs = false;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Maps", meta=(EditCondition="bPauseMapShowNPCs"))
	bool bPauseMapShowVisionCones = false;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Maps")
	bool bPauseMapShowInteractables = false;

	/** Pause map: your teammates (only when you have some). */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Maps")
	bool bPauseMapShowTeammates = true;

	/** Vision cone opacity at the NPC; it fades to nothing at the NPC's sight radius. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Maps", meta=(ClampMin="0", ClampMax="1"))
	float MapVisionConeOpacity = 0.35f;

	/** NPC diamond size on the minimap and the pause map (pixels, tip to tip). */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Maps", meta=(ClampMin="2"))
	float MinimapNPCSize = 9.f;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Maps", meta=(ClampMin="2"))
	float PauseMapNPCSize = 13.f;

	// ---- Watchers (spectating: watchers and dead players) ----
	/** Every spectator may free fly (key 3): dead players and everyone once the match is over, not only watchers. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Watchers")
	bool bSpectatorsCanFreeFly = true;

	/** Free fly goes through walls and objects (still inside the map's box). */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Watchers")
	bool bWatchersFlyThroughWalls = true;

	/** Free fly goes under the ground too (down to WatcherDepthBelowGround); off: never lower than just above the
	 *  surface under the camera. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Watchers")
	bool bWatchersFlyThroughTerrain = true;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Watchers", meta=(ClampMin="0", Units="cm", EditCondition="bWatchersFlyThroughTerrain"))
	float WatcherDepthBelowGround = 2500.f;

	/** Tab scans for watchers too (free fly and third-person player view). */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Watchers")
	bool bWatchersCanScan = true;

	/** Watchers see the players outlined through walls with their name: hidden, shown, or shown with N to hide them. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Watchers")
	EHitmenWatcherVisibility WatcherSeePlayers = EHitmenWatcherVisibility::ShownToggleable;

	/** Watchers see the other watchers (a glowing orb with their name): hidden, shown, or shown with B to hide them. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Watchers")
	EHitmenWatcherVisibility WatcherSeeWatchers = EHitmenWatcherVisibility::ShownToggleable;

	/** What a watcher looks at shows its info line (name and state: "Locker - Body inside", "Light - On"), no key. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Watchers")
	bool bWatchersSeeInteractableInfo = true;

	/** What a watcher looks at glows like the player's focus. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Watchers")
	bool bWatchersHighlightInteractables = true;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Watchers", meta=(ClampMin="100", Units="cm"))
	float WatcherFocusRange = 3000.f;

	/** Players see other players' names over their heads (in view, within PlayerNameTagRange). */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Watchers")
	bool bPlayersSeeNameTags = false;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Watchers", meta=(ClampMin="0", Units="cm", EditCondition="bPlayersSeeNameTags"))
	float PlayerNameTagRange = 4000.f;

	/** Players see the watchers (and dead players) flying around, as ghosts (WatcherGhost*) with their name. Off by
	 *  default: the living never see them. Watchers always see each other as orbs (WatcherSeeWatchers). */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Watchers")
	bool bPlayersSeeWatchers = false;

	/** The ghost players see (bPlayersSeeWatchers): this body, posed by WatcherGhostAnimation, in WatcherGhostMaterial
	 *  (vector "Color", scalar "Opacity": the additive flash material by default) tinted WatcherGhostColor. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Watchers", meta=(EditCondition="bPlayersSeeWatchers"))
	TSoftObjectPtr<USkeletalMesh> WatcherGhostMesh;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Watchers", meta=(EditCondition="bPlayersSeeWatchers"))
	TSoftObjectPtr<UAnimationAsset> WatcherGhostAnimation;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Watchers", meta=(EditCondition="bPlayersSeeWatchers"))
	TSoftObjectPtr<UMaterialInterface> WatcherGhostMaterial;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Watchers", meta=(EditCondition="bPlayersSeeWatchers"))
	FLinearColor WatcherGhostColor = FLinearColor(0.55f, 0.8f, 1.f, 0.35f);

	/** The dead (and watchers) can talk to the living. Off by default: the living never hear them; the dead hear
	 *  everyone and each other. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Watchers")
	bool bDeadCanTalkToLiving = false;

	/** With proximity chat on (lobby), a watcher's or dead player's voice comes from where it flies (heard by those
	 *  near it); off: heard everywhere at full volume by whoever may hear it. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Watchers")
	bool bWatcherProximityVoice = true;

	/** Proximity chat falloff (players' bodies without their own VoiceAttenuation, flying watchers). */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Watchers")
	TSoftObjectPtr<USoundAttenuation> VoiceAttenuation;

	/** Players see "WATCHED BY n PLAYERS" while watchers follow them in player view. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Watchers")
	bool bPlayersSeeWatchedIndicator = false;

	/** A watcher's view goes to the server this often while it moves (avatars, tags, the watched line). */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Watchers", meta=(ClampMin="1", ClampMax="30", Units="Hz"))
	float WatcherViewRate = 10.f;

	// ---- Combat ----
	/** A bullet or arrow in the head always kills (the multiplier no longer matters). */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Combat")
	bool bHeadshotKills = true;

	/** Also for NPC shots (off: guards would one-shot players through their aim error). */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Combat", meta=(EditCondition="bHeadshotKills"))
	bool bHeadshotKillsFromNPCs = false;

	// ---- Levels ----
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Levels")
	TSoftObjectPtr<UWorld> TitleLevel;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Levels")
	TSoftObjectPtr<UWorld> LobbyLevel;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Levels")
	TSoftObjectPtr<UWorld> GymLevel;

	// ---- Online ----
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Online", meta=(ClampMin="1", ClampMax="16"))
	int32 MaxPlayers = 8;

	/** Session search result cap. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Online", meta=(ClampMin="1"))
	int32 MaxSearchResults = 50;

	// ---- Debug ----
	/** Shows the debug button on the title screen. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Debug")
	bool bShowDebugButton = true;

	/** Allows cheat commands in Shipping builds for every game mode (keep off for releases). Each game mode also has
	 *  its own CheatAccess (the gym: always). */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Debug")
	bool bAllowCheatsInShipping = false;

	UHitmenMatchRules* LoadDefaultRules() const;
	UHitmenCatalog* LoadCatalog() const;
	UHitmenMapDefinition* LoadMap(int32 Index) const;
	int32 GetMapCount() const { return Maps.Num(); }
};
