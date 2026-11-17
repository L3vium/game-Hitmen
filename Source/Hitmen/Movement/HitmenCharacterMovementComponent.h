// Hitmen — predicted movement: sprint, crouch-slide, ledge grab / vault, ladders, ziplines, jetpack

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Data/HitmenAnimSet.h"
#include "HitmenCharacterMovementComponent.generated.h"

class IHitmenClimbable;

UENUM(BlueprintType)
enum class EHitmenCustomMovement : uint8
{
	None,
	Slide,
	Climb,
	Mantle,
	/** Hanging from a thin ledge (window ledges): shimmy left / right, climb up or drop. */
	Hang,
	/** A short burst at a fixed speed (dash ability), no gravity. */
	Dash
};

/** Which ways sprint works (Hitmen|Movement|Speed). */
UENUM(BlueprintType)
enum class EHitmenSprintDirections : uint8
{
	/** Only within 60 degrees of where you look. */
	ForwardOnly,
	/** Forward and straight sideways, never backward. */
	ForwardAndSides,
	/** Any direction, backward included. */
	AllDirections
};

/** What Space would do in front of the character (shown at the crosshair). */
UENUM(BlueprintType)
enum class EHitmenTraversalAction : uint8
{
	None,
	/** Low obstacle (up to VaultMaxHeight): over it in one motion. */
	Vault,
	/** Ledge (up to MantleMaxHeight) with room on top: climb and stand on it. */
	Climb,
	/** Thin wall too high to vault: climb up and drop on the far side. */
	ClimbOver,
	/** Out of a window over a drop: hang from the ledge under it. */
	Hang
};

/** A planned ledge grab / vault: cubic path from Start to Target. */
struct FHitmenMantlePlan
{
	EHitmenTraversalAction Action = EHitmenTraversalAction::None;
	FVector Start = FVector::ZeroVector;
	FVector ControlA = FVector::ZeroVector;
	FVector ControlB = FVector::ZeroVector;
	FVector Target = FVector::ZeroVector;
	float Duration = 0.4f;
	float LedgeHeight = 0.f;
	/** The path ends hanging from a ledge (facing -HangNormal) instead of standing. */
	bool bEndsInHang = false;
	FVector HangFace = FVector::ZeroVector;
	FVector HangNormal = FVector::ZeroVector;
	float HangLedgeZ = 0.f;
	float HangEdgeDistance = 0.f;
	/** A low opening (a window): the body passes crouched under its top (CeilingZ). */
	bool bLowPass = false;
	float CeilingZ = 0.f;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnHitmenTraversal, bool, bIsVault);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnHitmenTraversalMontage, EHitmenAnimMontage, Montage);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnHitmenMovementStateChanged, EHitmenCustomMovement, NewState);

/**
 * Custom modes run on both the owning client and the server from replicated inputs
 * (acceleration, crouch, jump, sprint flag), so they are client-predicted.
 */
UCLASS()
class HITMEN_API UHitmenCharacterMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

	friend class FSavedMove_Hitmen;

public:
	UHitmenCharacterMovementComponent();

	// ---- Events (cosmetic: anim, juice) ----
	UPROPERTY(BlueprintAssignable, Category="Hitmen|Movement")
	FOnHitmenTraversal OnMantleStarted;

	UPROPERTY(BlueprintAssignable, Category="Hitmen|Movement")
	FOnHitmenMovementStateChanged OnCustomMovementChanged;

	/** Owning client + server: climb enter, ladder top exit, zipline grab (anim-set montage). */
	UPROPERTY(BlueprintAssignable, Category="Hitmen|Movement")
	FOnHitmenTraversalMontage OnTraversalMontage;

	// ---- Speeds ----
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Speed", meta=(ClampMin="0", Units="cm/s"))
	float WalkSpeed = 420.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Speed", meta=(ClampMin="0", Units="cm/s"))
	float SprintSpeed = 720.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Speed", meta=(ClampMin="0", ClampMax="1"))
	float AimSpeedMultiplier = 0.65f;

	/** Which ways Shift sprints: forward only, forward and sideways, or any direction (backward and diagonals too). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Speed")
	EHitmenSprintDirections SprintDirections = EHitmenSprintDirections::AllDirections;

	// ---- Dash (Celeste-like: a short burst at a fixed speed, then a normal speed) ----
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Dash", meta=(ClampMin="0", Units="cm/s"))
	float DashSpeed = 3000.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Dash", meta=(ClampMin="0.02", Units="s"))
	float DashDuration = 0.12f;

	/** Speed kept at the end of the burst (it then brakes like a run). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Dash", meta=(ClampMin="0", Units="cm/s"))
	float DashExitSpeed = 700.f;

	/** One dash in the air between two landings (on the ground: as the ability's cooldown allows). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Dash")
	bool bAirDash = true;

	// ---- Ledges (players) ----
	/** Hitman-like stiff ledges: walking never goes over a drop deeper than StiffLedgeMaxDrop (you slide along the edge;
	 *  smaller steps down still walk off). Climbing down, ladders and gutters are unchanged. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Ledges")
	bool bStiffLedges = true;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Ledges", meta=(ClampMin="0", Units="cm", EditCondition="bStiffLedges"))
	float StiffLedgeMaxDrop = 120.f;

	/** A jump still leaves a stiff ledge; off: a ground jump toward such a drop goes straight up. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Ledges", meta=(EditCondition="bStiffLedges"))
	bool bCanJumpOffStiffLedges = true;

	// ---- Slide (momentum crouch) ----
	// Crouching while moving keeps the momentum in the direction you were going and brakes it down to crouch speed:
	// a short lunge from a walk, a slide from a sprint. Crouch + Shift slides at once from any pace (no ramp-up).

	/** Crouching while moving faster than crouch speed plus this carries the momentum (lunge / slide). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Slide", meta=(ClampMin="0", Units="cm/s"))
	float SlideMinSpeedAboveCrouch = 40.f;

	/** Boost along the velocity when crouching from a walk (a short lunge). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Slide", meta=(ClampMin="0", Units="cm/s"))
	float CrouchLungeImpulse = 110.f;

	/** Boost along the velocity when crouching from a sprint. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Slide", meta=(ClampMin="0", Units="cm/s"))
	float SprintSlideImpulse = 160.f;

	/** Crouch + Shift: the slide starts at least this fast, in the move direction, whatever the pace before. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Slide", meta=(ClampMin="0", Units="cm/s"))
	float CrouchSprintSlideSpeed = 820.f;

	/** Speed lost per second, proportional to speed (on top of SlideBrakingDeceleration). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Slide", meta=(ClampMin="0"))
	float SlideFriction = 0.3f;

	/** Constant part of the braking: with SlideFriction it gives ~0.35 s from a walk, ~0.7 s / 3.8 m from a sprint. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Slide", meta=(ClampMin="0"))
	float SlideBrakingDeceleration = 780.f;

	/** Safety stop (the braking normally ends the slide well before). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Slide", meta=(ClampMin="0", Units="s"))
	float SlideMaxDuration = 1.5f;

	/** No new boost (lunge, slide, crouch + Shift) for this long after one: a crouch then only carries momentum. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Slide", meta=(ClampMin="0", Units="s"))
	float SlideBoostCooldown = 0.9f;

	/** Left / right only bend the slide this fast; they never push it (no endless sideways slides). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Slide", meta=(ClampMin="0", Units="deg"))
	float SlideSteerRate = 60.f;

	// ---- Ledge grab / vault ----
	/** Max height above the feet of a ledge you can climb onto. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Mantle", meta=(ClampMin="0", Units="cm"))
	float MantleMaxHeight = 250.f;

	/** Obstacles up to this height can be vaulted over instead of climbed. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Mantle", meta=(ClampMin="0", Units="cm"))
	float VaultMaxHeight = 120.f;

	/** An open window's sill is vaulted up to this height (from the walkable ledge outside, the sill is ~121 cm up). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Mantle", meta=(ClampMin="0", Units="cm"))
	float WindowVaultMaxHeight = 135.f;

	/** Max thickness of a vaultable obstacle (window sills, low walls, crates). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Mantle", meta=(ClampMin="0", Units="cm"))
	float VaultMaxDepth = 90.f;

	/** Ignore steps lower than this (normal step-up handles them: MaxStepHeight is 55 cm). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Mantle", meta=(ClampMin="0", Units="cm"))
	float MantleMinHeight = 56.f;

	/** A wall top at least this deep is a block you climb onto (and walk along); thinner walls are climbed over. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Mantle", meta=(ClampMin="0", Units="cm"))
	float MinStandDepth = 40.f;

	/** Space counts this long after the press (grab a ledge or a ladder slightly late). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Mantle", meta=(ClampMin="0", Units="s"))
	float JumpInputBuffer = 0.25f;

	/** Right after grabbing a ladder, Space is ignored this long (a press just before or after the grab must not
	 *  jump straight off it). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Climb", meta=(ClampMin="0", Units="s"))
	float LadderJumpGraceTime = 0.35f;

	/** How far in front of the capsule a wall is searched. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Mantle", meta=(ClampMin="0", Units="cm"))
	float MantleReach = 76.f;

	/** Extra wall probes this far left and right of the centre: a ledge is caught a little to the side too. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Mantle", meta=(ClampMin="0", Units="cm"))
	float MantleSideProbeOffset = 25.f;

	/** Falling, a ledge down to this height above the feet is still grabbed (near the top of a jump). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Mantle", meta=(Units="cm"))
	float AirMantleMinHeight = -10.f;

	/** Rising (a jump just started), only a ledge at least this high above the feet is grabbed: a jump is never
	 *  turned into a climb onto a curb, a step or the floor it started from. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Mantle", meta=(Units="cm"))
	float AirMantleRisingMinHeight = 45.f;

	/** Ledges lower than this are climbed without the eye dip (a quick step-up keeps the view level). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Mantle", meta=(ClampMin="0", Units="cm"))
	float MantleNoDipHeight = 70.f;

	/** Probe depths past the wall face; several so thin walls (30 cm) and sills are found. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Mantle")
	TArray<float> MantleProbeDepths = { 8.f, 20.f, 35.f, 55.f };

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Mantle", meta=(ClampMin="0.05", Units="s"))
	float MantleDuration = 0.45f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Mantle", meta=(ClampMin="0.05", Units="s"))
	float VaultDuration = 0.4f;

	/** Climbing over a thin wall (up, over, down on the far side). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Mantle", meta=(ClampMin="0.05", Units="s"))
	float ClimbOverDuration = 0.75f;

	/** Clearance kept above a ledge / wall top while passing over it. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Mantle", meta=(ClampMin="0", Units="cm"))
	float MantleClearance = 18.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Mantle")
	bool bAllowAirMantle = true;

	/** A vault, climb-over or hang through an opening lower than a standing body (a window: lintel above the sill)
	 *  crouches on the way through, under the top, and stands up past it when there is room. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Mantle")
	bool bCrouchThroughLowOpenings = true;

	/** Clearance kept above a low opening's sill while passing through it crouched (instead of MantleClearance). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Mantle", meta=(ClampMin="0", Units="cm", EditCondition="bCrouchThroughLowOpenings"))
	float LowOpeningClearance = 6.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Mantle", meta=(ClampMin="0", Units="s"))
	float MantleCooldown = 0.35f;

	// ---- Hang (ledges under windows) ----
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Hang", meta=(ClampMin="0", Units="cm/s"))
	float HangShimmySpeed = 140.f;

	/** Shimmy speed with Shift held. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Hang", meta=(ClampMin="0", Units="cm/s"))
	float HangShimmyFastSpeed = 240.f;

	/** The capsule top sits this far below the ledge top (hands on the ledge, head below a window sill above it). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Hang", meta=(Units="cm"))
	float HangHeadBelowLedge = 8.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Hang", meta=(ClampMin="0.05", Units="s"))
	float HangClimbDuration = 0.6f;

	/** After dropping from a ledge, no new grab for this long. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Hang", meta=(ClampMin="0", Units="s"))
	float HangRegrabCooldown = 0.5f;

	// ---- Climb ----
	/** Push away from a ladder when jumping off. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Climb", meta=(ClampMin="0"))
	float ClimbJumpOffSpeed = 350.f;

	/** Jumping off a ladder / gutter with left or right held: a hop along the wall (a ledge beside it is caught by the
	 *  air grab, not overshot). Speeds along the wall, away from it and up. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Climb", meta=(ClampMin="0", Units="cm/s"))
	float ClimbSideJumpSpeed = 260.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Climb", meta=(ClampMin="0", Units="cm/s"))
	float ClimbSideJumpOut = 90.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Climb", meta=(ClampMin="0", Units="cm/s"))
	float ClimbSideJumpUp = 300.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Climb", meta=(ClampMin="0", Units="s"))
	float ClimbReattachCooldown = 0.5f;

	/** Zipline: capsule hangs this far below the cable. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Climb", meta=(ClampMin="0", Units="cm"))
	float ZiplineHangOffset = 110.f;

	/** Pull-up over the top of a ladder / gutter / pipe (no snap). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Climb", meta=(ClampMin="0.05", Units="s"))
	float LadderExitDuration = 0.55f;

	/** Zipline rides start slow and accelerate to the cable speed over this time. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Climb", meta=(ClampMin="0", Units="s"))
	float ZiplineAccelerationTime = 0.25f;

	// ---- Jumps ----
	/** Jumps after the first one (double jump) launch this much higher. Set by the double jump ability. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Movement|Jump", meta=(ClampMin="0"))
	float ExtraJumpMultiplier = 1.f;

	// ---- State API ----
	UFUNCTION(BlueprintCallable, Category="Hitmen|Movement")
	void SetSprinting(bool bSprint) { bWantsToSprint = bSprint; }

	/** Owning client (predicted, sent in the saved moves): dash now, toward the move input (or the view). */
	void RequestDash() { bWantsDash = true; }

	UFUNCTION(BlueprintPure, Category="Hitmen|Movement|Dash")
	bool IsDashing() const { return IsCustomMode(EHitmenCustomMovement::Dash); }

	/** QA (console HitmenTraverse): plans and starts a vault / climb toward Forward now. */
	bool DebugTryMantle(const FVector& Forward);

	UFUNCTION(BlueprintPure, Category="Hitmen|Movement")
	bool IsSprinting() const;

	UFUNCTION(BlueprintPure, Category="Hitmen|Movement")
	bool IsCustomMode(EHitmenCustomMovement Mode) const;

	UFUNCTION(BlueprintPure, Category="Hitmen|Movement")
	EHitmenCustomMovement GetCustomMovement() const;

	UFUNCTION(BlueprintPure, Category="Hitmen|Movement")
	bool IsSliding() const { return IsCustomMode(EHitmenCustomMovement::Slide); }

	/** 0..1 strength of the current slide (its entry speed against a crouch + Shift slide); 0 when not sliding. */
	UFUNCTION(BlueprintPure, Category="Hitmen|Movement")
	float GetSlideStrength() const;

	/** Height above the feet of the ledge being climbed (0 when not mantling). */
	UFUNCTION(BlueprintPure, Category="Hitmen|Movement")
	float GetMantleLedgeHeight() const { return IsMantling() ? MantleLedgeHeight : 0.f; }

	UFUNCTION(BlueprintPure, Category="Hitmen|Movement")
	bool IsClimbing() const { return IsCustomMode(EHitmenCustomMovement::Climb); }

	UFUNCTION(BlueprintPure, Category="Hitmen|Movement")
	bool IsMantling() const { return IsCustomMode(EHitmenCustomMovement::Mantle); }

	UFUNCTION(BlueprintPure, Category="Hitmen|Movement")
	bool IsHanging() const { return IsCustomMode(EHitmenCustomMovement::Hang); }

	/** Passing crouched through a low opening (a window) right now. */
	UFUNCTION(BlueprintPure, Category="Hitmen|Movement")
	bool IsLowOpeningPass() const { return IsMantling() && bMantleLowPass; }

	/** World height of the low opening's top (the lintel) while passing through it. */
	float GetLowOpeningCeilingZ() const { return MantleCeilingZ; }

	/** Hook end: climbs the ledge in front (Forward) if there is one. */
	bool TryAutoMantle(const FVector& Forward);

	/** Climb axis speed for the animation (-1 down .. 1 up). */
	UFUNCTION(BlueprintPure, Category="Hitmen|Movement")
	float GetClimbAxisInput() const { return ClimbAxisInput; }

	UFUNCTION(BlueprintPure, Category="Hitmen|Movement")
	AActor* GetClimbTarget() const { return ClimbTarget.Get(); }

	/** Server-side flag mirroring the owning player's "climb relative to camera" option. */
	void SetClimbRelativeToCamera(bool bRelative) { bClimbRelativeToCamera = bRelative; }

	/** Forces leaving a climb (teleports, deaths, abilities). */
	void StopClimbing(bool bJumpOff);

	/** What Space would do right now in front of the character (crosshair hint). */
	UFUNCTION(BlueprintPure, Category="Hitmen|Movement")
	EHitmenTraversalAction QueryTraversalAction() const;

	/** 0..1 progress of the current ledge grab / vault (0 when not mantling). */
	UFUNCTION(BlueprintPure, Category="Hitmen|Movement")
	float GetMantleAlpha() const;

	/**
	 * Owning client and server (F on a zipline): rides the cable to its end on its own.
	 * Direction +1 = toward the cable end, -1 = toward its start.
	 */
	void StartZiplineRide(AActor* ZiplineActor, float Direction);

	UFUNCTION(BlueprintPure, Category="Hitmen|Movement")
	bool IsZiplining() const;

	// ---- Jetpack (client-predicted: the thrust wish travels in the saved move flags) ----
	/**
	 * Enables the jetpack with the equipping ability's tunables (server and every client).
	 * Disabled: thrust is ignored and fuel stops simulating.
	 */
	void ConfigureJetpack(bool bEnabled, float InMaxFuel, float InFuelRechargePerSecond, float InLiftSpeed, float InLiftInterpSpeed);

	/** Owning client (and listen-server host): hold / release the thrust. */
	UFUNCTION(BlueprintCallable, Category="Hitmen|Movement|Jetpack")
	void SetJetpackThrust(bool bThrust) { bWantsJetpackThrust = bThrust; }

	UFUNCTION(BlueprintPure, Category="Hitmen|Movement|Jetpack")
	bool IsJetpackEnabled() const { return bJetpackEnabled; }

	UFUNCTION(BlueprintPure, Category="Hitmen|Movement|Jetpack")
	bool WantsJetpackThrust() const { return bWantsJetpackThrust; }

	/** Thrust actually applied this move (held, enabled, fuel left, not climbing / mantling). */
	UFUNCTION(BlueprintPure, Category="Hitmen|Movement|Jetpack")
	bool IsJetpackThrusting() const;

	/** Predicted fuel in seconds of thrust (authoritative on the server). */
	UFUNCTION(BlueprintPure, Category="Hitmen|Movement|Jetpack")
	float GetJetpackFuel() const { return JetpackFuel; }

	UFUNCTION(BlueprintPure, Category="Hitmen|Movement|Jetpack")
	float GetJetpackFuelNormalized() const { return JetpackMaxFuel > 0.f ? JetpackFuel / JetpackMaxFuel : 0.f; }

	/** Owning client: adopt the server's fuel when the prediction drifted. */
	void ReconcileJetpackFuel(float ServerFuel, float Tolerance);

	// UCharacterMovementComponent
	virtual float GetMaxSpeed() const override;
	virtual float GetMaxBrakingDeceleration() const override;
	virtual bool IsMovingOnGround() const override;
	virtual bool CanAttemptJump() const override;
	virtual void UpdateCharacterStateBeforeMovement(float DeltaSeconds) override;
	virtual bool CanCrouchInCurrentState() const override;
	virtual void UpdateFromCompressedFlags(uint8 Flags) override;
	virtual class FNetworkPredictionData_Client* GetPredictionData_Client() const override;
	virtual void OnMovementModeChanged(EMovementMode PreviousMovementMode, uint8 PreviousCustomMode) override;
	virtual bool DoJump(bool bReplayingMoves, float DeltaTime) override;
	virtual bool CanWalkOffLedges() const override;
	/** Ground within StiffLedgeMaxDrop under Location (the capsule centre)? */
	bool HasGroundWithinStiffDrop(const FVector& Location) const;
	bool UsesStiffLedges() const;

protected:
	virtual void PhysCustom(float DeltaTime, int32 Iterations) override;

	void PhysSlide(float DeltaTime, int32 Iterations);
	void PhysClimb(float DeltaTime, int32 Iterations);
	void PhysMantle(float DeltaTime, int32 Iterations);
	void PhysHang(float DeltaTime, int32 Iterations);
	void PhysDash(float DeltaTime, int32 Iterations);
	void StartDash();

	/** A thin ledge in front of a wall face: its top near NearZ and how far it sticks out (false = none). */
	bool FindHangLedge(const FVector& WallFace, const FVector& WallNormal, float NearZ, float& OutLedgeZ, float& OutEdgeDistance) const;
	/** The wall face under a ledge, seen from Location (false = no wall). */
	bool FindHangWall(const FVector& Location, const FVector& TowardWall, float LedgeZ, FVector& OutFace, FVector& OutNormal) const;
	/** Capsule centre hanging from LedgeZ in front of a wall face. */
	FVector GetHangLocation(const FVector& WallFace, const FVector& WallNormal, float LedgeZ, float EdgeDistance) const;
	/** In the air with Space: a thin ledge at hand height in front (no floor right under it) -> hang. */
	bool TryStartHang();
	void StartHang(const FVector& WallFace, const FVector& WallNormal, float LedgeZ, float EdgeDistance);
	void StopHang(bool bDrop);
	/** Space while hanging: into an open window above the ledge, else onto the ledge top if there is room. */
	bool PlanHangClimb(FHitmenMantlePlan& OutPlan) const;

	/** Momentum crouch / crouch + Shift slide, run before Super crouches (owning client and server). */
	void UpdateSlideStart(float DeltaSeconds);
	void StartSlide(const FVector& Direction, float EntrySpeed);
	void EndSlide();
	bool GetSlideSurface(FHitResult& OutHit) const;

	bool TryStartMantle();
	/** Computes the ledge grab / vault in front (Forward = move intent). Const: also used for the hint. */
	bool PlanMantle(const FVector& Forward, FHitmenMantlePlan& OutPlan) const;
	void StartMantlePlan(const FHitmenMantlePlan& Plan);
	void StartLadderExit(const IHitmenClimbable& Climbable);
	void FinishMantle();

	/** Thrust and fuel step, run per move on the owning client and the server. */
	void UpdateJetpack(float DeltaSeconds);

	AActor* FindClimbableActor() const;
	bool ShouldGrabClimbable(const IHitmenClimbable& Climbable, bool& bOutFromTop) const;
	void StartClimb(AActor* ClimbableActor, bool bFromTop);
	float ProjectOnClimbAxis(const FVector& Location, const IHitmenClimbable& Climbable) const;
	FVector GetClimbLocation(float Alpha, const IHitmenClimbable& Climbable) const;

	/** Owner-provided multiplier (carry, status effects, aim). */
	float GetOwnerSpeedMultiplier() const;
	float GetTimeSeconds() const;

	bool bWantsToSprint = false;
	bool bClimbRelativeToCamera = true;

	// Dash state (saved with moves)
	bool bWantsDash = false;
	float DashTimeLeft = 0.f;
	FVector DashDirection = FVector::ForwardVector;
	bool bAirDashUsed = false;

	// Jetpack state (tunables come from the equipped ability)
	bool bWantsJetpackThrust = false;
	bool bJetpackEnabled = false;
	float JetpackFuel = 0.f;
	float JetpackMaxFuel = 0.f;
	float JetpackFuelRechargePerSecond = 0.f;
	float JetpackLiftSpeed = 0.f;
	float JetpackLiftInterpSpeed = 0.f;

	// Slide state (saved with moves: replays and the server reach the same slide)
	/** Seconds into the current slide. */
	float SlideElapsed = 0.f;
	/** A slide ended: crouch must be released before the next crouch slide (no chained slides with Ctrl held). */
	bool bSlideNeedsCrouchRelease = false;
	/** A crouch + Shift slide started: Shift must be released before the next one. */
	bool bSprintSlideNeedsRelease = false;
	/** Seconds before the next boost (counted down per move, so client and server agree). */
	float SlideBoostCooldownLeft = 0.f;
	/** Speed when the slide started: slopes never push it faster. */
	float SlideEntrySpeed = 0.f;

	// Hang state
	FVector HangNormal = FVector::ZeroVector;
	float HangLedgeZ = 0.f;
	float HangEdgeDistance = 0.f;
	float LastHangReleaseTime = -100.f;

	// Mantle state
	FVector MantleStart = FVector::ZeroVector;
	FVector MantleControlA = FVector::ZeroVector;
	FVector MantleControlB = FVector::ZeroVector;
	FVector MantleTarget = FVector::ZeroVector;
	EHitmenTraversalAction MantleAction = EHitmenTraversalAction::None;
	bool bMantleFromClimb = false;
	float MantleElapsed = 0.f;
	float MantleTotal = 0.f;
	float MantleLedgeHeight = 0.f;
	bool bMantleIsVault = false;
	float LastMantleTime = -100.f;
	/** The running mantle ends hanging (vault out of a window). */
	bool bMantleEndsInHang = false;
	/** The running mantle passes crouched through a low opening; the crouch wish to restore after it. */
	bool bMantleLowPass = false;
	bool bLowPassRestoreCrouch = false;
	float MantleCeilingZ = 0.f;
	FVector MantleHangNormal = FVector::ZeroVector;
	FVector MantleHangFace = FVector::ZeroVector;
	float MantleHangLedgeZ = 0.f;
	float MantleHangEdge = 0.f;

	// Climb state
	TWeakObjectPtr<AActor> ClimbTarget;
	float ClimbAlpha = 0.f;
	float ClimbAxisInput = 0.f;
	/** Got on a ladder from its top: any move input climbs down until the keys are released. */
	bool bClimbDownLatch = false;
	float LastClimbExitTime = -100.f;
	float ClimbStartTime = -100.f;
	/** The ladder just left: only it waits for the reattach cooldown. */
	TWeakObjectPtr<AActor> LastClimbExitActor;
	float LastJumpPressTime = -100.f;
	bool bPrevPressedJump = false;

	// Zipline ride state (auto ride toward ZiplineDirection)
	float ZiplineDirection = 1.f;
	float ZiplineRideTime = 0.f;
};

/** Saved move carrying the sprint and jetpack flags (and the fuel at move start) for prediction / replay. */
class FSavedMove_Hitmen : public FSavedMove_Character
{
public:
	typedef FSavedMove_Character Super;

	uint8 bSavedWantsToSprint : 1;
	uint8 bSavedWantsJetpackThrust : 1;
	float SavedJetpackFuel = 0.f;
	float SavedSlideElapsed = 0.f;
	float SavedSlideEntrySpeed = 0.f;
	float SavedSlideBoostCooldownLeft = 0.f;
	uint8 bSavedSlideNeedsCrouchRelease : 1;
	uint8 bSavedSprintSlideNeedsRelease : 1;
	uint8 bSavedWantsDash : 1;
	uint8 bSavedAirDashUsed : 1;
	float SavedDashTimeLeft = 0.f;
	FVector SavedDashDirection = FVector::ForwardVector;

	virtual void Clear() override;
	virtual uint8 GetCompressedFlags() const override;
	virtual bool CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* InCharacter, float MaxDelta) const override;
	virtual void CombineWith(const FSavedMove_Character* OldMove, ACharacter* InCharacter, APlayerController* PC, const FVector& OldStartLocation) override;
	virtual void SetMoveFor(ACharacter* C, float InDeltaTime, FVector const& NewAccel, FNetworkPredictionData_Client_Character& ClientData) override;
	virtual void PrepMoveFor(ACharacter* C) override;
};

class FNetworkPredictionData_Client_Hitmen : public FNetworkPredictionData_Client_Character
{
public:
	typedef FNetworkPredictionData_Client_Character Super;

	explicit FNetworkPredictionData_Client_Hitmen(const UCharacterMovementComponent& ClientMovement)
		: Super(ClientMovement)
	{
	}

	virtual FSavedMovePtr AllocateNewMove() override;
};
