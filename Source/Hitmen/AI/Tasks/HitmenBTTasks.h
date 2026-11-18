// Hitmen — C++ behavior tree tasks used by BT_NPC and its subtrees

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BehaviorTree/Tasks/BTTask_BlackboardBase.h"
#include "Core/HitmenTypes.h"
#include "HitmenBTTasks.generated.h"

/** "Hm?": turns to face what it heard / saw (InvestigateLocation) and pauses, before walking over (Hitman). */
UCLASS(meta=(DisplayName="Hitmen Turn To Noise"))
class HITMEN_API UBTTask_HitmenTurnToNoise : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTTask_HitmenTurnToNoise();
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual void TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;
	virtual void OnTaskFinished(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTNodeResult::Type TaskResult) override;
	virtual uint16 GetInstanceMemorySize() const override { return sizeof(float); }

protected:
	/** Seconds facing the sound before moving. */
	UPROPERTY(EditAnywhere, Category="Hitmen", meta=(ClampMin="0", Units="s"))
	float TurnTime = 1.f;
};

/** Claims MoveLocation (the EQS pick) so other searching guards go elsewhere. */
UCLASS(meta=(DisplayName="Hitmen Claim Search Spot"))
class HITMEN_API UBTTask_HitmenClaimSearchSpot : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTTask_HitmenClaimSearchSpot();
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
};

/** Picks up the body in DisposeBody (the guard must be next to it). */
UCLASS(meta=(DisplayName="Hitmen Pick Up Body"))
class HITMEN_API UBTTask_HitmenPickUpBody : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTTask_HitmenPickUpBody();
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
};

/** Stows the carried body in DisposeContainer (drops it there when it is full); the disposal is over. */
UCLASS(meta=(DisplayName="Hitmen Stow Body"))
class HITMEN_API UBTTask_HitmenStowBody : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTTask_HitmenStowBody();
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
};

/** Next patrol point (or a random spot around home) into MoveLocation + WaitTime. */
UCLASS(meta=(DisplayName="Hitmen Find Patrol Point"))
class HITMEN_API UBTTask_HitmenFindPatrolPoint : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTTask_HitmenFindPatrolPoint();
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;

protected:
	/** Wander radius around home when the NPC has no route (0 = stand guard). */
	UPROPERTY(EditAnywhere, Category="Hitmen", meta=(ClampMin="0"))
	float WanderRadius = 0.f;

	UPROPERTY(EditAnywhere, Category="Hitmen", meta=(ClampMin="0"))
	float DefaultWaitTime = 4.f;

	/** Farther than this from the point it was heading to, an interrupted patroller resumes that point. */
	UPROPERTY(EditAnywhere, Category="Hitmen", meta=(ClampMin="0", Units="cm"))
	float ResumeDistance = 200.f;
};

/** Turns a stationary NPC back to the direction it was placed facing. */
UCLASS(meta=(DisplayName="Hitmen Face Post"))
class HITMEN_API UBTTask_HitmenFacePost : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTTask_HitmenFacePost();
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual void TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;

protected:
	UPROPERTY(EditAnywhere, Category="Hitmen", meta=(ClampMin="1", Units="deg"))
	float TurnSpeedDegrees = 180.f;

	UPROPERTY(EditAnywhere, Category="Hitmen", meta=(ClampMin="0", Units="deg"))
	float Tolerance = 3.f;
};

/** Shoots at TargetActor for a burst while it is visible. */
UCLASS(meta=(DisplayName="Hitmen Shoot Target"))
class HITMEN_API UBTTask_HitmenShoot : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTTask_HitmenShoot();
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual void TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;
	virtual uint16 GetInstanceMemorySize() const override { return sizeof(float); }
	virtual void OnTaskFinished(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTNodeResult::Type TaskResult) override;

protected:
	UPROPERTY(EditAnywhere, Category="Hitmen", meta=(ClampMin="0"))
	float BurstDuration = 1.5f;

	/** Aim at the chest rather than the pivot. */
	UPROPERTY(EditAnywhere, Category="Hitmen")
	float AimHeightOffset = 40.f;

	/** Aim error of a charmed player shooting with its own weapon (NPCs use the difficulty's). */
	UPROPERTY(EditAnywhere, Category="Hitmen", meta=(ClampMin="0", Units="deg"))
	float CharmedAimErrorDegrees = 4.f;
};

/** Picks a flank / encircle slot around the target into MoveLocation. */
UCLASS(meta=(DisplayName="Hitmen Find Flank Position"))
class HITMEN_API UBTTask_HitmenFindFlankPosition : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTTask_HitmenFindFlankPosition();
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;

protected:
	/** Used when the pawn has no shooting range (charmed players). */
	UPROPERTY(EditAnywhere, Category="Hitmen", meta=(ClampMin="0"))
	float PreferredDistance = 700.f;

	UPROPERTY(EditAnywhere, Category="Hitmen", meta=(ClampMin="0"))
	float SniperDistance = 2500.f;

	/** Closing in: stop this deep inside the shooting range (0.7 = 70 % of it). */
	UPROPERTY(EditAnywhere, Category="Hitmen", meta=(ClampMin="0.1", ClampMax="1"))
	float ApproachRangeFraction = 0.7f;

	/** Never walk closer than this to the target. */
	UPROPERTY(EditAnywhere, Category="Hitmen", meta=(ClampMin="0", Units="cm"))
	float MinApproachDistance = 400.f;
};

/**
 * Picks the next place to search into MoveLocation (C++ search scoring, no EQS asset):
 * candidates are hiding spots (lockers, tall grass, tagged props) and reachable navmesh points
 * around the last known position. Each is scored by proximity to that position, being out of
 * sight from it and from the NPC, being a hiding spot, and not already searched by any NPC
 * (spots are claimed through the AI subsystem). BT_Search loops it with a look-around per spot.
 */
UCLASS(meta=(DisplayName="Hitmen Find Search Point"))
class HITMEN_API UBTTask_HitmenFindSearchPoint : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTTask_HitmenFindSearchPoint();
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;

protected:
	UPROPERTY(EditAnywhere, Category="Hitmen", meta=(ClampMin="0", Units="cm"))
	float SearchRadius = 1200.f;

	/** Investigate the noise / body location instead of the last seen location. */
	UPROPERTY(EditAnywhere, Category="Hitmen")
	bool bUseInvestigateLocation = false;

	/** Random reachable navmesh points sampled around the center. */
	UPROPERTY(EditAnywhere, Category="Hitmen|Search", meta=(ClampMin="0", ClampMax="32"))
	int32 NavCandidateCount = 10;

	/** Hiding spots considered at most (nearest first). */
	UPROPERTY(EditAnywhere, Category="Hitmen|Search", meta=(ClampMin="0", ClampMax="32"))
	int32 MaxHidingSpotCandidates = 6;

	/** Where to stand in front of a hiding spot (along its forward axis). */
	UPROPERTY(EditAnywhere, Category="Hitmen|Search", meta=(ClampMin="0", Units="cm"))
	float HidingSpotStandOff = 100.f;

	/** Horizontal tolerance when snapping a hiding spot to the navmesh. */
	UPROPERTY(EditAnywhere, Category="Hitmen|Search", meta=(ClampMin="0", Units="cm"))
	float NavProjectionRadius = 250.f;

	/** Spots closer than this to the NPC are not worth walking to (unless hiding spots). */
	UPROPERTY(EditAnywhere, Category="Hitmen|Search", meta=(ClampMin="0", Units="cm"))
	float MinStepDistance = 250.f;

	/** Score for being close to the center (1 at the center, 0 at SearchRadius). */
	UPROPERTY(EditAnywhere, Category="Hitmen|Search|Weights", meta=(ClampMin="0"))
	float ProximityWeight = 1.f;

	/** Score for being out of line of sight from the last known position (where you could have gone). */
	UPROPERTY(EditAnywhere, Category="Hitmen|Search|Weights", meta=(ClampMin="0"))
	float HiddenFromLastKnownWeight = 1.f;

	/** Score for being out of the NPC's current view (no need to walk where it already sees). */
	UPROPERTY(EditAnywhere, Category="Hitmen|Search|Weights", meta=(ClampMin="0"))
	float HiddenFromSelfWeight = 0.75f;

	/** Score for lockers, tall grass and tagged hiding spots. */
	UPROPERTY(EditAnywhere, Category="Hitmen|Search|Weights", meta=(ClampMin="0"))
	float HidingSpotWeight = 1.5f;

	/** Penalty for a spot already searched by any NPC (claims expire, see the match rules). */
	UPROPERTY(EditAnywhere, Category="Hitmen|Search|Weights", meta=(ClampMin="0"))
	float ClaimedPenalty = 3.f;

	/** Penalty for a spot too close to the NPC (see MinStepDistance). */
	UPROPERTY(EditAnywhere, Category="Hitmen|Search|Weights", meta=(ClampMin="0"))
	float TooClosePenalty = 2.f;

	/** Random spread so several searchers do not walk the same pattern. */
	UPROPERTY(EditAnywhere, Category="Hitmen|Search|Weights", meta=(ClampMin="0"))
	float RandomWeight = 0.25f;
};

/**
 * Cover (Hitman): a reachable point near the guard, inside its shooting range, that hides a crouched guard from the
 * target but lets it shoot standing. Fails (the guard stays) when it is already in good cover or none is found.
 */
UCLASS(meta=(DisplayName="Hitmen Find Cover"))
class HITMEN_API UBTTask_HitmenFindCover : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTTask_HitmenFindCover();
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;

protected:
	UPROPERTY(EditAnywhere, Category="Hitmen", meta=(ClampMin="0", Units="cm"))
	float SearchRadius = 800.f;

	UPROPERTY(EditAnywhere, Category="Hitmen", meta=(ClampMin="1", ClampMax="64"))
	int32 CandidateCount = 16;

	/** Above the floor: must be hidden from the target (the top of a crouched body; cover is 115 cm). */
	UPROPERTY(EditAnywhere, Category="Hitmen", meta=(ClampMin="0", Units="cm"))
	float CrouchedHeight = 108.f;

	/** Above the floor: must see the target (a standing guard's eyes). */
	UPROPERTY(EditAnywhere, Category="Hitmen", meta=(ClampMin="0", Units="cm"))
	float StandingHeight = 165.f;

	/** Never take cover closer than this to the target. */
	UPROPERTY(EditAnywhere, Category="Hitmen", meta=(ClampMin="0", Units="cm"))
	float MinTargetDistance = 400.f;

	/** A ray from the target that hits an obstacle near the guard gives a candidate this far behind the hit. */
	UPROPERTY(EditAnywhere, Category="Hitmen", meta=(ClampMin="0", Units="cm"))
	float CoverStandOff = 70.f;

	/** Hide from an unseen threat (LastKnownLocation) instead of a visible target: no weapon or shooting line needed,
	 *  out of the shooting range is fine (panic, shot at by someone it cannot see). */
	UPROPERTY(EditAnywhere, Category="Hitmen")
	bool bHideFromLastKnown = false;

	/** Cover slots (barriers, low blocks tagged HitmenCover) are looked for this far; out of range, the guard advances
	 *  to one nearer its target. */
	UPROPERTY(EditAnywhere, Category="Hitmen", meta=(ClampMin="0", Units="cm"))
	float SlotSearchRadius = 1500.f;

	/** At most this many nearest slots get a path test. */
	UPROPERTY(EditAnywhere, Category="Hitmen", meta=(ClampMin="1", ClampMax="32"))
	int32 SlotPathTests = 6;

	/** A slot whose path is longer than its straight distance times this is skipped (the cover is around a wall). */
	UPROPERTY(EditAnywhere, Category="Hitmen", meta=(ClampMin="1"))
	float MaxPathDetour = 1.8f;

	/** Picks the best free cover slot that hides from ThreatEye; INDEX_NONE when none. */
	int32 FindCoverSlot(class AHitmenNPC* NPC, const FVector& ThreatEye, const AActor* Threat, const FVector& ThreatLocation, bool bNeedShootingLine) const;

	bool IsCoverFrom(const UWorld* World, const FVector& ThreatEye, const FVector& Floor, const AActor* Threat, const AActor* Self) const;
	EBTNodeResult::Type FindHidingSpot(UBehaviorTreeComponent& OwnerComp) const;
};

/** Crouches behind cover facing the unseen threat (LastKnownLocation) while the alert component says to hide. */
UCLASS(meta=(DisplayName="Hitmen Hold Cover"))
class HITMEN_API UBTTask_HitmenHoldCover : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTTask_HitmenHoldCover();
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual void TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;
	virtual void OnTaskFinished(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTNodeResult::Type TaskResult) override;
};

/**
 * VIP evacuation (Hitman): the nearest AHitmenVIPSafeSpot away from the threat, or (none placed) a reachable point far
 * from the threat and out of its sight, into MoveLocation. The nearest armed guards are sent to the spot as escorts.
 */
UCLASS(meta=(DisplayName="Hitmen Find Safe Spot"))
class HITMEN_API UBTTask_HitmenFindSafeSpot : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTTask_HitmenFindSafeSpot();
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;

protected:
	UPROPERTY(EditAnywhere, Category="Hitmen", meta=(ClampMin="0", Units="cm"))
	float FleeRadius = 2500.f;

	UPROPERTY(EditAnywhere, Category="Hitmen", meta=(ClampMin="1", ClampMax="64"))
	int32 FleeCandidateCount = 16;

	/** Guards sent along with the VIP. */
	UPROPERTY(EditAnywhere, Category="Hitmen", meta=(ClampMin="0"))
	int32 EscortCount = 2;

	UPROPERTY(EditAnywhere, Category="Hitmen", meta=(ClampMin="0", Units="cm"))
	float EscortRadius = 3000.f;

	/** Escorts are not called again before this. */
	UPROPERTY(EditAnywhere, Category="Hitmen", meta=(ClampMin="0", Units="s"))
	float EscortCallInterval = 20.f;
};

/** Channels a reinforcement call; interrupted if the NPC takes damage. */
UCLASS(meta=(DisplayName="Hitmen Call Reinforcements"))
class HITMEN_API UBTTask_HitmenCallReinforcements : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTTask_HitmenCallReinforcements();
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual void TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;
	virtual EBTNodeResult::Type AbortTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual uint16 GetInstanceMemorySize() const override { return sizeof(float) * 2; }
};

/** Looks around for a while (montage from the anim set + slow rotation). */
UCLASS(meta=(DisplayName="Hitmen Look Around"))
class HITMEN_API UBTTask_HitmenLookAround : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTTask_HitmenLookAround();
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual void TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;
	virtual uint16 GetInstanceMemorySize() const override { return sizeof(float); }

protected:
	UPROPERTY(EditAnywhere, Category="Hitmen", meta=(ClampMin="0"))
	float Duration = 3.f;

	UPROPERTY(EditAnywhere, Category="Hitmen")
	float TurnSpeedDegrees = 60.f;
};

/** Uses the UseActor of the current patrol point (IHitmenNPCUsable). */
UCLASS(meta=(DisplayName="Hitmen Use Smart Actor"))
class HITMEN_API UBTTask_HitmenUseActor : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTTask_HitmenUseActor();
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual void TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;
	virtual uint16 GetInstanceMemorySize() const override { return sizeof(float); }
};

/** Sets the alert state (e.g. back to Unaware after an investigation). */
UCLASS(meta=(DisplayName="Hitmen Set Alert State"))
class HITMEN_API UBTTask_HitmenSetAlertState : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTTask_HitmenSetAlertState();
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;

protected:
	UPROPERTY(EditAnywhere, Category="Hitmen")
	EHitmenAlertState NewState = EHitmenAlertState::Unaware;
};
