// Hitmen — melee

#include "Components/HitmenMeleeComponent.h"
#include "Characters/HitmenCharacterBase.h"
#include "Characters/HitmenPlayerCharacter.h"
#include "Components/HitmenHealthComponent.h"
#include "Components/CapsuleComponent.h"
#include "Data/HitmenAnimSet.h"
#include "Core/HitmenTeamLibrary.h"
#include "Weapons/HitmenCombatLibrary.h"
#include "AI/HitmenAISubsystem.h"
#include "Data/HitmenSoundSet.h"
#include "NiagaraFunctionLibrary.h"
#include "Hitmen.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/OverlapResult.h"
#include "Animation/AnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

UHitmenMeleeComponent::UHitmenMeleeComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UHitmenMeleeComponent::Punch()
{
	if (GetWorld()->GetTimeSeconds() - LastPunchTime < PunchCooldown)
	{
		return;
	}
	LastPunchTime = GetWorld()->GetTimeSeconds();
	// Predicted on the puncher: arms show at once, the server confirms the hit.
	PlayPunchLocal();
	FHitResult Hit;
	if (SweepPunch(Hit))
	{
		// The fist lands about a third of the way into the jab.
		const FVector Impact = Hit.ImpactPoint;
		TWeakObjectPtr<UHitmenMeleeComponent> WeakThis(this);
		FTimerHandle Handle;
		GetWorld()->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [WeakThis, Impact]()
		{
			if (WeakThis.IsValid())
			{
				WeakThis->PlayPunchHitLocal(Impact);
			}
		}), FMath::Max(0.01f, FMath::Clamp(PunchCooldown * 0.8f, 0.25f, 0.45f) * 0.34f), false);
	}
	Server_Punch();
}

bool UHitmenMeleeComponent::SweepPunch(FHitResult& OutHit) const
{
	APawn* Pawn = Cast<APawn>(GetOwner());
	if (!Pawn)
	{
		return false;
	}
	FVector Origin, Direction;
	UHitmenCombatLibrary::GetAimPoint(Pawn, Origin, Direction);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(HitmenPunch), false, Pawn);
	return GetWorld()->SweepSingleByChannel(OutHit, Origin, Origin + Direction * PunchRange, FQuat::Identity, HITMEN_TRACE_WEAPON, FCollisionShape::MakeSphere(PunchRadius), Params)
		&& UHitmenTeamLibrary::AreHostile(Pawn, OutHit.GetActor());
}

void UHitmenMeleeComponent::PlayPunchHitLocal(const FVector& HitLocation)
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	UHitmenSoundLibrary::PlayHitmenSoundAt(this, EHitmenSound::MeleeHit, HitLocation);
	if (PunchHitFX)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, PunchHitFX, HitLocation, FRotator::ZeroRotator, FVector(PunchHitFXScale));
	}
	if (AHitmenPlayerCharacter* Player = Cast<AHitmenPlayerCharacter>(GetOwner()); Player && Player->IsLocallyControlled())
	{
		Player->PlayMeleeHitFeedback(PunchHitShake, PunchHitFOVKick, PunchHitStop);
	}
}

void UHitmenMeleeComponent::PlayPunchLocal()
{
	AHitmenCharacterBase* Character = Cast<AHitmenCharacterBase>(GetOwner());
	if (!Character || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const UHitmenAnimSet* Set = Character->GetAnimSet();
	const float Length = Character->PlayCosmeticMontage(Set ? Set->PunchMontage.Get() : nullptr, PunchPlayRate);
	if (AHitmenPlayerCharacter* Player = Cast<AHitmenPlayerCharacter>(Character); Player && Player->IsLocallyControlled())
	{
		// First person: a quick jab of one fist (procedural), alternating left and right.
		Player->PlayFirstPersonAction(EHitmenFPAction::Punch, FMath::Clamp(PunchCooldown * 0.8f, 0.25f, 0.45f));
		Player->ShowFirstPersonArms(FMath::Max(Length / FMath::Max(PunchPlayRate, 0.1f), PunchCooldown) + 0.2f);
	}
	UHitmenSoundLibrary::PlayHitmenSoundAt(this, EHitmenSound::PunchWhoosh, Character->GetPawnViewLocation() + Character->GetActorForwardVector() * 40.f);
	Juice_OnPunch();
}

void UHitmenMeleeComponent::Server_Punch_Implementation()
{
	APawn* Pawn = Cast<APawn>(GetOwner());
	if (!Pawn)
	{
		return;
	}
	FVector Origin, Direction;
	UHitmenCombatLibrary::GetAimPoint(Pawn, Origin, Direction);
	FHitResult Hit;
	const bool bHit = SweepPunch(Hit);
	if (bHit)
	{
		UGameplayStatics::ApplyPointDamage(Hit.GetActor(), PunchDamage, Direction, Hit, Pawn->GetController(), Pawn, UDamageType::StaticClass());
	}
	if (PunchNoiseRadius > 0.f)
	{
		UHitmenAISubsystem::ReportNoise(this, Pawn->GetActorLocation(), PunchNoiseRadius, Pawn, EHitmenNoiseType::Combat);
	}
	Multicast_PlayPunch(bHit, bHit ? FVector(Hit.ImpactPoint) : FVector::ZeroVector);
}

void UHitmenMeleeComponent::Multicast_PlayPunch_Implementation(bool bHit, FVector_NetQuantize HitLocation)
{
	// The puncher already played it (prediction).
	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (Pawn && Pawn->IsLocallyControlled() && Pawn->IsPlayerControlled())
	{
		return;
	}
	PlayPunchLocal();
	if (bHit)
	{
		PlayPunchHitLocal(HitLocation);
	}
}

bool UHitmenMeleeComponent::IsValidStealthKillVictim(const AHitmenCharacterBase* Victim) const
{
	const AActor* Owner = GetOwner();
	if (!Victim || Victim == Owner || Victim->IsDead() || !UHitmenTeamLibrary::AreHostile(Owner, Victim))
	{
		return false;
	}
	const FVector VictimToAttacker = Owner->GetActorLocation() - Victim->GetActorLocation();
	if (VictimToAttacker.Size() > StealthKillRange)
	{
		return false;
	}
	// The attacker must face the victim; any side of the victim is fine as long as it is not onto the attacker.
	if (FVector::DotProduct(Owner->GetActorForwardVector(), -VictimToAttacker.GetSafeNormal2D()) < 0.4f)
	{
		return false;
	}
	return Victim->CanBeTakenDownBy(Owner);
}

AHitmenCharacterBase* UHitmenMeleeComponent::FindStealthKillTarget() const
{
	const AActor* Owner = GetOwner();
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(HitmenStealthKill), false, Owner);
	GetWorld()->OverlapMultiByChannel(Overlaps, Owner->GetActorLocation(), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(StealthKillRange), Params);
	AHitmenCharacterBase* Best = nullptr;
	float BestDistance = TNumericLimits<float>::Max();
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AHitmenCharacterBase* Candidate = Cast<AHitmenCharacterBase>(Overlap.GetActor());
		if (IsValidStealthKillVictim(Candidate))
		{
			const float Distance = FVector::DistSquared(Owner->GetActorLocation(), Candidate->GetActorLocation());
			if (Distance < BestDistance)
			{
				BestDistance = Distance;
				Best = Candidate;
			}
		}
	}
	return Best;
}

bool UHitmenMeleeComponent::TryStealthKill()
{
	if (AHitmenCharacterBase* Victim = FindStealthKillTarget())
	{
		Server_StealthKill(Victim);
		return true;
	}
	return false;
}

bool UHitmenMeleeComponent::IsValidAirTakedownVictim(const AHitmenCharacterBase* Victim, float& OutHorizontal) const
{
	const ACharacter* Owner = Cast<ACharacter>(GetOwner());
	if (!bAirTakedowns || !Owner || !Victim || Victim == Owner || Victim->IsDead() || !UHitmenTeamLibrary::AreHostile(Owner, Victim))
	{
		return false;
	}
	const UCharacterMovementComponent* Movement = Owner->GetCharacterMovement();
	const bool bFalling = Movement && Movement->IsFalling();
	const bool bStanding = Movement && Movement->IsMovingOnGround();
	if (!bFalling && !bStanding)
	{
		return false;
	}
	const float OwnerFeet = Owner->GetActorLocation().Z - Owner->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const float VictimFeet = Victim->GetActorLocation().Z - Victim->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const float Drop = OwnerFeet - VictimFeet;
	if (Drop < AirTakedownMinDrop || Drop > AirTakedownMaxDrop)
	{
		return false;
	}
	const FVector ToVictim = Victim->GetActorLocation() - Owner->GetActorLocation();
	OutHorizontal = ToVictim.Size2D();
	if (bFalling ? OutHorizontal > AirTakedownMaxHorizontal : OutHorizontal > AirTakedownLedgeReach)
	{
		return false;
	}
	// From a ledge: only a victim in front (where you look).
	if (bStanding)
	{
		const FVector View = Owner->GetControlRotation().Vector().GetSafeNormal2D();
		if (OutHorizontal > 40.f && FVector::DotProduct(View, ToVictim.GetSafeNormal2D()) < 0.5f)
		{
			return false;
		}
	}
	// A clear way down to it (no floor, rail or roof between).
	FCollisionQueryParams Params(SCENE_QUERY_STAT(HitmenAirTakedown), false, Owner);
	Params.AddIgnoredActor(Victim);
	if (GetWorld()->SweepTestByChannel(Owner->GetActorLocation(), Victim->GetActorLocation() + FVector(0.f, 0.f, 40.f), FQuat::Identity, ECC_Visibility,
		FCollisionShape::MakeSphere(25.f), Params))
	{
		return false;
	}
	return Victim->CanBeTakenDownBy(Owner);
}

AHitmenCharacterBase* UHitmenMeleeComponent::FindAirTakedownTarget() const
{
	const ACharacter* Owner = Cast<ACharacter>(GetOwner());
	if (!bAirTakedowns || !Owner || bTakedownActive)
	{
		return nullptr;
	}
	// Everyone in a box under the attacker: as wide as the ledge reach, from the smallest to the largest drop.
	const float Reach = FMath::Max(AirTakedownMaxHorizontal, AirTakedownLedgeReach);
	const float HalfDepth = (AirTakedownMaxDrop - AirTakedownMinDrop) * 0.5f + 100.f;
	const FVector Center = Owner->GetActorLocation() - FVector(0.f, 0.f, (AirTakedownMinDrop + AirTakedownMaxDrop) * 0.5f);
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(HitmenAirTakedownFind), false, Owner);
	GetWorld()->OverlapMultiByChannel(Overlaps, Center, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeBox(FVector(Reach, Reach, HalfDepth)), Params);
	AHitmenCharacterBase* Best = nullptr;
	float BestHorizontal = TNumericLimits<float>::Max();
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AHitmenCharacterBase* Candidate = Cast<AHitmenCharacterBase>(Overlap.GetActor());
		float Horizontal = 0.f;
		if (Candidate && IsValidAirTakedownVictim(Candidate, Horizontal) && Horizontal < BestHorizontal)
		{
			BestHorizontal = Horizontal;
			Best = Candidate;
		}
	}
	return Best;
}

bool UHitmenMeleeComponent::TryAirTakedown()
{
	if (AHitmenCharacterBase* Victim = FindAirTakedownTarget())
	{
		Server_AirTakedown(Victim);
		return true;
	}
	return false;
}

void UHitmenMeleeComponent::Server_AirTakedown_Implementation(AHitmenCharacterBase* Victim)
{
	float Horizontal = 0.f;
	ACharacter* Attacker = Cast<ACharacter>(GetOwner());
	if (bTakedownActive || !Attacker || !IsValidAirTakedownVictim(Victim, Horizontal))
	{
		return;
	}
	// Drop onto the victim: the attacker falls to the strike spot just behind it (same feet height), the victim is
	// held, the strike lands with the attacker and the victim dies on it.
	bTakedownActive = true;
	FVector Approach = (Victim->GetActorLocation() - Attacker->GetActorLocation()).GetSafeNormal2D();
	if (Approach.IsNearlyZero())
	{
		Approach = Attacker->GetActorForwardVector().GetSafeNormal2D();
	}
	const float FeetOffset = Attacker->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - Victim->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector Hold = Victim->GetActorLocation() - Approach * StealthKillHoldDistance + FVector(0.f, 0.f, FeetOffset);
	const float DropTime = FMath::Clamp(FVector::Dist(Attacker->GetActorLocation(), Hold) / FMath::Max(100.f, AirTakedownDropSpeed), 0.2f, 0.7f);
	BlendVictim = Victim;
	BlendFrom = Attacker->GetActorLocation();
	BlendTo = Hold;
	BlendStart = GetWorld()->GetTimeSeconds();
	BlendDuration = DropTime;
	bBlendIsDrop = true;
	// Moved by the server along the drop: no gravity fighting it.
	Attacker->GetCharacterMovement()->StopMovementImmediately();
	Attacker->GetCharacterMovement()->SetMovementMode(MOVE_Flying);
	GetWorld()->GetTimerManager().SetTimer(TakedownBlendTimer, this, &UHitmenMeleeComponent::UpdateTakedownBlend, 1.f / 60.f, true);
	if (AController* AttackerController = Attacker->GetController())
	{
		AttackerController->SetIgnoreMoveInput(true);
		Client_BlendView(Approach.Rotation().Yaw, -25.f, DropTime);
	}
	if (AController* VictimController = Victim->GetController())
	{
		VictimController->StopMovement();
		VictimController->SetIgnoreMoveInput(true);
	}
	Victim->GetCharacterMovement()->StopMovementImmediately();
	Victim->GetCharacterMovement()->DisableMovement();
	Multicast_PlayAirTakedown(Victim, DropTime);

	const TWeakObjectPtr<AHitmenCharacterBase> WeakVictim(Victim);
	GetWorld()->GetTimerManager().SetTimer(TakedownStrikeTimer, FTimerDelegate::CreateUObject(this, &UHitmenMeleeComponent::FinishStealthKill, WeakVictim), DropTime + 0.02f, false);
	GetWorld()->GetTimerManager().SetTimer(TakedownEndTimer, FTimerDelegate::CreateUObject(this, &UHitmenMeleeComponent::EndTakedown, WeakVictim), DropTime + FMath::Max(0.1f, AirTakedownRecoverTime), false);
}

void UHitmenMeleeComponent::Multicast_PlayAirTakedown_Implementation(AHitmenCharacterBase* Victim, float DropTime)
{
	AHitmenCharacterBase* Attacker = Cast<AHitmenCharacterBase>(GetOwner());
	const UHitmenAnimSet* AnimSet = Attacker ? Attacker->GetAnimSet() : nullptr;
	if (Attacker && AnimSet)
	{
		UAnimMontage* AttackMontage = AnimSet->StealthKillAttackerMontage ? AnimSet->StealthKillAttackerMontage.Get() : AnimSet->PunchMontage.Get();
		const float Length = Attacker->PlayCosmeticMontage(AttackMontage, 1.f);
		if (AHitmenPlayerCharacter* Player = Cast<AHitmenPlayerCharacter>(Attacker); Player && Player->IsLocallyControlled())
		{
			Player->PlayFirstPersonAction(EHitmenFPAction::Takedown, DropTime + AirTakedownRecoverTime);
			Player->ShowFirstPersonArms(FMath::Max(Length, DropTime + AirTakedownRecoverTime) + 0.2f);
			// The hit lands with the body: a hard shake then.
			const float Shake = AirTakedownLandingShake;
			TWeakObjectPtr<AHitmenPlayerCharacter> WeakPlayer(Player);
			FTimerHandle Handle;
			GetWorld()->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(Player, [WeakPlayer, Shake]()
			{
				if (WeakPlayer.IsValid())
				{
					WeakPlayer->AddCameraShake(Shake, 0.3f);
				}
			}), FMath::Max(0.01f, DropTime), false);
		}
	}
	const UHitmenAnimSet* VictimSet = Victim ? Victim->GetAnimSet() : nullptr;
	if (Victim && VictimSet)
	{
		UAnimMontage* VictimMontage = VictimSet->StealthKillVictimMontage ? VictimSet->StealthKillVictimMontage.Get() : VictimSet->HitReactMontage.Get();
		Victim->PlayCosmeticMontage(VictimMontage, 1.f);
	}
	Juice_OnAirTakedown(Victim);
}

void UHitmenMeleeComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UHitmenMeleeComponent, bTakedownActive);
}

void UHitmenMeleeComponent::Server_StealthKill_Implementation(AHitmenCharacterBase* Victim)
{
	if (bTakedownActive || !IsValidStealthKillVictim(Victim))
	{
		return;
	}
	ACharacter* Attacker = Cast<ACharacter>(GetOwner());
	if (!Attacker)
	{
		return;
	}
	// A takedown, not an instant kill: both bodies freeze, the attacker steps in behind the
	// victim facing it, the montages play, and the victim dies on the strike.
	bTakedownActive = true;
	// The attacker keeps its approach side and blends to the hold distance, turning to the victim: no snap.
	const FVector Approach = (Victim->GetActorLocation() - Attacker->GetActorLocation()).GetSafeNormal2D();
	const FVector Hold = Victim->GetActorLocation() - Approach * StealthKillHoldDistance;
	BlendVictim = Victim;
	BlendFrom = Attacker->GetActorLocation();
	BlendTo = FVector(Hold.X, Hold.Y, Attacker->GetActorLocation().Z);
	BlendStart = GetWorld()->GetTimeSeconds();
	BlendDuration = TakedownBlendTime;
	bBlendIsDrop = false;
	GetWorld()->GetTimerManager().SetTimer(TakedownBlendTimer, this, &UHitmenMeleeComponent::UpdateTakedownBlend, 1.f / 60.f, true);
	const float TargetYaw = Approach.Rotation().Yaw;
	if (AController* AttackerController = Attacker->GetController())
	{
		AttackerController->SetIgnoreMoveInput(true);
		Client_BlendView(TargetYaw, -8.f, TakedownBlendTime);
	}
	Attacker->GetCharacterMovement()->StopMovementImmediately();
	if (AController* VictimController = Victim->GetController())
	{
		VictimController->StopMovement();
		VictimController->SetIgnoreMoveInput(true);
	}
	Victim->GetCharacterMovement()->StopMovementImmediately();
	Victim->GetCharacterMovement()->DisableMovement();
	Multicast_PlayStealthKill(Victim);

	const TWeakObjectPtr<AHitmenCharacterBase> WeakVictim(Victim);
	GetWorld()->GetTimerManager().SetTimer(TakedownStrikeTimer, FTimerDelegate::CreateUObject(this, &UHitmenMeleeComponent::FinishStealthKill, WeakVictim), FMath::Max(0.01f, StealthKillStrikeTime), false);
	GetWorld()->GetTimerManager().SetTimer(TakedownEndTimer, FTimerDelegate::CreateUObject(this, &UHitmenMeleeComponent::EndTakedown, WeakVictim), FMath::Max(StealthKillStrikeTime + 0.05f, StealthKillDuration), false);
}

void UHitmenMeleeComponent::FinishStealthKill(TWeakObjectPtr<AHitmenCharacterBase> Victim)
{
	if (Victim.IsValid() && !Victim->IsDead())
	{
		Victim->GetHealth()->Kill(GetOwner(), GetOwner(), false);
	}
}

void UHitmenMeleeComponent::EndTakedown(TWeakObjectPtr<AHitmenCharacterBase> Victim)
{
	bTakedownActive = false;
	if (const APawn* Attacker = Cast<APawn>(GetOwner()))
	{
		if (AController* AttackerController = Attacker->GetController())
		{
			AttackerController->SetIgnoreMoveInput(false);
		}
	}
	// After a drop: back on its feet (it was moved without gravity).
	if (bBlendIsDrop)
	{
		bBlendIsDrop = false;
		if (ACharacter* Character = Cast<ACharacter>(GetOwner()))
		{
			Character->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
		}
	}
	// A victim that somehow survived gets its legs back.
	if (Victim.IsValid() && !Victim->IsDead())
	{
		Victim->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		if (AController* VictimController = Victim->GetController())
		{
			VictimController->SetIgnoreMoveInput(false);
		}
	}
}

void UHitmenMeleeComponent::Multicast_PlayStealthKill_Implementation(AHitmenCharacterBase* Victim)
{
	AHitmenCharacterBase* Attacker = Cast<AHitmenCharacterBase>(GetOwner());
	const UHitmenAnimSet* AnimSet = Attacker ? Attacker->GetAnimSet() : nullptr;
	if (Attacker && AnimSet)
	{
		// Body and first-person arms (PlayCosmeticMontage covers both): the owner sees the strike.
		UAnimMontage* AttackMontage = AnimSet->StealthKillAttackerMontage ? AnimSet->StealthKillAttackerMontage.Get() : AnimSet->PunchMontage.Get();
		const float Length = Attacker->PlayCosmeticMontage(AttackMontage, 1.f);
		if (AHitmenPlayerCharacter* Player = Cast<AHitmenPlayerCharacter>(Attacker); Player && Player->IsLocallyControlled())
		{
			Player->PlayFirstPersonAction(EHitmenFPAction::Takedown, FMath::Max(StealthKillDuration, 0.6f));
			Player->ShowFirstPersonArms(FMath::Max(Length, StealthKillDuration) + 0.2f);
			Player->AddCameraShake(0.6f, 0.25f);
		}
	}
	const UHitmenAnimSet* VictimSet = Victim ? Victim->GetAnimSet() : nullptr;
	if (Victim && VictimSet)
	{
		UAnimMontage* VictimMontage = VictimSet->StealthKillVictimMontage ? VictimSet->StealthKillVictimMontage.Get() : VictimSet->HitReactMontage.Get();
		Victim->PlayCosmeticMontage(VictimMontage, 1.f);
	}
	Juice_OnStealthKill(Victim);
}

void UHitmenMeleeComponent::UpdateTakedownBlend()
{
	ACharacter* Attacker = Cast<ACharacter>(GetOwner());
	const float T = BlendDuration > 0.f ? FMath::Clamp((GetWorld()->GetTimeSeconds() - BlendStart) / BlendDuration, 0.f, 1.f) : 1.f;
	if (Attacker)
	{
		const float Ease = FMath::InterpEaseInOut(0.f, 1.f, T, 2.f);
		FVector Location = FMath::Lerp(BlendFrom, BlendTo, Ease);
		if (bBlendIsDrop)
		{
			// A drop: across at a steady pace, down like a falling body (slow, then fast).
			Location = FVector(FMath::Lerp(BlendFrom.X, BlendTo.X, T), FMath::Lerp(BlendFrom.Y, BlendTo.Y, T), FMath::Lerp(BlendFrom.Z, BlendTo.Z, T * T));
		}
		const FVector ToVictim = BlendVictim.IsValid() ? (BlendVictim->GetActorLocation() - Location).GetSafeNormal2D() : Attacker->GetActorForwardVector();
		const FRotator Current = Attacker->GetActorRotation();
		Attacker->SetActorLocationAndRotation(Location, FMath::Lerp(Current, FRotator(0.f, ToVictim.Rotation().Yaw, 0.f), Ease), !bBlendIsDrop);
	}
	if (T >= 1.f)
	{
		GetWorld()->GetTimerManager().ClearTimer(TakedownBlendTimer);
	}
}

void UHitmenMeleeComponent::Client_BlendView_Implementation(float TargetYaw, float TargetPitch, float Duration)
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	AController* Controller = Pawn ? Pawn->GetController() : nullptr;
	if (!Controller)
	{
		return;
	}
	ViewBlendFrom = Controller->GetControlRotation();
	ViewBlendTo = FRotator(TargetPitch, TargetYaw, 0.f);
	ViewBlendStart = GetWorld()->GetTimeSeconds();
	ViewBlendDuration = Duration;
	GetWorld()->GetTimerManager().SetTimer(ViewBlendTimer, this, &UHitmenMeleeComponent::UpdateViewBlend, 1.f / 120.f, true);
	UpdateViewBlend();
}

void UHitmenMeleeComponent::UpdateViewBlend()
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	AController* Controller = Pawn ? Pawn->GetController() : nullptr;
	const float T = ViewBlendDuration > 0.f ? FMath::Clamp((GetWorld()->GetTimeSeconds() - ViewBlendStart) / ViewBlendDuration, 0.f, 1.f) : 1.f;
	if (Controller)
	{
		const FQuat Blended = FQuat::Slerp(ViewBlendFrom.Quaternion(), ViewBlendTo.Quaternion(), FMath::InterpEaseInOut(0.f, 1.f, T, 2.f));
		Controller->SetControlRotation(Blended.Rotator());
	}
	if (T >= 1.f)
	{
		GetWorld()->GetTimerManager().ClearTimer(ViewBlendTimer);
	}
}
