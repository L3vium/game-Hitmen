// Hitmen — player cover

#include "Components/HitmenCoverComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "Engine/World.h"
#include "TimerManager.h"

UHitmenCoverComponent::UHitmenCoverComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UHitmenCoverComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (const UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(CheckTimer);
	}
	Super::EndPlay(EndPlayReason);
}

void UHitmenCoverComponent::SetCrouched(bool bCrouched)
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (!Pawn || !Pawn->IsLocallyControlled() || !GetWorld())
	{
		return;
	}
	FTimerManager& Timers = GetWorld()->GetTimerManager();
	if (bCrouched)
	{
		if (!Timers.IsTimerActive(CheckTimer))
		{
			Timers.SetTimer(CheckTimer, this, &UHitmenCoverComponent::Check, CheckInterval, true, 0.f);
		}
		return;
	}
	// Standing (popped up to aim too): exposed.
	Timers.ClearTimer(CheckTimer);
	SetInCover(false);
}

void UHitmenCoverComponent::Check()
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	const UCapsuleComponent* Capsule = Character ? Character->GetCapsuleComponent() : nullptr;
	if (!Capsule)
	{
		return;
	}
	const FVector Feet = Character->GetActorLocation() - FVector(0.f, 0.f, Capsule->GetScaledCapsuleHalfHeight());
	const float Reach = Capsule->GetScaledCapsuleRadius() + ProbeDistance;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(HitmenPlayerCover), false, Character);
	bool bFound = false;
	for (int32 Index = 0; Index < ProbeDirections && !bFound; ++Index)
	{
		const FVector Direction = FRotator(0.f, Character->GetActorRotation().Yaw + 360.f * Index / ProbeDirections, 0.f).Vector();
		const FVector Low = Feet + FVector(0.f, 0.f, LowProbeHeight);
		const FVector High = Feet + FVector(0.f, 0.f, HighProbeHeight);
		bFound = GetWorld()->LineTraceTestByChannel(Low, Low + Direction * Reach, ECC_Visibility, Params)
			&& !GetWorld()->LineTraceTestByChannel(High, High + Direction * Reach, ECC_Visibility, Params);
	}
	SetInCover(bFound);
}

void UHitmenCoverComponent::SetInCover(bool bNewInCover)
{
	if (bInCover == bNewInCover)
	{
		return;
	}
	bInCover = bNewInCover;
	OnCoverChanged.Broadcast(bInCover);
	if (bInCover)
	{
		Juice_OnEnteredCover();
	}
	else
	{
		Juice_OnLeftCover();
	}
}
