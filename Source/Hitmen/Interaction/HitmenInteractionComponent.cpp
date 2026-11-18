// Hitmen — interaction component

#include "Interaction/HitmenInteractionComponent.h"
#include "Core/HitmenText.h"
#include "Data/HitmenSoundSet.h"
#include "Characters/HitmenNPC.h"
#include "Characters/HitmenGoobyr.h"
#include "Interaction/HitmenInteractable.h"
#include "Components/HitmenMeleeComponent.h"
#include "Characters/HitmenCharacterBase.h"
#include "Characters/HitmenPlayerCharacter.h"
#include "Components/HitmenBodyCarryComponent.h"
#include "UI/HitmenUIEventSubsystem.h"
#include "Weapons/HitmenCombatLibrary.h"
#include "Hitmen.h"
#include "GameFramework/Pawn.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Components/MeshComponent.h"
#include "Materials/MaterialInterface.h"

UHitmenInteractionComponent::UHitmenInteractionComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UHitmenInteractionComponent::BeginPlay()
{
	Super::BeginPlay();
	// A respawned pawn begins play before it is possessed, so the trace cannot wait for local
	// control here: it always runs (cheap, 12 Hz) and does nothing unless the pawn is the local
	// player's (UpdateFocus).
	StartFocusTrace();
}

void UHitmenInteractionComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopFocusTrace();
	SetFocus(nullptr, FText::GetEmpty());
	Super::EndPlay(EndPlayReason);
}

void UHitmenInteractionComponent::StartFocusTrace()
{
	if (UWorld* World = GetWorld(); World && World->GetNetMode() != NM_DedicatedServer && !World->GetTimerManager().IsTimerActive(TraceTimer))
	{
		World->GetTimerManager().SetTimer(TraceTimer, this, &UHitmenInteractionComponent::UpdateFocus, TraceInterval, true);
	}
}

void UHitmenInteractionComponent::StopFocusTrace()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(TraceTimer);
	}
}

void UHitmenInteractionComponent::SetActorHighlight(AActor* Actor, UMaterialInterface* OverlayMaterial, bool bEnabled)
{
	if (!Actor || !OverlayMaterial)
	{
		return;
	}
	TInlineComponentArray<UMeshComponent*> Meshes(Actor);
	for (UMeshComponent* Mesh : Meshes)
	{
		if (!Mesh || !Mesh->IsVisible())
		{
			continue;
		}
		if (bEnabled)
		{
			Mesh->SetOverlayMaterial(OverlayMaterial);
		}
		else if (Mesh->GetOverlayMaterial() == OverlayMaterial)
		{
			Mesh->SetOverlayMaterial(nullptr);
		}
	}
}

void UHitmenInteractionComponent::UpdateFocus()
{
	UpdateFocusTarget();
	RefreshCornerHint(Cast<APawn>(GetOwner()));
}

void UHitmenInteractionComponent::UpdateFocusTarget()
{
	APawn* Pawn = Cast<APawn>(GetOwner());
	if (!Pawn || !Pawn->IsLocallyControlled() || !Pawn->IsPlayerControlled())
	{
		// Not (or no longer) the local player's pawn: nothing focused, no prompt.
		if (FocusedActor.IsValid() || !FocusedPrompt.IsEmpty())
		{
			SetFocus(nullptr, FText::GetEmpty());
		}
		return;
	}
	if (const AHitmenCharacterBase* Self = Cast<AHitmenCharacterBase>(Pawn); Self && Self->IsDead())
	{
		SetFocus(nullptr, FText::GetEmpty());
		return;
	}

	// A Goobyr hanging on you comes first: F tears it off.
	if (AHitmenGoobyr* Goobyr = AHitmenGoobyr::FindClingingTo(Pawn))
	{
		SetFocus(Goobyr, IHitmenInteractable::Execute_GetInteractionText(Goobyr, Pawn));
		return;
	}

	// Stealth kill takes priority (a keycard carrier is pickpocketed first: the kill comes after).
	if (const UHitmenMeleeComponent* Melee = Pawn->FindComponentByClass<UHitmenMeleeComponent>())
	{
		// Falling onto (or standing on a ledge over) an unaware NPC: takedown from above.
		if (AActor* Below = Melee->FindAirTakedownTarget())
		{
			SetFocus(Below, HITMEN_TEXT("Hitmen.AirTakedown", "Takedown from above"));
			return;
		}
		if (AActor* Victim = Melee->FindStealthKillTarget())
		{
			const AHitmenNPC* NPC = Cast<AHitmenNPC>(Victim);
			if (NPC && NPC->CanBePickpocketedBy(Pawn))
			{
				SetFocus(Victim, IHitmenInteractable::Execute_GetInteractionText(Victim, Pawn));
				return;
			}
			SetFocus(Victim, HITMEN_TEXT("Hitmen.Eliminate", "Eliminate"));
			return;
		}
	}

	FVector Origin, Direction;
	UHitmenCombatLibrary::GetAimPoint(Pawn, Origin, Direction);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(HitmenInteract), false, Pawn);
	FHitResult Hit;
	AActor* Candidate = nullptr;
	if (GetWorld()->SweepSingleByChannel(Hit, Origin, Origin + Direction * TraceDistance, FQuat::Identity, HITMEN_TRACE_INTERACT, FCollisionShape::MakeSphere(TraceRadius), Params))
	{
		Candidate = Hit.GetActor();
	}
	if (Candidate && Candidate->GetClass()->ImplementsInterface(UHitmenInteractable::StaticClass()))
	{
		// Usable: the prompt (and its info line). Not usable but it has info (a full body container, a locker with a
		// body inside...): highlighted with the info line only, no key.
		const bool bUsable = IHitmenInteractable::Execute_CanInteract(Candidate, Pawn);
		const FText Info = IHitmenInteractable::Execute_GetInteractionInfo(Candidate, Pawn);
		if (bUsable || !Info.IsEmpty())
		{
			FocusLostTime = -1.f;
			SetFocus(Candidate, bUsable ? IHitmenInteractable::Execute_GetInteractionText(Candidate, Pawn) : FText::GetEmpty(), Info);
			return;
		}
	}
	// The sweep grazing a frame / the wall around it for a frame must not make the prompt blink.
	if (AActor* Current = FocusedActor.Get(); Current && Current->GetClass()->ImplementsInterface(UHitmenInteractable::StaticClass())
		&& (IHitmenInteractable::Execute_CanInteract(Current, Pawn) || !FocusedInfo.IsEmpty()) && FVector::Dist(Current->GetActorLocation(), Origin) < TraceDistance + 150.f)
	{
		const float Now = GetWorld()->GetTimeSeconds();
		if (FocusLostTime < 0.f)
		{
			FocusLostTime = Now;
		}
		if (Now - FocusLostTime < FocusGraceTime)
		{
			return;
		}
	}
	FocusLostTime = -1.f;

	// Carrying a body with nothing focused: F drops it.
	if (const UHitmenBodyCarryComponent* Carry = Pawn->FindComponentByClass<UHitmenBodyCarryComponent>(); Carry && Carry->IsCarrying())
	{
		SetFocus(nullptr, HITMEN_TEXT("Hitmen.DropBody", "Drop body"));
		return;
	}
	SetFocus(nullptr, FText::GetEmpty());
}

void UHitmenInteractionComponent::RefreshCornerHint(const APawn* Pawn)
{
	// Aiming with a weapon: F throws it when nothing is in focus. Said discreetly bottom right ("F  Throw"), not as a
	// prompt under the crosshair.
	FText Hint;
	const AHitmenPlayerCharacter* Player = Cast<AHitmenPlayerCharacter>(Pawn);
	if (Player && !FocusedActor.IsValid() && FocusedPrompt.IsEmpty() && Player->IsAiming() && Player->CanThrowHeldWeapon())
	{
		const UHitmenUIEventSubsystem* KeyUI = UHitmenUIEventSubsystem::GetFromPawn(Pawn);
		const FString Key = KeyUI ? KeyUI->GetKeyLabel(EHitmenKeyLabel::Interact) : FString(TEXT("F"));
		Hint = FText::Format(HITMEN_TEXT("Hitmen.ThrowHint", "{0}  Throw"), FText::FromString(Key));
	}
	if (UHitmenUIEventSubsystem* UI = UHitmenUIEventSubsystem::GetFromPawn(Pawn))
	{
		UI->SetCornerHint(Hint);
	}
}

void UHitmenInteractionComponent::SetFocus(AActor* NewFocus, const FText& Prompt, const FText& Info)
{
	if (FocusedActor.Get() == NewFocus && FocusedPrompt.EqualTo(Prompt) && FocusedInfo.EqualTo(Info))
	{
		return;
	}
	FocusedActor = NewFocus;
	FocusedPrompt = Prompt;
	FocusedInfo = Info;
	if (HighlightedActor.Get() != NewFocus)
	{
		SetActorHighlight(HighlightedActor.Get(), FocusOverlayMaterial, false);
		// Bodies and NPCs (stealth kill, carry, pickpocket) glow too: they are what F acts on.
		SetActorHighlight(NewFocus, FocusOverlayMaterial, true);
		HighlightedActor = NewFocus;
	}
	OnFocusChanged.Broadcast(NewFocus, Prompt);
	if (UHitmenUIEventSubsystem* UI = UHitmenUIEventSubsystem::GetFromPawn(Cast<APawn>(GetOwner())))
	{
		UI->SetInteractionInfo(Info);
		UI->BroadcastPrompt(Prompt, !Prompt.IsEmpty());
	}
}

bool UHitmenInteractionComponent::TryInteract()
{
	APawn* Pawn = Cast<APawn>(GetOwner());
	if (!Pawn)
	{
		return false;
	}
	if (AHitmenGoobyr* Goobyr = Cast<AHitmenGoobyr>(FocusedActor.Get()); Goobyr && IHitmenInteractable::Execute_CanInteract(Goobyr, Pawn))
	{
		Server_Interact(Goobyr);
		return true;
	}
	if (const AHitmenNPC* NPC = Cast<AHitmenNPC>(FocusedActor.Get()); NPC && NPC->CanBePickpocketedBy(Pawn))
	{
		Server_Interact(FocusedActor.Get());
		return true;
	}
	if (UHitmenMeleeComponent* Melee = Pawn->FindComponentByClass<UHitmenMeleeComponent>())
	{
		if (Melee->TryAirTakedown() || Melee->TryStealthKill())
		{
			return true;
		}
	}
	// Focused for its info only (not usable now): F falls through to drop / throw.
	if (AActor* Target = FocusedActor.Get(); Target && (!Target->GetClass()->ImplementsInterface(UHitmenInteractable::StaticClass())
		|| IHitmenInteractable::Execute_CanInteract(Target, Pawn)))
	{
		const float Hold = Target->GetClass()->ImplementsInterface(UHitmenInteractable::StaticClass())
			? IHitmenInteractable::Execute_GetInteractHoldTime(Target, Pawn) : 0.f;
		if (Hold > 0.f)
		{
			BeginHold(Target, Hold);
		}
		else
		{
			Server_Interact(Target);
		}
		return true;
	}
	if (UHitmenBodyCarryComponent* Carry = Pawn->FindComponentByClass<UHitmenBodyCarryComponent>(); Carry && Carry->IsCarrying())
	{
		Carry->RequestDrop();
		return true;
	}
	return false;
}

float UHitmenInteractionComponent::GetDistanceToTarget(const FVector& From, const AActor* Target)
{
	float Best = TNumericLimits<float>::Max();
	Target->ForEachComponent<UPrimitiveComponent>(false, [&](const UPrimitiveComponent* Primitive)
	{
		if (Primitive->IsCollisionEnabled() && Primitive->IsRegistered())
		{
			Best = FMath::Min(Best, FMath::Sqrt(Primitive->Bounds.GetBox().ComputeSquaredDistanceToPoint(From)));
		}
	});
	return Best < TNumericLimits<float>::Max() ? Best : FVector::Dist(From, Target->GetActorLocation());
}

void UHitmenInteractionComponent::Server_Interact_Implementation(AActor* Target)
{
	APawn* Pawn = Cast<APawn>(GetOwner());
	if (!Pawn || !Target || !Target->GetClass()->ImplementsInterface(UHitmenInteractable::StaticClass()))
	{
		return;
	}
	// Range to the nearest colliding part of the target, not its origin (a zipline's origin is its start post).
	if (GetDistanceToTarget(Pawn->GetActorLocation(), Target) > TraceDistance + ServerDistanceTolerance)
	{
		return;
	}
	// Held interactions (hacking) only go through after the hold time, timed on the server too.
	const float Hold = IHitmenInteractable::Execute_GetInteractHoldTime(Target, Pawn);
	if (Hold > 0.f)
	{
		const bool bHeldLongEnough = ServerHoldTarget.Get() == Target && GetWorld()->GetTimeSeconds() - ServerHoldStartTime >= Hold * 0.85f;
		ServerHoldTarget.Reset();
		if (!bHeldLongEnough)
		{
			return;
		}
	}
	if (IHitmenInteractable::Execute_CanInteract(Target, Pawn))
	{
		IHitmenInteractable::Execute_Interact(Target, Pawn);
		// One interact montage for every interactable (doors, pickups, bodies, consoles...).
		if (AHitmenCharacterBase* Character = Cast<AHitmenCharacterBase>(Pawn))
		{
			Character->PlayAnimSetMontage(EHitmenAnimMontage::Interact);
		}
	}
}

// ---------------------------------------------------------------------------------------------
// Hold to interact
// ---------------------------------------------------------------------------------------------

void UHitmenInteractionComponent::BeginHold(AActor* Target, float Duration)
{
	HoldTarget = Target;
	HoldStartTime = GetWorld()->GetTimeSeconds();
	HoldDuration = Duration;
	Server_BeginHold(Target);
	UHitmenSoundLibrary::PlayHitmenSound2D(this, EHitmenSound::HackLoop);
	GetWorld()->GetTimerManager().SetTimer(HoldTimer, this, &UHitmenInteractionComponent::UpdateHold, 0.03f, true);
	UpdateHold();
}

void UHitmenInteractionComponent::UpdateHold()
{
	AActor* Target = HoldTarget.Get();
	// Looking away (or the target going away) cancels the hold.
	if (!Target || FocusedActor.Get() != Target)
	{
		EndHold(false);
		return;
	}
	const float Progress = FMath::Clamp((GetWorld()->GetTimeSeconds() - HoldStartTime) / FMath::Max(0.01f, HoldDuration), 0.f, 1.f);
	if (UHitmenUIEventSubsystem* UI = UHitmenUIEventSubsystem::GetFromPawn(Cast<APawn>(GetOwner())))
	{
		UI->SetInteractProgress(Progress);
	}
	if (Progress >= 1.f)
	{
		Server_Interact(Target);
		UHitmenSoundLibrary::PlayHitmenSound2D(this, EHitmenSound::HackComplete);
		EndHold(true);
	}
}

void UHitmenInteractionComponent::EndHold(bool bCompleted)
{
	HoldTarget.Reset();
	GetWorld()->GetTimerManager().ClearTimer(HoldTimer);
	if (UHitmenUIEventSubsystem* UI = UHitmenUIEventSubsystem::GetFromPawn(Cast<APawn>(GetOwner())))
	{
		UI->SetInteractProgress(-1.f);
	}
}

void UHitmenInteractionComponent::ReleaseInteract()
{
	if (HoldTarget.IsValid())
	{
		EndHold(false);
	}
}

void UHitmenInteractionComponent::Server_BeginHold_Implementation(AActor* Target)
{
	// Only a hold on something in reach starts the server clock.
	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (!Pawn || !Target || GetDistanceToTarget(Pawn->GetActorLocation(), Target) > TraceDistance + ServerDistanceTolerance)
	{
		ServerHoldTarget.Reset();
		return;
	}
	ServerHoldTarget = Target;
	ServerHoldStartTime = GetWorld()->GetTimeSeconds();
}
