// Hitmen — AI coordination

#include "AI/HitmenAISubsystem.h"
#include "AI/HitmenAlertComponent.h"
#include "AI/HitmenAIController.h"
#include "Abilities/HitmenAbilityActors.h"
#include "Characters/HitmenCharacterBase.h"
#include "Characters/HitmenNPC.h"
#include "Characters/HitmenPlayerCharacter.h"
#include "StatusEffects/HitmenStatusEffectComponent.h"
#include "Framework/HitmenGameModeBase.h"
#include "Framework/HitmenPlayerController.h"
#include "Interaction/HitmenScanRegistry.h"
#include "World/Interactables/HitmenStealth.h"
#include "Data/HitmenMatchRules.h"
#include "Core/HitmenTeamLibrary.h"
#include "GameFramework/PlayerState.h"
#include "NavigationSystem.h"
#include "NavigationPath.h"
#include "EngineUtils.h"
#include "Data/HitmenBarkSet.h"
#include "Core/HitmenGameSettings.h"
#include "UI/HitmenUIEventSubsystem.h"
#include "Data/HitmenSoundSet.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"

const FName UHitmenAISubsystem::HidingSpotTag = TEXT("HitmenHidingSpot");

namespace
{
	/** Vertical offsets of the hearing test (ear above the NPC pivot, source above the noise point). */
	constexpr float HearingEarHeight = 60.f;
	constexpr float HearingSourceHeight = 30.f;
	// Height difference that does not count toward hearing distance (about one storey).
	constexpr float HearingFreeHeight = 200.f;

	bool IsDeadCharacter(const AActor* Actor)
	{
		const AHitmenCharacterBase* Character = Cast<AHitmenCharacterBase>(Actor);
		return Character && Character->IsDead();
	}

	APlayerState* GetTargetPlayerState(const AActor* Target)
	{
		const APawn* Pawn = Cast<APawn>(Target);
		return Pawn ? Pawn->GetPlayerState() : nullptr;
	}

	bool IsSniperActor(const AActor* Actor)
	{
		const AHitmenNPC* NPC = Cast<AHitmenNPC>(Actor);
		return NPC && NPC->IsSniper();
	}
}

UHitmenAISubsystem* UHitmenAISubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UHitmenAISubsystem>() : nullptr;
}

const UHitmenMatchRules& UHitmenAISubsystem::GetRules(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const AHitmenGameModeBase* GM = World ? World->GetAuthGameMode<AHitmenGameModeBase>() : nullptr;
	const UHitmenMatchRules* Rules = GM ? GM->GetRules() : nullptr;
	return Rules ? *Rules : *GetDefault<UHitmenMatchRules>();
}

void UHitmenAISubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	// One pass at begin play (not per search): placed lockers, tall grass and tagged props.
	for (TActorIterator<AActor> It(&InWorld); It; ++It)
	{
		AActor* Actor = *It;
		if (Actor && (Actor->IsA<AHitmenTallGrass>() || Actor->IsA<AHitmenHidingSpot>() || Actor->ActorHasTag(HidingSpotTag)))
		{
			HidingSpots.AddUnique(Actor);
		}
	}
}

void UHitmenAISubsystem::RegisterAlert(UHitmenAlertComponent* Alert)
{
	if (UHitmenAISubsystem* AI = Get(Alert)) { AI->Alerts.AddUnique(Alert); }
}

void UHitmenAISubsystem::UnregisterAlert(UHitmenAlertComponent* Alert)
{
	if (UHitmenAISubsystem* AI = Get(Alert))
	{
		AI->Alerts.Remove(Alert);
		AI->UpdateSearcher(Alert, nullptr, FVector::ZeroVector);
	}
}

void UHitmenAISubsystem::RegisterSmoke(AHitmenSmokeCloud* Smoke)
{
	if (UHitmenAISubsystem* AI = Get(Smoke)) { AI->Smokes.AddUnique(Smoke); }
}

void UHitmenAISubsystem::UnregisterSmoke(AHitmenSmokeCloud* Smoke)
{
	if (UHitmenAISubsystem* AI = Get(Smoke)) { AI->Smokes.Remove(Smoke); }
}

void UHitmenAISubsystem::RegisterDarkZone(UObject* Zone)
{
	if (UHitmenAISubsystem* AI = Get(Zone)) { AI->DarkZones.AddUnique(Zone); }
}

void UHitmenAISubsystem::UnregisterDarkZone(UObject* Zone)
{
	if (UHitmenAISubsystem* AI = Get(Zone)) { AI->DarkZones.Remove(Zone); }
}

void UHitmenAISubsystem::RegisterHidingSpot(AActor* Spot)
{
	if (UHitmenAISubsystem* AI = Get(Spot)) { AI->HidingSpots.AddUnique(Spot); }
}

void UHitmenAISubsystem::UnregisterHidingSpot(AActor* Spot)
{
	if (UHitmenAISubsystem* AI = Get(Spot)) { AI->HidingSpots.Remove(Spot); }
}

TArray<UHitmenAlertComponent*> UHitmenAISubsystem::GetAlertComponents() const
{
	TArray<UHitmenAlertComponent*> Result;
	for (const TWeakObjectPtr<UHitmenAlertComponent>& Weak : Alerts)
	{
		if (UHitmenAlertComponent* Alert = Weak.Get())
		{
			Result.Add(Alert);
		}
	}
	return Result;
}

int32 UHitmenAISubsystem::CountOccludingWalls(const FVector& From, const FVector& To, const AActor* IgnoreA, const AActor* IgnoreB, int32 MaxWalls) const
{
	FCollisionQueryParams Params(SCENE_QUERY_STAT(HitmenAIWalls), false);
	Params.AddIgnoredActor(IgnoreA);
	Params.AddIgnoredActor(IgnoreB);
	const FVector Dir = (To - From).GetSafeNormal();
	FVector Start = From;
	int32 Walls = 0;
	while (Walls < MaxWalls)
	{
		FHitResult Hit;
		if (!GetWorld()->LineTraceSingleByChannel(Hit, Start, To, ECC_Visibility, Params))
		{
			break;
		}
		++Walls;
		// Step through the wall: trace back from the far side to find where it ends.
		FHitResult Exit;
		const FVector Probe = Hit.ImpactPoint + Dir * 200.f;
		if (GetWorld()->LineTraceSingleByChannel(Exit, Probe, Hit.ImpactPoint, ECC_Visibility, Params) && Exit.bBlockingHit)
		{
			Start = Exit.ImpactPoint + Dir * 2.f;
		}
		else
		{
			Start = Probe;
		}
		if (FVector::DotProduct(To - Start, Dir) <= 0.f)
		{
			break;
		}
	}
	return Walls;
}

bool UHitmenAISubsystem::HasLineOfSight(const FVector& From, const FVector& To, const AActor* IgnoreA, const AActor* IgnoreB) const
{
	FCollisionQueryParams Params(SCENE_QUERY_STAT(HitmenAILOS), false);
	Params.AddIgnoredActor(IgnoreA);
	Params.AddIgnoredActor(IgnoreB);
	FHitResult Hit;
	return !GetWorld()->LineTraceSingleByChannel(Hit, From, To, ECC_Visibility, Params);
}

// ---------------------------------------------------------------------------------------------
// UI
// ---------------------------------------------------------------------------------------------

TArray<FHitmenAlertSnapshot> UHitmenAISubsystem::GetAlertSnapshots(bool bOnlyAlerted) const
{
	TArray<FHitmenAlertSnapshot> Result;
	Result.Reserve(Alerts.Num());
	for (const TWeakObjectPtr<UHitmenAlertComponent>& Weak : Alerts)
	{
		const UHitmenAlertComponent* Alert = Weak.Get();
		const AActor* Owner = Alert ? Alert->GetOwner() : nullptr;
		if (!Owner || IsDeadCharacter(Owner))
		{
			continue;
		}
		if (bOnlyAlerted && Alert->GetAlertState() == EHitmenAlertState::Unaware)
		{
			continue;
		}
		FHitmenAlertSnapshot& Snapshot = Result.AddDefaulted_GetRef();
		Snapshot.Location = Owner->GetActorLocation();
		Snapshot.AlertState = Alert->GetAlertState();
		Snapshot.bCallingReinforcements = Alert->IsCallingReinforcements();
		Snapshot.Suspicion = Alert->GetSuspicion();
		Snapshot.TargetPlayerState = GetTargetPlayerState(Alert->GetTarget());
	}
	return Result;
}

void UHitmenAISubsystem::NotifyAlertChanged(const UHitmenAlertComponent* Alert)
{
	if (const AActor* Owner = Alert ? Alert->GetOwner() : nullptr)
	{
		OnAlertChanged.Broadcast(Owner->GetActorLocation(), Alert->GetAlertState(), GetTargetPlayerState(Alert->GetTarget()));
	}
}

void UHitmenAISubsystem::NotifyCallingChanged(const UHitmenAlertComponent* Alert)
{
	if (const AActor* Owner = Alert ? Alert->GetOwner() : nullptr)
	{
		OnReinforcementCallChanged.Broadcast(Owner->GetActorLocation(), Alert->IsCallingReinforcements());
	}
}

// ---------------------------------------------------------------------------------------------
// Noise
// ---------------------------------------------------------------------------------------------

void UHitmenAISubsystem::ReportNoise(const UObject* WorldContext, const FVector& Location, float Radius, AActor* Instigator, EHitmenNoiseType Type)
{
	ReportNoiseHeardAt(WorldContext, Location, Location, Radius, Instigator, Type);
}

void UHitmenAISubsystem::ReportNoiseHeardAt(const UObject* WorldContext, const FVector& Location, const FVector& HeardAt, float Radius, AActor* Instigator, EHitmenNoiseType Type)
{
	UHitmenAISubsystem* AI = Get(WorldContext);
	if (!AI || Radius <= 0.f || AI->GetWorld()->GetNetMode() == NM_Client)
	{
		return;
	}
	const UHitmenMatchRules& Rules = GetRules(AI);
	// Explosions shake the walls: they carry through them better than any other noise.
	const float Occlusion = Type == EHitmenNoiseType::Explosion ? Rules.ExplosionOcclusionMultiplier : Rules.OcclusionMultiplier;
	// Same cap for every noise type (gunshots and explosions included); designers may override per type.
	int32 MaxResponders = Rules.MaxNoiseResponders;
	if (const int32* Override = Rules.NoiseResponderOverrides.Find(Type))
	{
		MaxResponders = *Override;
	}
	MaxResponders = FMath::Max(0, MaxResponders);

	struct FListener { UHitmenAlertComponent* Alert; float Distance; };
	TArray<FListener> Listeners;
	for (UHitmenAlertComponent* Alert : AI->GetAlertComponents())
	{
		AActor* NPC = Alert->GetOwner();
		if (!NPC || NPC == Instigator || IsDeadCharacter(NPC))
		{
			continue;
		}
		// Deaf, asleep or busy shooting a visible target: must not use up a responder slot.
		if (!Alert->WouldReactToNoise())
		{
			continue;
		}
		// Friendly footsteps are not suspicious.
		if (Type == EHitmenNoiseType::Footstep && !UHitmenTeamLibrary::AreHostile(NPC, Instigator))
		{
			continue;
		}
		const FVector Ear = NPC->GetActorLocation() + FVector::UpVector * HearingEarHeight;
		// Hearing distance: horizontal, plus only the height beyond one storey (a step on the floor right
		// behind a guard is 1.5 m below its ear, yet right next to it).
		const float Distance = FVector::Dist2D(Location, Ear) + FMath::Max(0.f, FMath::Abs(Location.Z - Ear.Z) - HearingFreeHeight);
		if (Distance > Radius)
		{
			continue;
		}
		// Every wall in between cuts the radius again (one wall x0.45, two x0.2...); too many walls = silence.
		const int32 Walls = AI->CountOccludingWalls(Location + FVector::UpVector * HearingSourceHeight, Ear, Instigator, NPC, Rules.MaxOccludingWalls + 1);
		if (Walls > Rules.MaxOccludingWalls || Distance > Radius * FMath::Pow(Occlusion, static_cast<float>(Walls)))
		{
			continue;
		}
		Listeners.Add({ Alert, Distance });
	}
	Listeners.Sort([](const FListener& A, const FListener& B) { return A.Distance < B.Distance; });
	for (int32 Index = 0; Index < Listeners.Num() && Index < MaxResponders; ++Index)
	{
		Listeners[Index].Alert->HearNoise(HeardAt, Type, Instigator, Listeners[Index].Distance);
	}
}

void UHitmenAISubsystem::ReportShot(const UObject* WorldContext, const FVector& Origin, const FVector& End, bool bHit, float ReportRadius, float ImpactRadius, AActor* Shooter, const AActor* HitActor)
{
	UHitmenAISubsystem* AI = Get(WorldContext);
	if (!AI || AI->GetWorld()->GetNetMode() == NM_Client)
	{
		return;
	}
	const UHitmenMatchRules& Rules = GetRules(AI);
	int32 MaxResponders = Rules.MaxNoiseResponders;
	if (const int32* Override = Rules.NoiseResponderOverrides.Find(EHitmenNoiseType::Gunshot))
	{
		MaxResponders = *Override;
	}
	MaxResponders = FMath::Max(0, MaxResponders);

	struct FListener { UHitmenAlertComponent* Alert; float Distance; FVector Spot; bool bClose; };
	TArray<FListener> NearMisses;
	TArray<FListener> Listeners;
	for (UHitmenAlertComponent* Alert : AI->GetAlertComponents())
	{
		AActor* NPC = Alert->GetOwner();
		if (!NPC || NPC == Shooter || NPC == HitActor || IsDeadCharacter(NPC) || !Alert->WouldReactToNoise())
		{
			continue;
		}
		const FVector Ear = NPC->GetActorLocation() + FVector::UpVector * HearingEarHeight;
		const float ToShooter = FVector::Dist(Ear, Origin);
		// The bullet whizzed right by (or landed at its feet): heard whatever the walls, it is right here.
		const FVector OnPath = FMath::ClosestPointOnSegment(NPC->GetActorLocation(), Origin, End);
		const float PassDistance = FVector::Dist(OnPath, NPC->GetActorLocation());
		const bool bNearMiss = PassDistance <= Rules.NearMissRadius;
		if (bNearMiss)
		{
			// Where it landed, or where it whizzed by for a shot that flew on.
			NearMisses.Add({ Alert, PassDistance, bHit ? End : OnPath, true });
			continue;
		}
		// Heard from farther: where it landed, or a point down the shot (never the shooter).
		const FVector Spot = bHit ? End : Origin + (End - Origin).GetSafeNormal() * FMath::Min(FVector::Dist(Origin, End), 1500.f);
		// Otherwise the impact (or a loud report) heard through the walls like any noise.
		auto Hears = [&](const FVector& Source, float Radius)
		{
			if (Radius <= 0.f)
			{
				return false;
			}
			const float Distance = FVector::Dist2D(Source, Ear) + FMath::Max(0.f, FMath::Abs(Source.Z - Ear.Z) - HearingFreeHeight);
			if (Distance > Radius)
			{
				return false;
			}
			const int32 Walls = AI->CountOccludingWalls(Source + FVector::UpVector * HearingSourceHeight, Ear, Shooter, NPC, Rules.MaxOccludingWalls + 1);
			return Walls <= Rules.MaxOccludingWalls && Distance <= Radius * FMath::Pow(Rules.OcclusionMultiplier, static_cast<float>(Walls));
		};
		const bool bImpact = bHit && Hears(End, ImpactRadius);
		if (bImpact || Hears(Origin, ReportRadius))
		{
			Listeners.Add({ Alert, bImpact ? static_cast<float>(FVector::Dist(End, Ear)) : ToShooter, Spot, false });
		}
	}
	Listeners.Sort([](const FListener& A, const FListener& B) { return A.Distance < B.Distance; });
	for (const FListener& Near : NearMisses)
	{
		Near.Alert->HearShot(Near.Spot, Origin, Shooter, FVector::Dist(Near.Alert->GetOwner()->GetActorLocation(), Origin), true);
	}
	for (int32 Index = 0; Index < Listeners.Num() && Index < MaxResponders; ++Index)
	{
		const FListener& L = Listeners[Index];
		L.Alert->HearShot(L.Spot, Origin, Shooter, FVector::Dist(L.Alert->GetOwner()->GetActorLocation(), Origin), false);
	}
}

// ---------------------------------------------------------------------------------------------
// Kills
// ---------------------------------------------------------------------------------------------

void UHitmenAISubsystem::ReportKill(const UObject* WorldContext, AHitmenCharacterBase* Victim, AActor* Killer)
{
	UHitmenAISubsystem* AI = Get(WorldContext);
	if (!AI || !Victim || !Killer || AI->GetWorld()->GetNetMode() == NM_Client)
	{
		return;
	}
	const float Radius = GetRules(AI).WitnessKillRadius;

	for (UHitmenAlertComponent* Alert : AI->GetAlertComponents())
	{
		const AHitmenCharacterBase* Witness = Cast<AHitmenCharacterBase>(Alert->GetOwner());
		if (!Witness || Witness == Victim || Witness == Killer || Witness->IsDead())
		{
			continue;
		}
		if (FVector::Dist(Witness->GetPawnViewLocation(), Victim->GetActorLocation()) > Radius)
		{
			continue;
		}
		// Same test as live sight: range, cone, walls, smoke, darkness, invisible / hidden killer.
		const AHitmenAIController* Brain = Cast<AHitmenAIController>(Witness->GetController());
		if (!Brain)
		{
			continue;
		}
		const float Range = Brain->GetEffectiveSightRadius();
		const float HalfAngle = Brain->GetPeripheralVisionHalfAngle();
		if (AI->CanObserverSee(Witness, Killer, Range, HalfAngle, true))
		{
			Alert->WitnessKill(Killer);
		}
		else
		{
			// Saw (or heard, right next to it) a colleague drop without seeing who did it: the body is known, and the
			// witness takes cover from where the shot seemed to come from; a second death in a row makes it panic.
			const bool bSawDrop = AI->CanObserverSee(Witness, Victim, Range, HalfAngle, true);
			const bool bHeardDrop = FVector::Dist(Witness->GetActorLocation(), Victim->GetActorLocation()) <= Alert->GetAllyDeathHearRadius();
			if (bSawDrop && Victim->IsDiscoverableBody())
			{
				Alert->SeeBody(Victim);
			}
			if ((bSawDrop || bHeardDrop) && !UHitmenTeamLibrary::AreHostile(Witness, Victim) && UHitmenTeamLibrary::AreHostile(Witness, Killer))
			{
				Alert->RecordAllyDeath(Killer, Victim->GetActorLocation());
			}
		}
	}
}

// ---------------------------------------------------------------------------------------------
// Reinforcements
// ---------------------------------------------------------------------------------------------

void UHitmenAISubsystem::CallReinforcements(AActor* Caller, const FVector& Location, AActor* Target)
{
	const UHitmenMatchRules& Rules = GetRules(this);
	const float Radius = Rules.ReinforcementRadius;
	const int32 MaxResponders = Rules.ReinforcementMaxResponders;
	const FVector Origin = Caller ? Caller->GetActorLocation() : Location;

	struct FResponder { UHitmenAlertComponent* Alert; float Distance; };
	TArray<FResponder> Responders;
	for (UHitmenAlertComponent* Alert : GetAlertComponents())
	{
		const AHitmenCharacterBase* NPC = Cast<AHitmenCharacterBase>(Alert->GetOwner());
		if (!NPC || NPC == Caller || NPC->IsDead() || !Alert->WouldAnswerCall())
		{
			continue;
		}
		// Only NPCs that would fight that target answer (charmed allies are not sent after their side).
		if (Target && !UHitmenTeamLibrary::AreHostile(NPC, Target))
		{
			continue;
		}
		const float Distance = FVector::Dist(Origin, NPC->GetActorLocation());
		if (Distance <= Radius)
		{
			Responders.Add({ Alert, Distance });
		}
	}
	Responders.Sort([](const FResponder& A, const FResponder& B) { return A.Distance < B.Distance; });
	for (int32 Index = 0; Index < Responders.Num() && Index < MaxResponders; ++Index)
	{
		Responders[Index].Alert->ReceiveReinforcementCall(Location, Target);
	}
}

// ---------------------------------------------------------------------------------------------
// Sight
// ---------------------------------------------------------------------------------------------

bool UHitmenAISubsystem::IsSightBlocked(const FVector& Start, const FVector& End) const
{
	for (const TWeakObjectPtr<AHitmenSmokeCloud>& Weak : Smokes)
	{
		if (const AHitmenSmokeCloud* Smoke = Weak.Get(); Smoke && Smoke->BlocksSegment(Start, End))
		{
			return true;
		}
	}
	return false;
}

bool UHitmenAISubsystem::IsLocationDark(const FVector& Location) const
{
	for (const TWeakObjectPtr<UObject>& Weak : DarkZones)
	{
		if (const IHitmenDarkZone* Zone = Cast<IHitmenDarkZone>(Weak.Get()); Zone && Zone->IsLocationDark(Location))
		{
			return true;
		}
	}
	return false;
}

bool UHitmenAISubsystem::TryReportBody(const AActor* Body)
{
	if (!Body || ReportedBodies.Contains(Body))
	{
		return false;
	}
	ReportedBodies.Add(Body);
	return true;
}

bool UHitmenAISubsystem::TryClaimEvidence(const AActor* Evidence, const AActor* Claimer)
{
	if (!Evidence)
	{
		return false;
	}
	if (const TWeakObjectPtr<const AActor>* Owner = EvidenceClaims.Find(Evidence); Owner && Owner->IsValid() && Owner->Get() != Claimer)
	{
		const AHitmenCharacterBase* Holder = Cast<AHitmenCharacterBase>(Owner->Get());
		if (Holder && !Holder->IsDead())
		{
			return false;
		}
	}
	EvidenceClaims.Add(Evidence, Claimer);
	return true;
}

void UHitmenAISubsystem::ReportSighting(const AActor* Target, const FVector& Location)
{
	if (Target)
	{
		FSharedSighting& Sighting = SharedSightings.FindOrAdd(Target);
		Sighting.Location = Location;
		Sighting.Time = GetWorld()->GetTimeSeconds();
	}
}

bool UHitmenAISubsystem::GetSharedSighting(const AActor* Target, FVector& OutLocation, float& OutTime) const
{
	if (const FSharedSighting* Sighting = Target ? SharedSightings.Find(Target) : nullptr)
	{
		OutLocation = Sighting->Location;
		OutTime = Sighting->Time;
		return true;
	}
	return false;
}

void UHitmenAISubsystem::PlayBark(UHitmenAlertComponent* Alert)
{
	const AActor* Speaker = Alert ? Alert->GetOwner() : nullptr;
	const UWorld* World = Speaker ? Speaker->GetWorld() : nullptr;
	if (!World || World->GetNetMode() == NM_DedicatedServer || Alert->GetAlertReason() == EHitmenAlertReason::None)
	{
		return;
	}
	const UHitmenGameSettings* Settings = UHitmenGameSettings::Get();
	const UHitmenBarkSet* Barks = Settings->BarkSet.LoadSynchronous();
	const FHitmenBarkLines* Lines = Barks ? Barks->Lines.Find(Alert->GetAlertReason()) : nullptr;
	if (!Lines || Lines->Lines.Num() == 0)
	{
		return;
	}
	const int32 Index = FMath::RandRange(0, Lines->Lines.Num() - 1);
	FHitmenBarkView View;
	const AHitmenCharacterBase* SpeakerCharacter = Cast<AHitmenCharacterBase>(Speaker);
	View.Speaker = SpeakerCharacter && SpeakerCharacter->IsVIP() ? Barks->VIPSpeakerName : Barks->SpeakerName;
	View.Line = Lines->Lines[Index];
	View.Color = Alert->GetAlertColor() == EHitmenAlertColor::None ? Barks->CalmColor : HitmenAlert::ToLinearColor(Alert->GetAlertColor());
	View.Duration = Barks->SubtitleDuration;
	Alert->Juice_OnBark(Alert->GetAlertReason(), View.Line);
	if (Lines->Voices.IsValidIndex(Index) && Lines->Voices[Index])
	{
		UHitmenSoundLibrary::PlaySoundInSpace(Speaker, Lines->Voices[Index], Speaker->GetActorLocation() + FVector(0.f, 0.f, 70.f), EHitmenSoundSpace::World, 1.f, 1.f);
	}
	// Subtitles only for local players close enough to hear it (Hitman: nearby voices only).
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		if (!PC || !PC->IsLocalController())
		{
			continue;
		}
		const APawn* Listener = PC->GetPawn();
		const FVector Ear = Listener ? Listener->GetActorLocation() : (PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector);
		if (FVector::Dist(Ear, Speaker->GetActorLocation()) <= Barks->HearingDistance)
		{
			if (UHitmenUIEventSubsystem* UI = UHitmenUIEventSubsystem::Get(PC))
			{
				UI->PushBark(View);
			}
		}
	}
}

bool UHitmenAISubsystem::CanObserverSee(const APawn* Observer, const AActor* Target, float MaxRange, float HalfAngleDegrees, bool bTraceOcclusion) const
{
	if (!Observer || !Target)
	{
		return false;
	}
	// Players dropping in (and a moment after landing) are never spotted.
	if (const AHitmenPlayerCharacter* Player = Cast<AHitmenPlayerCharacter>(Target); Player && Player->IsIntroProtected())
	{
		return false;
	}
	FVector Eye;
	FRotator ViewRotation;
	Observer->GetActorEyesViewPoint(Eye, ViewRotation);
	// A body is where its ragdoll lies (its actor stayed where it died).
	FVector Point = Target->GetActorLocation();
	if (const AHitmenCharacterBase* Body = Cast<AHitmenCharacterBase>(Target); Body && Body->IsDead() && Body->GetMesh())
	{
		Point = Body->GetMesh()->GetBoneLocation(TEXT("pelvis"));
	}
	const FVector ToTarget = Point - Eye;
	if (MaxRange > 0.f && ToTarget.SizeSquared() > FMath::Square(MaxRange))
	{
		return false;
	}
	if (HalfAngleDegrees < 180.f)
	{
		const float CosHalf = FMath::Cos(FMath::DegreesToRadians(HalfAngleDegrees));
		if (FVector::DotProduct(ViewRotation.Vector(), ToTarget.GetSafeNormal()) < CosHalf)
		{
			return false;
		}
		// Up and down: an NPC sees far less above its eye line than around it (unless it is fighting that target).
		if (const AHitmenAIController* Brain = Cast<AHitmenAIController>(Observer->GetController()))
		{
			float MaxUp, MaxDown;
			Brain->GetSightElevationLimits(Target, MaxUp, MaxDown);
			const float Elevation = FMath::RadiansToDegrees(FMath::Atan2(ToTarget.Z, ToTarget.Size2D()));
			if (Elevation > MaxUp || -Elevation > MaxDown)
			{
				return false;
			}
		}
	}
	// Smoke between, blackout at either end.
	if (IsSightBlocked(Eye, Point) || IsLocationDark(Point) || IsLocationDark(Eye))
	{
		return false;
	}
	if (const AHitmenCharacterBase* Character = Cast<AHitmenCharacterBase>(Target))
	{
		const UHitmenStatusEffectComponent* Status = Character->GetStatusEffects();
		if (!Character->IsDead() && Status && Status->IsHiddenFromSight())
		{
			return false;
		}
	}
	return !bTraceOcclusion || HasLineOfSight(Eye, Point, Observer, Target);
}

// ---------------------------------------------------------------------------------------------
// Flanking
// ---------------------------------------------------------------------------------------------

FVector UHitmenAISubsystem::GetFlankLocation(const AActor* NPC, const AActor* Target, float PreferredDistance) const
{
	if (!NPC || !Target)
	{
		return NPC ? NPC->GetActorLocation() : FVector::ZeroVector;
	}
	const UHitmenMatchRules& Rules = GetRules(this);
	const bool bSniper = IsSniperActor(NPC);

	// Everyone fighting this target shapes the reference direction; slots are dealt per role
	// (close fighters and snipers separately) so a sniper never takes the direct-push slot.
	TArray<const AActor*> Engaged;
	TArray<const AActor*> SameRole;
	for (UHitmenAlertComponent* Alert : GetAlertComponents())
	{
		const AActor* Owner = Alert->GetOwner();
		if (Owner && !IsDeadCharacter(Owner) && Alert->GetAlertState() == EHitmenAlertState::Combat && Alert->GetTarget() == Target)
		{
			Engaged.Add(Owner);
			if (IsSniperActor(Owner) == bSniper)
			{
				SameRole.Add(Owner);
			}
		}
	}
	SameRole.AddUnique(NPC);
	SameRole.Sort([](const AActor& A, const AActor& B) { return A.GetName() < B.GetName(); });
	const int32 Slot = FMath::Max(0, SameRole.IndexOfByKey(NPC));
	static const float SlotAngles[] = { 0.f, 70.f, -70.f, 140.f, -140.f, 180.f };
	const float Angle = SlotAngles[Slot % UE_ARRAY_COUNT(SlotAngles)];

	// Reference direction: from the target toward the group's average position. A target this NPC does not see is
	// where it was last known to be (it may have teleported away).
	FVector TargetLocation = Target->GetActorLocation();
	if (const UHitmenAlertComponent* SelfAlert = NPC->FindComponentByClass<UHitmenAlertComponent>(); SelfAlert && !SelfAlert->IsTargetVisible())
	{
		TargetLocation = SelfAlert->GetLastKnownLocation();
	}
	FVector Average = FVector::ZeroVector;
	for (const AActor* Actor : Engaged)
	{
		Average += Actor->GetActorLocation();
	}
	Average = Engaged.Num() > 0 ? Average / Engaged.Num() : NPC->GetActorLocation();
	FVector Reference = (Average - TargetLocation).GetSafeNormal2D();
	if (Reference.IsNearlyZero())
	{
		Reference = (NPC->GetActorLocation() - TargetLocation).GetSafeNormal2D();
	}
	if (Reference.IsNearlyZero())
	{
		Reference = Target->GetActorForwardVector().GetSafeNormal2D();
	}
	const FVector Direction = Reference.RotateAngleAxis(Angle, FVector::UpVector);
	const FVector Desired = TargetLocation + Direction * PreferredDistance;

	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (!Nav)
	{
		return Desired;
	}

	// ---- Floors: where the target and this NPC stand on the navmesh ----
	const float FloorHeight = FMath::Max(1.f, Rules.FlankFloorHeight);
	const float SameFloorTolerance = FloorHeight * 0.5f;
	auto FloorZ = [Nav, SameFloorTolerance](const AActor* Actor)
	{
		FNavLocation Projected;
		const FVector Location = Actor->GetActorLocation();
		return Nav->ProjectPointToNavigation(Location, Projected, FVector(1.f, 1.f, SameFloorTolerance * 2.f))
			? Projected.Location.Z : Location.Z;
	};
	const float TargetFloor = FloorZ(Target);
	const float SelfFloor = FloorZ(NPC);

	// ---- Candidates: the slot point snapped to every floor probed above / below the target ----
	struct FCandidate { FVector Location; float LevelDelta; };
	TArray<FCandidate> Candidates;
	const int32 Levels = Rules.bFlankUseOtherLevels ? FMath::Max(0, Rules.FlankHeightLevels) : 0;
	const FVector Extent(Rules.FlankProjectionRadius, Rules.FlankProjectionRadius, SameFloorTolerance);
	for (int32 Level = -Levels; Level <= Levels; ++Level)
	{
		FVector Probe = Desired;
		Probe.Z = TargetFloor + Level * FloorHeight;
		FNavLocation Projected;
		if (!Nav->ProjectPointToNavigation(Probe, Projected, Extent))
		{
			continue;
		}
		const float Delta = Projected.Location.Z - TargetFloor;
		const bool bDuplicate = Candidates.ContainsByPredicate([Delta, SameFloorTolerance](const FCandidate& C)
		{
			return FMath::Abs(C.LevelDelta - Delta) < SameFloorTolerance;
		});
		if (!bDuplicate)
		{
			Candidates.Add({ Projected.Location, Delta });
		}
	}
	if (Candidates.Num() == 0)
	{
		FNavLocation Projected;
		const FVector Fallback(Rules.FlankProjectionRadius, Rules.FlankProjectionRadius, FloorHeight);
		return Nav->ProjectPointToNavigation(Desired, Projected, Fallback) ? Projected.Location : Desired;
	}

	const bool bMultiLevel = Candidates.Num() > 1 || FMath::Abs(SelfFloor - TargetFloor) >= SameFloorTolerance;
	const bool bTakeOtherLevel = !bSniper && bMultiLevel && Slot == 1;
	const APawn* SelfPawn = Cast<APawn>(NPC);
	const float EyeAboveFloor = (NPC->GetActorLocation().Z - SelfFloor) + (SelfPawn ? SelfPawn->BaseEyeHeight : 0.f);

	// Score: direct push / normal slots stay on the target's floor; the second flanker takes another
	// floor (route via stairs); snipers want a line of sight and like high ground.
	auto Score = [&](const FCandidate& C)
	{
		const bool bOtherFloor = FMath::Abs(C.LevelDelta) >= SameFloorTolerance;
		float Value = -FMath::Abs(C.LevelDelta) / FloorHeight;
		if (bTakeOtherLevel)
		{
			Value = bOtherFloor ? 2.f - FMath::Abs(C.LevelDelta) / FloorHeight : 0.f;
		}
		if (bSniper)
		{
			const bool bSees = HasLineOfSight(C.Location + FVector::UpVector * EyeAboveFloor, TargetLocation, NPC, Target);
			Value = (bSees ? 2.f : 0.f) + FMath::Max(0.f, C.LevelDelta) / FloorHeight;
		}
		return Value;
	};
	Candidates.Sort([&Score](const FCandidate& A, const FCandidate& B) { return Score(A) > Score(B); });

	// First reachable candidate wins (a slot on a floor without a route is useless).
	for (const FCandidate& Candidate : Candidates)
	{
		const UNavigationPath* Path = UNavigationSystemV1::FindPathToLocationSynchronously(GetWorld(), NPC->GetActorLocation(), Candidate.Location, const_cast<AActor*>(NPC));
		if (Path && Path->IsValid() && !Path->IsPartial())
		{
			return Candidate.Location;
		}
	}
	return Candidates[0].Location;
}

// ---------------------------------------------------------------------------------------------
// Search coordination
// ---------------------------------------------------------------------------------------------

AHitmenHidingSpot* UHitmenAISubsystem::FindContainerForBody(const AHitmenCharacterBase* Body, float MaxDistance) const
{
	if (!Body)
	{
		return nullptr;
	}
	UWorld* World = GetWorld();
	const UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	AHitmenHidingSpot* Best = nullptr;
	float BestDistance = MaxDistance;
	for (TActorIterator<AHitmenHidingSpot> It(World); It; ++It)
	{
		AHitmenHidingSpot* Spot = *It;
		if (!Spot->CanStowBody(Body) || Spot->IsOccupied())
		{
			continue;
		}
		const float Straight = FVector::Dist(Spot->GetActorLocation(), Body->GetActorLocation());
		if (Straight > BestDistance)
		{
			continue;
		}
		// The walking distance, when the navmesh has one (a container behind a wall is farther than it looks): from the
		// body to the front of the container (its own origin is inside it, off the navmesh).
		float Distance = Straight;
		FNavLocation From, To;
		const FVector Front = Spot->GetActorLocation() + Spot->GetActorForwardVector() * 150.f;
		if (Nav && Nav->ProjectPointToNavigation(Body->GetActorLocation(), From, FVector(250.f)) && Nav->ProjectPointToNavigation(Front, To, FVector(250.f)))
		{
			double PathLength = 0.0;
			if (Nav->GetPathLength(World, From.Location, To.Location, PathLength) != ENavigationQueryResult::Success)
			{
				continue;
			}
			Distance = static_cast<float>(PathLength);
		}
		if (Distance < BestDistance)
		{
			BestDistance = Distance;
			Best = Spot;
		}
	}
	return Best;
}

void UHitmenAISubsystem::GetHidingSpotsNear(const FVector& Center, float Radius, TArray<AActor*>& OutSpots) const
{
	const float RadiusSquared = FMath::Square(Radius);
	auto Consider = [&OutSpots, &Center, RadiusSquared](AActor* Actor)
	{
		if (Actor && FVector::DistSquared(Actor->GetActorLocation(), Center) <= RadiusSquared)
		{
			OutSpots.AddUnique(Actor);
		}
	};
	for (const TWeakObjectPtr<AActor>& Weak : HidingSpots)
	{
		Consider(Weak.Get());
	}
	// Lockers (and tagged interactables) spawned after begin play live in the scan registry.
	if (const UHitmenScanRegistry* Registry = GetWorld()->GetSubsystem<UHitmenScanRegistry>())
	{
		for (const TWeakObjectPtr<AActor>& Weak : Registry->GetScannables())
		{
			AActor* Actor = Weak.Get();
			if (Actor && (Actor->IsA<AHitmenHidingSpot>() || Actor->IsA<AHitmenTallGrass>() || Actor->ActorHasTag(HidingSpotTag)))
			{
				Consider(Actor);
			}
		}
	}
}

void UHitmenAISubsystem::PruneClaims() const
{
	const float Now = GetWorld()->GetTimeSeconds();
	const float Lifetime = GetRules(this).SearchSpotClaimLifetime;
	SearchClaims.RemoveAll([Now, Lifetime](const FSearchClaim& Claim)
	{
		return Now - Claim.Time > Lifetime;
	});
}

void UHitmenAISubsystem::ClaimSearchSpot(const AActor* Claimer, const FVector& Location)
{
	PruneClaims();
	SearchClaims.Add({ Claimer, Location, static_cast<float>(GetWorld()->GetTimeSeconds()) });
}

bool UHitmenAISubsystem::IsSearchSpotClaimed(const FVector& Location) const
{
	PruneClaims();
	const float RadiusSquared = FMath::Square(GetRules(this).SearchSpotClaimRadius);
	return SearchClaims.ContainsByPredicate([&Location, RadiusSquared](const FSearchClaim& Claim)
	{
		return FVector::DistSquared(Claim.Location, Location) <= RadiusSquared;
	});
}

// ---------------------------------------------------------------------------------------------
// Last known position marker
// ---------------------------------------------------------------------------------------------

void UHitmenAISubsystem::UpdateSearcher(UHitmenAlertComponent* Alert, AActor* SearchedTarget, const FVector& LastKnownLocation)
{
	if (!Alert)
	{
		return;
	}
	const TWeakObjectPtr<UHitmenAlertComponent> AlertKey(Alert);
	const TWeakObjectPtr<AActor> NextKey(SearchedTarget);
	if (const TWeakObjectPtr<AActor>* Found = SearcherTargets.Find(AlertKey))
	{
		const TWeakObjectPtr<AActor> PreviousKey = *Found;
		if (PreviousKey != NextKey || !SearchedTarget)
		{
			SearcherTargets.Remove(AlertKey);
			if (FSearchMarker* Previous = SearchMarkers.Find(PreviousKey))
			{
				Previous->Searchers.Remove(AlertKey);
			}
			RefreshMarker(PreviousKey);
		}
	}
	if (SearchedTarget)
	{
		SearcherTargets.Add(AlertKey, NextKey);
		FSearchMarker& Marker = SearchMarkers.FindOrAdd(NextKey);
		Marker.Searchers.Add(AlertKey);
		Marker.Location = LastKnownLocation;
		RefreshMarker(NextKey);
	}
}

void UHitmenAISubsystem::RefreshMarker(const TWeakObjectPtr<AActor>& InKey)
{
	const TWeakObjectPtr<AActor> Key = InKey; // copy: the entry may be removed below
	FSearchMarker* Marker = SearchMarkers.Find(Key);
	if (!Marker)
	{
		return;
	}
	for (auto It = Marker->Searchers.CreateIterator(); It; ++It)
	{
		if (!It->IsValid())
		{
			It.RemoveCurrent();
		}
	}
	const AActor* Target = Key.Get();
	const bool bAlive = Target && !IsDeadCharacter(Target);
	const APawn* Pawn = Cast<APawn>(Target);
	AHitmenPlayerController* PC = Pawn ? Cast<AHitmenPlayerController>(Pawn->GetController()) : nullptr;
	const bool bShow = bAlive && PC && Marker->Searchers.Num() > 0;

	// Hide on the controller that last showed it if it is no longer the right one.
	AHitmenPlayerController* Shown = Marker->Controller.Get();
	if (Marker->bShown && (!bShow || Shown != PC))
	{
		if (Shown)
		{
			Shown->Client_ShowLastKnownPosition(Marker->SentLocation, false);
		}
		Marker->bShown = false;
	}
	if (bShow)
	{
		if (!Marker->bShown || !Marker->SentLocation.Equals(Marker->Location, 1.f))
		{
			PC->Client_ShowLastKnownPosition(Marker->Location, true);
			Marker->SentLocation = Marker->Location;
		}
		Marker->Controller = PC;
		Marker->bShown = true;
		return;
	}
	if (!bAlive || Marker->Searchers.Num() == 0)
	{
		SearchMarkers.Remove(Key);
	}
}

void UHitmenAISubsystem::NotifyTeleport(APawn* Pawn, const FVector& From, const FVector& To)
{
	UHitmenAISubsystem* AI = Get(Pawn);
	if (!AI || !Pawn || AI->GetWorld()->GetNetMode() == NM_Client)
	{
		return;
	}
	if (FVector::Dist(From, To) < GetRules(AI).LoseAggroTeleportDistance)
	{
		return;
	}
	// Whoever hunted this pawn and cannot see where it went loses it: it searches where it was.
	for (UHitmenAlertComponent* Alert : AI->GetAlertComponents())
	{
		const APawn* NPC = Alert ? Cast<APawn>(Alert->GetOwner()) : nullptr;
		if (!NPC || Alert->GetTarget() != Pawn || IsDeadCharacter(NPC))
		{
			continue;
		}
		const AHitmenAIController* Brain = Cast<AHitmenAIController>(NPC->GetController());
		const float Range = Brain ? Brain->GetEffectiveSightRadius() : 2000.f;
		const float HalfAngle = Brain ? Brain->GetPeripheralVisionHalfAngle() : 65.f;
		if (!AI->CanObserverSee(NPC, Pawn, Range, HalfAngle, true))
		{
			Alert->LoseTrackOf(Pawn, From);
		}
	}
	// Shared sightings of it are stale too.
	AI->ReportSighting(Pawn, From);
}
