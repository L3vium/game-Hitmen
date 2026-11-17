// Hitmen — behavior tree tasks

#include "AI/Tasks/HitmenBTTasks.h"
#include "AI/HitmenCoverSubsystem.h"
#include "Hitmen.h"
#include "Components/HitmenBodyCarryComponent.h"
#include "World/Interactables/HitmenHidingSpot.h"
#include "AI/HitmenAlertComponent.h"
#include "AI/HitmenAIController.h"
#include "AI/HitmenAISubsystem.h"
#include "AI/HitmenPatrolRoute.h"
#include "AI/HitmenGuardGroup.h"
#include "AI/HitmenVIPSafeSpot.h"
#include "EngineUtils.h"
#include "Characters/HitmenNPC.h"
#include "Characters/HitmenCharacterBase.h"
#include "Inventory/HitmenInventoryComponent.h"
#include "Weapons/HitmenWeaponBase.h"
#include "Components/HitmenMeleeComponent.h"
#include "Core/HitmenInterfaces.h"
#include "Data/HitmenAnimSet.h"
#include "Data/HitmenMatchRules.h"
#include "Framework/HitmenGameModeBase.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "GameFramework/Character.h"
#include "Components/CapsuleComponent.h"
#include "NavigationSystem.h"
#include "Animation/AnimInstance.h"
#include "Engine/World.h"

namespace
{
	UHitmenAlertComponent* GetAlert(UBehaviorTreeComponent& OwnerComp)
	{
		const AHitmenAIController* AI = Cast<AHitmenAIController>(OwnerComp.GetAIOwner());
		return AI ? AI->GetAlert() : nullptr;
	}

	bool RandomReachablePoint(const UWorld* World, const FVector& Origin, float Radius, FVector& OutPoint)
	{
		const UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
		FNavLocation Result;
		if (Nav && Nav->GetRandomReachablePointInRadius(Origin, Radius, Result))
		{
			OutPoint = Result.Location;
			return true;
		}
		return false;
	}
}

// ---------------------------------------------------------------------------------------------
// Patrol
// ---------------------------------------------------------------------------------------------

UBTTask_HitmenFacePost::UBTTask_HitmenFacePost()
{
	NodeName = TEXT("Face Post");
	bNotifyTick = true;
}

EBTNodeResult::Type UBTTask_HitmenFacePost::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	const AHitmenNPC* NPC = Cast<AHitmenNPC>(OwnerComp.GetAIOwner() ? OwnerComp.GetAIOwner()->GetPawn() : nullptr);
	if (!NPC)
	{
		return EBTNodeResult::Failed;
	}
	OwnerComp.GetAIOwner()->ClearFocus(EAIFocusPriority::Gameplay);
	return EBTNodeResult::InProgress;
}

void UBTTask_HitmenFacePost::TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	AHitmenNPC* NPC = Cast<AHitmenNPC>(OwnerComp.GetAIOwner() ? OwnerComp.GetAIOwner()->GetPawn() : nullptr);
	if (!NPC)
	{
		FinishLatentTask(OwnerComp, EBTNodeResult::Failed);
		return;
	}
	const float Current = NPC->GetActorRotation().Yaw;
	const float Wanted = NPC->GetPostRotation().Yaw;
	const float Delta = FMath::FindDeltaAngleDegrees(Current, Wanted);
	if (FMath::Abs(Delta) <= Tolerance)
	{
		NPC->SetActorRotation(NPC->GetPostRotation());
		OwnerComp.GetAIOwner()->SetControlRotation(NPC->GetPostRotation());
		FinishLatentTask(OwnerComp, EBTNodeResult::Succeeded);
		return;
	}
	const float Step = FMath::Clamp(Delta, -TurnSpeedDegrees * DeltaSeconds, TurnSpeedDegrees * DeltaSeconds);
	const FRotator NewRotation(0.f, Current + Step, 0.f);
	NPC->SetActorRotation(NewRotation);
	OwnerComp.GetAIOwner()->SetControlRotation(NewRotation);
}

UBTTask_HitmenFindPatrolPoint::UBTTask_HitmenFindPatrolPoint()
{
	NodeName = TEXT("Find Patrol Point");
}

EBTNodeResult::Type UBTTask_HitmenFindPatrolPoint::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent();
	AHitmenNPC* NPC = Cast<AHitmenNPC>(OwnerComp.GetAIOwner() ? OwnerComp.GetAIOwner()->GetPawn() : nullptr);
	if (!BB || !NPC)
	{
		return EBTNodeResult::Failed;
	}

	// Group followers walk in formation behind their leader.
	if (const AHitmenGuardGroup* Group = NPC->GetGuardGroup(); Group && Group->GetLeader() && Group->GetLeader() != NPC)
	{
		BB->SetValueAsVector(HitmenBBKeys::MoveLocation, Group->GetFormationLocation(NPC));
		BB->SetValueAsFloat(HitmenBBKeys::WaitTime, 0.3f);
		BB->SetValueAsObject(HitmenBBKeys::UseActor, nullptr);
		return EBTNodeResult::Succeeded;
	}

	// Stationary NPCs ignore any route: their patrol is their post.
	const AHitmenPatrolRoute* Route = NPC->GetBehavior() == EHitmenNPCBehavior::Patrol ? NPC->GetPatrolRoute() : nullptr;
	if (Route && Route->GetPointCount() > 0)
	{
		// An interrupted walk (an alert, a chase) resumes the point it was heading to.
		const int32 Current = NPC->GetPatrolIndex();
		const bool bResume = Current != INDEX_NONE && Current < Route->GetPointCount()
			&& FVector::Dist2D(NPC->GetActorLocation(), Route->GetPointWorldLocation(Current)) > ResumeDistance && NPC->TryResumePatrol();
		const int32 Index = bResume ? Current : NPC->AdvancePatrolIndex(Route->GetPointCount(), Route->IsClosedLoop());
		const FHitmenPatrolPoint* Point = Route->GetPoint(Index);
		BB->SetValueAsVector(HitmenBBKeys::MoveLocation, Route->GetPointWorldLocation(Index));
		BB->SetValueAsFloat(HitmenBBKeys::WaitTime, Point ? Point->WaitTime : DefaultWaitTime);
		BB->SetValueAsObject(HitmenBBKeys::UseActor, Point ? Point->UseActor.Get() : nullptr);
		return EBTNodeResult::Succeeded;
	}

	const FVector Home = BB->GetValueAsVector(HitmenBBKeys::HomeLocation);
	FVector Target = Home;
	if (WanderRadius > 0.f)
	{
		RandomReachablePoint(NPC->GetWorld(), Home, WanderRadius, Target);
	}
	BB->SetValueAsVector(HitmenBBKeys::MoveLocation, Target);
	BB->SetValueAsFloat(HitmenBBKeys::WaitTime, DefaultWaitTime);
	BB->SetValueAsObject(HitmenBBKeys::UseActor, nullptr);
	return EBTNodeResult::Succeeded;
}

// ---------------------------------------------------------------------------------------------
// Shoot
// ---------------------------------------------------------------------------------------------

UBTTask_HitmenShoot::UBTTask_HitmenShoot()
{
	NodeName = TEXT("Shoot Target");
	bNotifyTick = true;
}

EBTNodeResult::Type UBTTask_HitmenShoot::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	*reinterpret_cast<float*>(NodeMemory) = 0.f;
	const UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent();
	AActor* Target = BB ? Cast<AActor>(BB->GetValueAsObject(HitmenBBKeys::TargetActor)) : nullptr;
	if (!Target)
	{
		return EBTNodeResult::Failed;
	}
	OwnerComp.GetAIOwner()->SetFocus(Target);
	return EBTNodeResult::InProgress;
}

void UBTTask_HitmenShoot::TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	float& Elapsed = *reinterpret_cast<float*>(NodeMemory);
	Elapsed += DeltaSeconds;

	AAIController* AI = OwnerComp.GetAIOwner();
	const UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent();
	AActor* Target = BB ? Cast<AActor>(BB->GetValueAsObject(HitmenBBKeys::TargetActor)) : nullptr;
	APawn* Pawn = AI ? AI->GetPawn() : nullptr;
	const AHitmenCharacterBase* TargetCharacter = Cast<AHitmenCharacterBase>(Target);
	if (!Pawn || !Target || (TargetCharacter && TargetCharacter->IsDead()) || !BB->GetValueAsBool(HitmenBBKeys::TargetVisible))
	{
		if (AI)
		{
			AI->ClearFocus(EAIFocusPriority::Gameplay);
		}
		FinishLatentTask(OwnerComp, EBTNodeResult::Failed);
		return;
	}

	// People are aimed at the chest; small things (a Goobyr) at their middle.
	const FVector AimPoint = TargetCharacter ? Target->GetActorLocation() + FVector::UpVector * AimHeightOffset : Target->GetActorLocation();
	if (AHitmenNPC* NPC = Cast<AHitmenNPC>(Pawn))
	{
		// Out of shooting range: keep aiming (focus) without firing; the background branch walks closer.
		const bool bInRange = FVector::Dist(Pawn->GetActorLocation(), Target->GetActorLocation()) <= NPC->GetEffectiveShootingRange();
		if (bInRange && NPC->GetWeapon())
		{
			NPC->FireAt(AimPoint);
		}
		else if (bInRange)
		{
			if (UHitmenMeleeComponent* Melee = NPC->FindComponentByClass<UHitmenMeleeComponent>())
			{
				Melee->Punch();
			}
		}
	}
	else
	{
		// Charmed players (bare AHitmenAIController + default tree) shoot with whatever they hold,
		// or punch when unarmed.
		UHitmenInventoryComponent* Inventory = Pawn->FindComponentByClass<UHitmenInventoryComponent>();
		if (AHitmenWeaponBase* Weapon = Inventory ? Inventory->GetActiveWeapon() : nullptr)
		{
			Weapon->FireAt(AimPoint, CharmedAimErrorDegrees);
		}
		else if (UHitmenMeleeComponent* Melee = Pawn->FindComponentByClass<UHitmenMeleeComponent>())
		{
			Melee->Punch();
		}
	}

	if (Elapsed >= BurstDuration)
	{
		FinishLatentTask(OwnerComp, EBTNodeResult::Succeeded);
	}
}

void UBTTask_HitmenShoot::OnTaskFinished(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTNodeResult::Type TaskResult)
{
	// The shooting focus ends with the burst (success or abort): the combat tree's own focus takes over again.
	if (AAIController* Controller = OwnerComp.GetAIOwner())
	{
		Controller->ClearFocus(EAIFocusPriority::Gameplay);
	}
	// Never left crouched behind cover once the shooting stops.
	if (AHitmenNPC* NPC = Cast<AHitmenNPC>(OwnerComp.GetAIOwner() ? OwnerComp.GetAIOwner()->GetPawn() : nullptr); NPC && NPC->bIsCrouched)
	{
		NPC->UnCrouch();
	}
	Super::OnTaskFinished(OwnerComp, NodeMemory, TaskResult);
}

// ---------------------------------------------------------------------------------------------
// Cover
// ---------------------------------------------------------------------------------------------

UBTTask_HitmenFindCover::UBTTask_HitmenFindCover()
{
	NodeName = TEXT("Find Cover");
}

bool UBTTask_HitmenFindCover::IsCoverFrom(const UWorld* World, const FVector& ThreatEye, const FVector& Floor, const AActor* Threat, const AActor* Self) const
{
	FCollisionQueryParams Params(SCENE_QUERY_STAT(HitmenCover), false, Threat);
	Params.AddIgnoredActor(Self);
	const bool bLowHidden = World->LineTraceTestByChannel(ThreatEye, Floor + FVector(0.f, 0.f, CrouchedHeight), ECC_Visibility, Params);
	const bool bHighClear = !World->LineTraceTestByChannel(ThreatEye, Floor + FVector(0.f, 0.f, StandingHeight), ECC_Visibility, Params);
	return bLowHidden && bHighClear;
}

namespace
{
	TAutoConsoleVariable<int32> CVarCoverLog(TEXT("HitmenAI.CoverLog"), 0, TEXT("1: log every cover decision of the guards (Output Log)."));
}

int32 UBTTask_HitmenFindCover::FindCoverSlot(AHitmenNPC* NPC, const FVector& ThreatEye, const AActor* Threat, const FVector& ThreatLocation, bool bNeedShootingLine) const
{
	UHitmenCoverSubsystem* Cover = UHitmenCoverSubsystem::Get(NPC);
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(NPC->GetWorld());
	if (!Cover || !Nav)
	{
		return INDEX_NONE;
	}
	const float HalfHeight = NPC->GetCapsuleComponent() ? NPC->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.f;
	const FVector Feet = NPC->GetActorLocation() - FVector(0.f, 0.f, HalfHeight);
	const float Range = NPC->GetEffectiveShootingRange();
	TArray<int32> Candidates;
	Cover->GatherSlots(Feet, SlotSearchRadius, Candidates);
	struct FScored { int32 Index; float Score; };
	TArray<FScored> Scored;
	int32 Rejected[4] = { 0, 0, 0, 0 };
	for (const int32 Index : Candidates)
	{
		if (Cover->IsClaimedByOther(Index, NPC))
		{
			++Rejected[0];
			continue;
		}
		const FHitmenCoverSlot& Slot = Cover->GetSlot(Index);
		// The cover must stand between the slot and the threat (the slot is on the far side of it).
		const FVector FromThreat = (Slot.Location - ThreatLocation).GetSafeNormal2D();
		if (FVector::DotProduct(Slot.Normal, FromThreat) < 0.35f)
		{
			++Rejected[1];
			continue;
		}
		const float ThreatDistance = FVector::Dist(Slot.Location, ThreatLocation);
		if (ThreatDistance < MinTargetDistance || (bNeedShootingLine && ThreatDistance > Range))
		{
			++Rejected[2];
			continue;
		}
		const bool bHidden = bNeedShootingLine ? IsCoverFrom(NPC->GetWorld(), ThreatEye, Slot.Location, Threat, NPC)
			: NPC->GetWorld()->LineTraceTestByChannel(ThreatEye, Slot.Location + FVector(0.f, 0.f, CrouchedHeight), ECC_Visibility,
				FCollisionQueryParams(SCENE_QUERY_STAT(HitmenCoverSlot), false, NPC));
		if (!bHidden)
		{
			++Rejected[3];
			if (CVarCoverLog.GetValueOnGameThread() > 2)
			{
				UE_LOG(LogHitmen, Display, TEXT("  slot %s normal %s not hidden from %s"), *Slot.Location.ToCompactString(), *Slot.Normal.ToCompactString(), *ThreatEye.ToCompactString());
			}
			continue;
		}
		// Near the guard first; a slot that takes it toward the threat is fine only when it must close in.
		const float Toward = FVector::DotProduct((Slot.Location - Feet).GetSafeNormal2D(), (ThreatLocation - Feet).GetSafeNormal2D());
		const bool bMustCloseIn = bNeedShootingLine && FVector::Dist(Feet, ThreatLocation) > Range;
		const float Score = FVector::Dist(Feet, Slot.Location) * (bMustCloseIn ? 1.f : 1.f + 0.5f * FMath::Max(0.f, Toward));
		Scored.Add({ Index, Score });
	}
	Scored.Sort([](const FScored& A, const FScored& B) { return A.Score < B.Score; });
	if (CVarCoverLog.GetValueOnGameThread() > 0)
	{
		UE_LOG(LogHitmen, Display, TEXT("Cover %s: %d slots near, %d hide it (range %.0f; rejected: claimed %d, wrong side %d, distance %d, seen %d)"),
			*NPC->GetName(), Candidates.Num(), Scored.Num(), Range, Rejected[0], Rejected[1], Rejected[2], Rejected[3]);
	}
	for (int32 Test = 0; Test < FMath::Min(Scored.Num(), SlotPathTests); ++Test)
	{
		const FHitmenCoverSlot& Slot = Cover->GetSlot(Scored[Test].Index);
		FVector::FReal PathLength = 0.0;
		if (Nav->GetPathLength(Feet, Slot.Location, PathLength) == ENavigationQueryResult::Success
			&& PathLength <= FMath::Max(150.f, FVector::Dist(Feet, Slot.Location)) * MaxPathDetour)
		{
			return Scored[Test].Index;
		}
	}
	return INDEX_NONE;
}

EBTNodeResult::Type UBTTask_HitmenFindCover::FindHidingSpot(UBehaviorTreeComponent& OwnerComp) const
{
	// Hiding from an unseen threat: any reachable spot near the guard, away from the threat, that hides a crouched
	// guard from where the threat seemed to be. Prefer spots farther from the threat and close to the guard.
	UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent();
	AHitmenNPC* NPC = Cast<AHitmenNPC>(OwnerComp.GetAIOwner() ? OwnerComp.GetAIOwner()->GetPawn() : nullptr);
	UNavigationSystemV1* Nav = NPC ? FNavigationSystem::GetCurrent<UNavigationSystemV1>(NPC->GetWorld()) : nullptr;
	if (!BB || !NPC || !Nav)
	{
		return EBTNodeResult::Failed;
	}
	const FVector Threat = BB->GetValueAsVector(HitmenBBKeys::LastKnownLocation);
	const FVector ThreatEye = Threat + FVector(0.f, 0.f, 160.f);
	const float HalfHeight = NPC->GetCapsuleComponent() ? NPC->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.f;
	const FVector Origin = NPC->GetActorLocation();
	const FVector Feet = Origin - FVector(0.f, 0.f, HalfHeight);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(HitmenHide), false, NPC);
	auto IsHidden = [&](const FVector& Floor)
	{
		return NPC->GetWorld()->LineTraceTestByChannel(ThreatEye, Floor + FVector(0.f, 0.f, CrouchedHeight), ECC_Visibility, Params);
	};
	// Already hidden where it stands: crouch here.
	if (IsHidden(Feet))
	{
		NPC->SetCoverLocation(Feet);
		BB->SetValueAsVector(HitmenBBKeys::MoveLocation, Feet);
		return EBTNodeResult::Succeeded;
	}
	// Real cover nearby (barriers, low walls): the best free slot.
	if (const int32 Slot = FindCoverSlot(NPC, ThreatEye, nullptr, Threat, false); Slot != INDEX_NONE)
	{
		UHitmenCoverSubsystem* Cover = UHitmenCoverSubsystem::Get(NPC);
		const FVector SlotLocation = Cover->GetSlot(Slot).Location;
		NPC->ClearCover();
		Cover->Claim(Slot, NPC);
		NPC->SetCoverLocation(SlotLocation);
		BB->SetValueAsVector(HitmenBBKeys::MoveLocation, SlotLocation);
		return EBTNodeResult::Succeeded;
	}
	float BestScore = TNumericLimits<float>::Max();
	FVector Best = FVector::ZeroVector;
	for (int32 Index = 0; Index < CandidateCount * 2; ++Index)
	{
		const FVector2D Disk = FMath::RandPointInCircle(SearchRadius);
		const FVector Probe = Feet + FVector(Disk.X, Disk.Y, CrouchedHeight);
		FHitResult Hit;
		FNavLocation Candidate;
		if (NPC->GetWorld()->LineTraceSingleByChannel(Hit, ThreatEye, Probe, ECC_Visibility, Params) && FVector::Dist2D(Hit.ImpactPoint, Feet) <= SearchRadius)
		{
			const FVector Behind = Hit.ImpactPoint + (Probe - ThreatEye).GetSafeNormal2D() * CoverStandOff;
			if (!Nav->ProjectPointToNavigation(Behind, Candidate, FVector(60.f, 60.f, 250.f)))
			{
				continue;
			}
		}
		else if (!Nav->GetRandomReachablePointInRadius(Origin, SearchRadius, Candidate))
		{
			continue;
		}
		const FVector Floor = Candidate.Location;
		if (!IsHidden(Floor))
		{
			continue;
		}
		// Close to the guard, not toward the threat.
		const float Toward = FVector::DotProduct((Floor - Feet).GetSafeNormal2D(), (Threat - Feet).GetSafeNormal2D());
		const float Score = FVector::Dist(Feet, Floor) * (1.f + FMath::Max(0.f, Toward));
		if (Score < BestScore)
		{
			BestScore = Score;
			Best = Floor;
		}
	}
	if (BestScore == TNumericLimits<float>::Max())
	{
		return EBTNodeResult::Failed;
	}
	NPC->SetCoverLocation(Best);
	BB->SetValueAsVector(HitmenBBKeys::MoveLocation, Best);
	return EBTNodeResult::Succeeded;
}

EBTNodeResult::Type UBTTask_HitmenFindCover::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	if (bHideFromLastKnown)
	{
		return FindHidingSpot(OwnerComp);
	}
	UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent();
	AHitmenNPC* NPC = Cast<AHitmenNPC>(OwnerComp.GetAIOwner() ? OwnerComp.GetAIOwner()->GetPawn() : nullptr);
	const AActor* Target = BB ? Cast<AActor>(BB->GetValueAsObject(HitmenBBKeys::TargetActor)) : nullptr;
	UNavigationSystemV1* Nav = NPC ? FNavigationSystem::GetCurrent<UNavigationSystemV1>(NPC->GetWorld()) : nullptr;
	if (!NPC || !Target || !Nav || !NPC->GetWeapon() || NPC->IsSniper() || NPC->HoldsPosition() || !BB->GetValueAsBool(HitmenBBKeys::TargetVisible))
	{
		return EBTNodeResult::Failed;
	}
	FVector ThreatEye;
	FRotator ThreatView;
	Target->GetActorEyesViewPoint(ThreatEye, ThreatView);
	const float HalfHeight = NPC->GetCapsuleComponent() ? NPC->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.f;
	// Already behind good cover: stay.
	if (NPC->HasCover())
	{
		const FVector CoverFloor = NPC->GetCoverLocation();
		if (IsCoverFrom(NPC->GetWorld(), ThreatEye, CoverFloor, Target, NPC))
		{
			if (CVarCoverLog.GetValueOnGameThread() > 1)
			{
				UE_LOG(LogHitmen, Display, TEXT("Cover %s: stays"), *NPC->GetName());
			}
			return EBTNodeResult::Failed;
		}
		if (CVarCoverLog.GetValueOnGameThread() > 0)
		{
			UE_LOG(LogHitmen, Display, TEXT("Cover %s: cover lost (flanked or seen over it)"), *NPC->GetName());
		}
		NPC->ClearCover();
	}
	// Real cover nearby (barriers, low walls): the best free slot that hides it crouched and lets it shoot standing.
	const int32 FoundSlot = FindCoverSlot(NPC, ThreatEye, Target, Target->GetActorLocation(), true);
	if (CVarCoverLog.GetValueOnGameThread() > 0)
	{
		UE_LOG(LogHitmen, Display, TEXT("Cover %s: slot %d"), *NPC->GetName(), FoundSlot);
	}
	if (const int32 Slot = FoundSlot; Slot != INDEX_NONE)
	{
		UHitmenCoverSubsystem* Cover = UHitmenCoverSubsystem::Get(NPC);
		const FVector SlotLocation = Cover->GetSlot(Slot).Location;
		Cover->Claim(Slot, NPC);
		NPC->SetCoverLocation(SlotLocation);
		BB->SetValueAsVector(HitmenBBKeys::MoveLocation, SlotLocation);
		return EBTNodeResult::Succeeded;
	}
	const float Range = NPC->GetEffectiveShootingRange();
	const FVector Origin = NPC->GetActorLocation();
	float BestScore = TNumericLimits<float>::Max();
	FVector Best = FVector::ZeroVector;
	const FVector Feet = Origin - FVector(0.f, 0.f, HalfHeight);
	FCollisionQueryParams RayParams(SCENE_QUERY_STAT(HitmenCoverRay), false, Target);
	RayParams.AddIgnoredActor(NPC);
	for (int32 Index = 0; Index < CandidateCount; ++Index)
	{
		// Rays from the threat's eye at crouch height around the guard: what they hit is an obstacle, the spot just
		// behind it (away from the threat) is a cover candidate. Random reachable points only when nothing was hit.
		const FVector2D Disk = FMath::RandPointInCircle(SearchRadius);
		const FVector Probe = Feet + FVector(Disk.X, Disk.Y, CrouchedHeight);
		FHitResult Hit;
		FNavLocation Candidate;
		if (NPC->GetWorld()->LineTraceSingleByChannel(Hit, ThreatEye, Probe, ECC_Visibility, RayParams)
			&& FVector::Dist2D(Hit.ImpactPoint, Feet) <= SearchRadius)
		{
			const FVector Behind = Hit.ImpactPoint + (Probe - ThreatEye).GetSafeNormal2D() * CoverStandOff;
			if (!Nav->ProjectPointToNavigation(Behind, Candidate, FVector(60.f, 60.f, 250.f)))
			{
				continue;
			}
		}
		else if (!Nav->GetRandomReachablePointInRadius(Origin, SearchRadius, Candidate))
		{
			continue;
		}
		// Nav points sit on the floor (a few cm above it).
		const FVector Floor = Candidate.Location;
		const float TargetDistance = FVector::Dist(Floor, Target->GetActorLocation());
		if (TargetDistance > Range || TargetDistance < MinTargetDistance || !IsCoverFrom(NPC->GetWorld(), ThreatEye, Floor, Target, NPC))
		{
			continue;
		}
		const float Score = FVector::Dist(Feet, Floor);
		if (Score < BestScore)
		{
			BestScore = Score;
			Best = Floor;
		}
	}
	if (BestScore == TNumericLimits<float>::Max())
	{
		return EBTNodeResult::Failed;
	}
	NPC->SetCoverLocation(Best);
	BB->SetValueAsVector(HitmenBBKeys::MoveLocation, Best);
	return EBTNodeResult::Succeeded;
}

// ---------------------------------------------------------------------------------------------
// VIP evacuation
// ---------------------------------------------------------------------------------------------

UBTTask_HitmenFindSafeSpot::UBTTask_HitmenFindSafeSpot()
{
	NodeName = TEXT("Find Safe Spot");
}

EBTNodeResult::Type UBTTask_HitmenFindSafeSpot::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent();
	AHitmenNPC* NPC = Cast<AHitmenNPC>(OwnerComp.GetAIOwner() ? OwnerComp.GetAIOwner()->GetPawn() : nullptr);
	UHitmenAlertComponent* Alert = NPC ? NPC->GetAlert() : nullptr;
	UWorld* World = NPC ? NPC->GetWorld() : nullptr;
	if (!BB || !NPC || !Alert || !World)
	{
		return EBTNodeResult::Failed;
	}
	AActor* Threat = Alert->GetTarget();
	const FVector ThreatLocation = Threat ? (Alert->IsTargetVisible() ? Threat->GetActorLocation() : Alert->GetLastKnownLocation()) : Alert->GetCallLocation();
	const FVector Origin = NPC->GetActorLocation();
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);

	// Placed safe spots first: the nearest one, not toward the threat.
	float BestScore = TNumericLimits<float>::Max();
	FVector Best = Origin;
	for (TActorIterator<AHitmenVIPSafeSpot> It(World); It; ++It)
	{
		FNavLocation OnNav;
		const FVector Spot = Nav && Nav->ProjectPointToNavigation(It->GetActorLocation(), OnNav, FVector(200.f, 200.f, 300.f)) ? OnNav.Location : It->GetActorLocation();
		const float Score = FVector::Dist(Origin, Spot) - 0.5f * FVector::Dist(ThreatLocation, Spot);
		if (Score < BestScore)
		{
			BestScore = Score;
			Best = Spot;
		}
	}
	// None placed: far from the threat and out of its sight.
	if (BestScore == TNumericLimits<float>::Max() && Nav)
	{
		const FVector ThreatEye = ThreatLocation + FVector(0.f, 0.f, 70.f);
		FCollisionQueryParams Params(SCENE_QUERY_STAT(HitmenFlee), false, NPC);
		if (Threat)
		{
			Params.AddIgnoredActor(Threat);
		}
		float BestFlee = -1.f;
		for (int32 Index = 0; Index < FleeCandidateCount; ++Index)
		{
			FNavLocation Candidate;
			if (!Nav->GetRandomReachablePointInRadius(Origin, FleeRadius, Candidate))
			{
				continue;
			}
			const bool bHidden = World->LineTraceTestByChannel(ThreatEye, Candidate.Location + FVector(0.f, 0.f, 100.f), ECC_Visibility, Params);
			const float Score = FVector::Dist(ThreatLocation, Candidate.Location) + (bHidden ? FleeRadius : 0.f);
			if (Score > BestFlee)
			{
				BestFlee = Score;
				Best = Candidate.Location;
			}
		}
	}
	BB->SetValueAsVector(HitmenBBKeys::MoveLocation, Best);

	// Bodyguards: the nearest armed guards head to the spot (they search around it).
	const float Now = World->GetTimeSeconds();
	if (EscortCount > 0 && Now - NPC->LastEscortCallTime >= EscortCallInterval)
	{
		NPC->LastEscortCallTime = Now;
		TArray<TPair<float, AHitmenNPC*>> Guards;
		for (TActorIterator<AHitmenNPC> It(World); It; ++It)
		{
			AHitmenNPC* Guard = *It;
			UHitmenAlertComponent* GuardAlert = Guard ? Guard->GetAlert() : nullptr;
			const float Distance = Guard ? FVector::Dist(Guard->GetActorLocation(), Origin) : 0.f;
			if (Guard && Guard != NPC && !Guard->IsDead() && Guard->GetWeapon() && GuardAlert && Distance <= EscortRadius
				&& !(GuardAlert->GetAlertState() == EHitmenAlertState::Combat && GuardAlert->IsTargetVisible()))
			{
				Guards.Emplace(Distance, Guard);
			}
		}
		Guards.Sort([](const TPair<float, AHitmenNPC*>& A, const TPair<float, AHitmenNPC*>& B) { return A.Key < B.Key; });
		for (int32 Index = 0; Index < FMath::Min(EscortCount, Guards.Num()); ++Index)
		{
			Guards[Index].Value->GetAlert()->ReceiveReinforcementCall(Best, Threat);
		}
	}
	return EBTNodeResult::Succeeded;
}

// ---------------------------------------------------------------------------------------------
// Flank
// ---------------------------------------------------------------------------------------------

UBTTask_HitmenFindFlankPosition::UBTTask_HitmenFindFlankPosition()
{
	NodeName = TEXT("Find Flank Position");
}

EBTNodeResult::Type UBTTask_HitmenFindFlankPosition::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent();
	const APawn* Pawn = OwnerComp.GetAIOwner() ? OwnerComp.GetAIOwner()->GetPawn() : nullptr;
	const AActor* Target = BB ? Cast<AActor>(BB->GetValueAsObject(HitmenBBKeys::TargetActor)) : nullptr;
	const UHitmenAISubsystem* AI = UHitmenAISubsystem::Get(Pawn);
	if (!Pawn || !Target || !AI)
	{
		return EBTNodeResult::Failed;
	}
	const bool bSniper = BB->GetValueAsBool(HitmenBBKeys::IsSniper);
	if (bSniper)
	{
		BB->SetValueAsVector(HitmenBBKeys::MoveLocation, AI->GetFlankLocation(Pawn, Target, SniperDistance));
		return EBTNodeResult::Succeeded;
	}
	// Guards hold their ground while they can shoot: never back away from the target. Out of range or
	// out of sight, they close in to a point inside their shooting range.
	const AHitmenNPC* NPC = Cast<AHitmenNPC>(Pawn);
	const float Range = NPC ? NPC->GetEffectiveShootingRange() : PreferredDistance;
	const float Distance = FVector::Dist(Pawn->GetActorLocation(), Target->GetActorLocation());
	if (BB->GetValueAsBool(HitmenBBKeys::TargetVisible) && Distance <= Range)
	{
		return EBTNodeResult::Failed;
	}
	const float Wanted = FMath::Min(Distance - 100.f, FMath::Min(Range, 100000.f) * ApproachRangeFraction);
	// Unarmed: the reach is tiny, close in all the way.
	const float MinDistance = FMath::Min(MinApproachDistance, Range * ApproachRangeFraction);
	BB->SetValueAsVector(HitmenBBKeys::MoveLocation, AI->GetFlankLocation(Pawn, Target, FMath::Max(MinDistance, Wanted)));
	return EBTNodeResult::Succeeded;
}

// ---------------------------------------------------------------------------------------------
// Search
// ---------------------------------------------------------------------------------------------

UBTTask_HitmenFindSearchPoint::UBTTask_HitmenFindSearchPoint()
{
	NodeName = TEXT("Find Search Point");
}

EBTNodeResult::Type UBTTask_HitmenFindSearchPoint::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent();
	const APawn* Pawn = OwnerComp.GetAIOwner() ? OwnerComp.GetAIOwner()->GetPawn() : nullptr;
	UWorld* World = Pawn ? Pawn->GetWorld() : nullptr;
	if (!BB || !Pawn || !World)
	{
		return EBTNodeResult::Failed;
	}
	FVector Center = BB->GetValueAsVector(bUseInvestigateLocation ? HitmenBBKeys::InvestigateLocation : HitmenBBKeys::LastKnownLocation);
	if (!FAISystem::IsValidLocation(Center) || Center.IsNearlyZero())
	{
		Center = Pawn->GetActorLocation();
	}
	const UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	UHitmenAISubsystem* AI = UHitmenAISubsystem::Get(Pawn);

	// ---- Candidates ----
	struct FCandidate { FVector Location; bool bHidingSpot; };
	TArray<FCandidate> Candidates;
	const FVector ProjectExtent(NavProjectionRadius, NavProjectionRadius, NavProjectionRadius);
	auto AddProjected = [&Candidates, Nav, &ProjectExtent](const FVector& Raw, bool bHidingSpot)
	{
		FNavLocation Projected;
		if (Nav && Nav->ProjectPointToNavigation(Raw, Projected, ProjectExtent))
		{
			Candidates.Add({ Projected.Location, bHidingSpot });
		}
	};
	if (AI && MaxHidingSpotCandidates > 0)
	{
		TArray<AActor*> Spots;
		AI->GetHidingSpotsNear(Center, SearchRadius, Spots);
		Spots.Sort([&Center](const AActor& A, const AActor& B)
		{
			return FVector::DistSquared(A.GetActorLocation(), Center) < FVector::DistSquared(B.GetActorLocation(), Center);
		});
		for (int32 Index = 0; Index < Spots.Num() && Index < MaxHidingSpotCandidates; ++Index)
		{
			const AActor* Spot = Spots[Index];
			AddProjected(Spot->GetActorLocation() + Spot->GetActorForwardVector() * HidingSpotStandOff, true);
		}
	}
	AddProjected(Center, false);
	for (int32 Index = 0; Index < NavCandidateCount; ++Index)
	{
		FVector Point;
		if (RandomReachablePoint(World, Center, SearchRadius, Point))
		{
			Candidates.Add({ Point, false });
		}
	}
	if (Candidates.Num() == 0)
	{
		BB->SetValueAsVector(HitmenBBKeys::MoveLocation, Center);
		return EBTNodeResult::Succeeded;
	}

	// ---- Scoring ----
	const ACharacter* Character = Cast<ACharacter>(Pawn);
	const float EyeAboveFloor = (Character && Character->GetCapsuleComponent() ? Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 0.f) + Pawn->BaseEyeHeight;
	const FVector SelfEye = Pawn->GetPawnViewLocation();
	// The last known position is a capsule center: lift it by the eye height above that center.
	const FVector CenterEye = Center + FVector::UpVector * Pawn->BaseEyeHeight;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(HitmenSearchLOS), false, Pawn);
	auto IsVisibleFrom = [World, &Params](const FVector& From, const FVector& To)
	{
		FHitResult Hit;
		return !World->LineTraceSingleByChannel(Hit, From, To, ECC_Visibility, Params);
	};

	int32 BestIndex = 0;
	float BestScore = -TNumericLimits<float>::Max();
	for (int32 Index = 0; Index < Candidates.Num(); ++Index)
	{
		const FCandidate& Candidate = Candidates[Index];
		const FVector Eye = Candidate.Location + FVector::UpVector * EyeAboveFloor;
		float Score = ProximityWeight * (1.f - FMath::Clamp(FVector::Dist(Candidate.Location, Center) / FMath::Max(SearchRadius, 1.f), 0.f, 1.f));
		if (!IsVisibleFrom(CenterEye, Eye))
		{
			Score += HiddenFromLastKnownWeight;
		}
		if (!IsVisibleFrom(SelfEye, Eye))
		{
			Score += HiddenFromSelfWeight;
		}
		if (Candidate.bHidingSpot)
		{
			Score += HidingSpotWeight;
		}
		else if (FVector::Dist2D(Candidate.Location, Pawn->GetActorLocation()) < MinStepDistance)
		{
			Score -= TooClosePenalty;
		}
		if (AI && AI->IsSearchSpotClaimed(Candidate.Location))
		{
			Score -= ClaimedPenalty;
		}
		Score += FMath::FRand() * RandomWeight;
		if (Score > BestScore)
		{
			BestScore = Score;
			BestIndex = Index;
		}
	}

	const FVector Chosen = Candidates[BestIndex].Location;
	if (AI)
	{
		AI->ClaimSearchSpot(Pawn, Chosen);
	}
	BB->SetValueAsVector(HitmenBBKeys::MoveLocation, Chosen);
	return EBTNodeResult::Succeeded;
}

// ---------------------------------------------------------------------------------------------
// Reinforcements
// ---------------------------------------------------------------------------------------------

UBTTask_HitmenCallReinforcements::UBTTask_HitmenCallReinforcements()
{
	NodeName = TEXT("Call Reinforcements");
	bNotifyTick = true;
	bNotifyTaskFinished = true;
}

EBTNodeResult::Type UBTTask_HitmenCallReinforcements::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	UHitmenAlertComponent* Alert = GetAlert(OwnerComp);
	if (!Alert || Alert->IsCallingReinforcements())
	{
		return EBTNodeResult::Failed;
	}
	float* Memory = reinterpret_cast<float*>(NodeMemory);
	Memory[0] = 0.f;
	Memory[1] = Alert->GetLastDamageTime();
	Alert->SetCallingReinforcements(true);
	OwnerComp.GetAIOwner()->StopMovement();

	if (AHitmenCharacterBase* Character = Cast<AHitmenCharacterBase>(OwnerComp.GetAIOwner()->GetPawn()))
	{
		Character->PlayAnimSetMontage(EHitmenAnimMontage::CallReinforcements);  // multicast: clients see it too
	}
	return EBTNodeResult::InProgress;
}

void UBTTask_HitmenCallReinforcements::TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	UHitmenAlertComponent* Alert = GetAlert(OwnerComp);
	float* Memory = reinterpret_cast<float*>(NodeMemory);
	if (!Alert)
	{
		FinishLatentTask(OwnerComp, EBTNodeResult::Failed);
		return;
	}
	// Interrupted by damage.
	if (Alert->GetLastDamageTime() > Memory[1])
	{
		Alert->SetCallingReinforcements(false);
		FinishLatentTask(OwnerComp, EBTNodeResult::Failed);
		return;
	}
	Memory[0] += DeltaSeconds;
	const float Duration = UHitmenAISubsystem::GetRules(Alert).ReinforcementCallDuration;
	if (Memory[0] >= Duration)
	{
		Alert->SetCallingReinforcements(false);
		if (UHitmenAISubsystem* AI = UHitmenAISubsystem::Get(Alert))
		{
			AI->CallReinforcements(Alert->GetOwner(), Alert->GetCallLocation(), Alert->GetTarget());
		}
		FinishLatentTask(OwnerComp, EBTNodeResult::Succeeded);
	}
}

EBTNodeResult::Type UBTTask_HitmenCallReinforcements::AbortTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	if (UHitmenAlertComponent* Alert = GetAlert(OwnerComp))
	{
		Alert->SetCallingReinforcements(false);
	}
	return EBTNodeResult::Aborted;
}

// ---------------------------------------------------------------------------------------------
// Look around
// ---------------------------------------------------------------------------------------------

UBTTask_HitmenLookAround::UBTTask_HitmenLookAround()
{
	NodeName = TEXT("Look Around");
	bNotifyTick = true;
}

EBTNodeResult::Type UBTTask_HitmenLookAround::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	*reinterpret_cast<float*>(NodeMemory) = 0.f;
	OwnerComp.GetAIOwner()->ClearFocus(EAIFocusPriority::Gameplay);
	if (AHitmenCharacterBase* Character = Cast<AHitmenCharacterBase>(OwnerComp.GetAIOwner()->GetPawn()))
	{
		// Armed guards hold the aim pose while searching (AHitmenNPC::UpdateAimPose); the set's look-around montage is
		// for the others. Multicast: clients see it too.
		Character->PlayAnimSetMontage(EHitmenAnimMontage::SearchLookAround);
	}
	return EBTNodeResult::InProgress;
}

void UBTTask_HitmenLookAround::TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	float& Elapsed = *reinterpret_cast<float*>(NodeMemory);
	Elapsed += DeltaSeconds;
	if (APawn* Pawn = OwnerComp.GetAIOwner()->GetPawn())
	{
		// Sweep left and right.
		const float Direction = FMath::Sin(Elapsed * 1.5f) >= 0.f ? 1.f : -1.f;
		Pawn->AddActorWorldRotation(FRotator(0.f, Direction * TurnSpeedDegrees * DeltaSeconds, 0.f));
	}
	if (Elapsed >= Duration)
	{
		FinishLatentTask(OwnerComp, EBTNodeResult::Succeeded);
	}
}

// ---------------------------------------------------------------------------------------------
// Use actor
// ---------------------------------------------------------------------------------------------

UBTTask_HitmenUseActor::UBTTask_HitmenUseActor()
{
	NodeName = TEXT("Use Smart Actor");
	bNotifyTick = true;
}

EBTNodeResult::Type UBTTask_HitmenUseActor::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	const UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent();
	AActor* UseActor = BB ? Cast<AActor>(BB->GetValueAsObject(HitmenBBKeys::UseActor)) : nullptr;
	if (!UseActor || !UseActor->GetClass()->ImplementsInterface(UHitmenNPCUsable::StaticClass()))
	{
		return EBTNodeResult::Succeeded;
	}
	*reinterpret_cast<float*>(NodeMemory) = IHitmenNPCUsable::Execute_GetUseDuration(UseActor);
	return EBTNodeResult::InProgress;
}

void UBTTask_HitmenUseActor::TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	float& Remaining = *reinterpret_cast<float*>(NodeMemory);
	Remaining -= DeltaSeconds;
	if (Remaining > 0.f)
	{
		return;
	}
	const UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent();
	AActor* UseActor = BB ? Cast<AActor>(BB->GetValueAsObject(HitmenBBKeys::UseActor)) : nullptr;
	AHitmenCharacterBase* Character = Cast<AHitmenCharacterBase>(OwnerComp.GetAIOwner()->GetPawn());
	if (UseActor && Character)
	{
		IHitmenNPCUsable::Execute_NPCUse(UseActor, Character);
	}
	FinishLatentTask(OwnerComp, EBTNodeResult::Succeeded);
}

// ---------------------------------------------------------------------------------------------
// Set alert state
// ---------------------------------------------------------------------------------------------

UBTTask_HitmenSetAlertState::UBTTask_HitmenSetAlertState()
{
	NodeName = TEXT("Set Alert State");
}

EBTNodeResult::Type UBTTask_HitmenSetAlertState::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	if (UHitmenAlertComponent* Alert = GetAlert(OwnerComp))
	{
		Alert->SetAlertState(NewState);
		return EBTNodeResult::Succeeded;
	}
	return EBTNodeResult::Failed;
}


// ---------------------------------------------------------------------------------------------
// Turn to noise, claim, body disposal
// ---------------------------------------------------------------------------------------------

UBTTask_HitmenTurnToNoise::UBTTask_HitmenTurnToNoise()
{
	NodeName = TEXT("Turn To Noise");
	bNotifyTick = true;
}

EBTNodeResult::Type UBTTask_HitmenTurnToNoise::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	AAIController* Controller = OwnerComp.GetAIOwner();
	const UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent();
	if (!Controller || !BB || TurnTime <= 0.f)
	{
		return EBTNodeResult::Succeeded;
	}
	*reinterpret_cast<float*>(NodeMemory) = 0.f;
	const FVector Where = BB->GetValueAsVector(HitmenBBKeys::InvestigateLocation);
	if (!FAISystem::IsValidLocation(Where) || Where.IsNearlyZero())
	{
		return EBTNodeResult::Succeeded;
	}
	Controller->SetFocalPoint(Where + FVector(0.f, 0.f, 80.f), EAIFocusPriority::Gameplay);
	return EBTNodeResult::InProgress;
}

void UBTTask_HitmenTurnToNoise::OnTaskFinished(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTNodeResult::Type TaskResult)
{
	// Aborted too (something more urgent came up): never left staring at an old noise.
	if (AAIController* Controller = OwnerComp.GetAIOwner())
	{
		Controller->ClearFocus(EAIFocusPriority::Gameplay);
	}
	Super::OnTaskFinished(OwnerComp, NodeMemory, TaskResult);
}

void UBTTask_HitmenTurnToNoise::TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	float& Elapsed = *reinterpret_cast<float*>(NodeMemory);
	Elapsed += DeltaSeconds;
	if (Elapsed >= TurnTime)
	{
		if (AAIController* Controller = OwnerComp.GetAIOwner())
		{
			Controller->ClearFocus(EAIFocusPriority::Gameplay);
		}
		FinishLatentTask(OwnerComp, EBTNodeResult::Succeeded);
	}
}

UBTTask_HitmenClaimSearchSpot::UBTTask_HitmenClaimSearchSpot()
{
	NodeName = TEXT("Claim Search Spot");
}

EBTNodeResult::Type UBTTask_HitmenClaimSearchSpot::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	const APawn* Pawn = OwnerComp.GetAIOwner() ? OwnerComp.GetAIOwner()->GetPawn() : nullptr;
	const UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent();
	if (UHitmenAISubsystem* AI = Pawn ? UHitmenAISubsystem::Get(Pawn) : nullptr; AI && BB)
	{
		AI->ClaimSearchSpot(Pawn, BB->GetValueAsVector(HitmenBBKeys::MoveLocation));
	}
	return EBTNodeResult::Succeeded;
}

UBTTask_HitmenPickUpBody::UBTTask_HitmenPickUpBody()
{
	NodeName = TEXT("Pick Up Body");
}

EBTNodeResult::Type UBTTask_HitmenPickUpBody::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	APawn* Pawn = OwnerComp.GetAIOwner() ? OwnerComp.GetAIOwner()->GetPawn() : nullptr;
	const UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent();
	AHitmenCharacterBase* Body = BB ? Cast<AHitmenCharacterBase>(BB->GetValueAsObject(HitmenBBKeys::DisposeBody)) : nullptr;
	UHitmenBodyCarryComponent* Carry = Pawn ? Pawn->FindComponentByClass<UHitmenBodyCarryComponent>() : nullptr;
	UHitmenAlertComponent* Alert = Pawn ? Pawn->FindComponentByClass<UHitmenAlertComponent>() : nullptr;
	if (Carry && Body && Carry->GetCarriedBody() == Body)
	{
		return EBTNodeResult::Succeeded;
	}
	if (!Carry || !Body || !Carry->CanCarry(Body) || FVector::Dist2D(Pawn->GetActorLocation(), Body->GetActorLocation()) > 260.f)
	{
		if (Alert)
		{
			Alert->EndBodyDisposal();
		}
		return EBTNodeResult::Failed;
	}
	Carry->PickUp(Body);
	return EBTNodeResult::Succeeded;
}

UBTTask_HitmenStowBody::UBTTask_HitmenStowBody()
{
	NodeName = TEXT("Stow Body");
}

EBTNodeResult::Type UBTTask_HitmenStowBody::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	APawn* Pawn = OwnerComp.GetAIOwner() ? OwnerComp.GetAIOwner()->GetPawn() : nullptr;
	const UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent();
	AHitmenHidingSpot* Spot = BB ? Cast<AHitmenHidingSpot>(BB->GetValueAsObject(HitmenBBKeys::DisposeContainer)) : nullptr;
	UHitmenAlertComponent* Alert = Pawn ? Pawn->FindComponentByClass<UHitmenAlertComponent>() : nullptr;
	bool bStowed = false;
	if (Spot && Pawn)
	{
		bStowed = Spot->StowCarriedBody(Pawn);
	}
	if (!bStowed && Pawn)
	{
		// No room left (someone filled it on the way): put it down here.
		if (UHitmenBodyCarryComponent* Carry = Pawn->FindComponentByClass<UHitmenBodyCarryComponent>())
		{
			Carry->Drop();
		}
	}
	if (Alert)
	{
		Alert->EndBodyDisposal();
	}
	return bStowed ? EBTNodeResult::Succeeded : EBTNodeResult::Failed;
}

// ---------------------------------------------------------------------------------------------
// Hold cover (unseen threat)
// ---------------------------------------------------------------------------------------------

UBTTask_HitmenHoldCover::UBTTask_HitmenHoldCover()
{
	NodeName = TEXT("Hold Cover");
	bNotifyTick = true;
}

EBTNodeResult::Type UBTTask_HitmenHoldCover::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	AAIController* Controller = OwnerComp.GetAIOwner();
	AHitmenNPC* NPC = Cast<AHitmenNPC>(Controller ? Controller->GetPawn() : nullptr);
	const UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent();
	if (!NPC || !BB)
	{
		return EBTNodeResult::Failed;
	}
	// Crouched, facing where the threat seemed to be.
	Controller->SetFocalPoint(BB->GetValueAsVector(HitmenBBKeys::LastKnownLocation) + FVector(0.f, 0.f, 120.f), EAIFocusPriority::Gameplay);
	NPC->Crouch();
	return EBTNodeResult::InProgress;
}

void UBTTask_HitmenHoldCover::TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	const AHitmenNPC* NPC = Cast<AHitmenNPC>(OwnerComp.GetAIOwner() ? OwnerComp.GetAIOwner()->GetPawn() : nullptr);
	const UHitmenAlertComponent* Alert = NPC ? NPC->GetAlert() : nullptr;
	if (!Alert || !Alert->IsTakingCover() || Alert->IsTargetVisible())
	{
		FinishLatentTask(OwnerComp, EBTNodeResult::Succeeded);
	}
}

void UBTTask_HitmenHoldCover::OnTaskFinished(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTNodeResult::Type TaskResult)
{
	if (AAIController* Controller = OwnerComp.GetAIOwner())
	{
		Controller->ClearFocus(EAIFocusPriority::Gameplay);
		if (AHitmenNPC* NPC = Cast<AHitmenNPC>(Controller->GetPawn()); NPC && NPC->bIsCrouched)
		{
			NPC->UnCrouch();
		}
	}
	Super::OnTaskFinished(OwnerComp, NodeMemory, TaskResult);
}
