// Hitmen — combat helpers

#include "Weapons/HitmenCombatLibrary.h"
#include "World/Destruction/HitmenDestructionSubsystem.h"
#include "Core/HitmenGameSettings.h"
#include "Characters/HitmenPlayerCharacter.h"
#include "Core/HitmenInterfaces.h"
#include "AI/HitmenAISubsystem.h"
#include "Hitmen.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/Controller.h"
#include "Components/PrimitiveComponent.h"

void UHitmenCombatLibrary::Explode(const UObject* WorldContextObject, FVector Origin, float Radius, float Damage, AActor* DamageCauser, AController* InstigatorController, float NoiseRadius, float Impulse)
{
	ExplodeWithDestruction(WorldContextObject, Origin, Radius, Damage, DamageCauser, InstigatorController, NoiseRadius, Impulse, FHitmenBlastDestruction());
}

void UHitmenCombatLibrary::ExplodeWithDestruction(const UObject* WorldContextObject, FVector Origin, float Radius, float Damage, AActor* DamageCauser, AController* InstigatorController,
	float NoiseRadius, float Impulse, const FHitmenBlastDestruction& Destruction)
{
	UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!World || World->GetNetMode() == NM_Client)
	{
		return;
	}

	TArray<AActor*> Ignore;
	UGameplayStatics::ApplyRadialDamageWithFalloff(World, Damage, Damage * 0.2f, Origin, Radius * 0.3f, Radius, 1.f,
		UDamageType::StaticClass(), Ignore, DamageCauser, InstigatorController, ECC_Visibility);

	TArray<FOverlapResult> Overlaps;
	FCollisionObjectQueryParams ObjectParams(FCollisionObjectQueryParams::AllObjects);
	World->OverlapMultiByObjectType(Overlaps, Origin, FQuat::Identity, ObjectParams, FCollisionShape::MakeSphere(Radius));

	TSet<AActor*> Notified;
	AActor* InstigatorActor = InstigatorController ? InstigatorController->GetPawn() : DamageCauser;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Actor = Overlap.GetActor();
		if (Actor && !Notified.Contains(Actor) && Actor->GetClass()->ImplementsInterface(UHitmenExplosionReceiver::StaticClass()))
		{
			Notified.Add(Actor);
			IHitmenExplosionReceiver::Execute_ReceiveExplosion(Actor, Origin, Radius, InstigatorActor);
		}
		if (UPrimitiveComponent* Primitive = Overlap.GetComponent(); Primitive && Primitive->IsSimulatingPhysics())
		{
			Primitive->AddRadialImpulse(Origin, Radius, Impulse, ERadialImpulseFalloff::RIF_Linear);
		}
	}

	if (NoiseRadius > 0.f)
	{
		UHitmenAISubsystem::ReportNoise(World, Origin, NoiseRadius, InstigatorActor, EHitmenNoiseType::Explosion);
	}

	// Systemic: every explosion breaks what it reaches and digs the ground it touches, the same way.
	FHitmenBlastDestruction Blast = Destruction;
	if (Destruction.bFromExplosion)
	{
		const UHitmenGameSettings* Settings = UHitmenGameSettings::Get();
		Blast.Radius = Radius * Settings->BlastDestructionRadiusShare;
		Blast.Damage = Damage;
		Blast.CraterRadius = Damage >= Settings->MinCraterBlastDamage ? Radius * Settings->BlastCraterRadiusShare : 0.f;
		Blast.CraterDepth = Blast.CraterRadius * Settings->BlastCraterDepthShare;
	}
	UHitmenDestructionSubsystem::ApplyBlast(World, Origin, Blast);
}

void UHitmenCombatLibrary::GetAimPoint(const APawn* Pawn, FVector& OutLocation, FVector& OutDirection)
{
	OutLocation = FVector::ZeroVector;
	OutDirection = FVector::ForwardVector;
	if (!Pawn)
	{
		return;
	}
	if (const AHitmenPlayerCharacter* Player = Cast<AHitmenPlayerCharacter>(Pawn); Player && Player->GetOutsideViewAim(OutLocation, OutDirection))
	{
		return;
	}
	FRotator Rotation;
	if (const AController* Controller = Pawn->GetController())
	{
		Controller->GetPlayerViewPoint(OutLocation, Rotation);
	}
	else
	{
		Pawn->GetActorEyesViewPoint(OutLocation, Rotation);
	}
	OutDirection = Rotation.Vector();
}

FVector UHitmenCombatLibrary::RandomConeDirection(const FVector& Direction, float HalfAngleDegrees, int32 Seed, int32 Index)
{
	FRandomStream Stream(Seed * 7919 + Index * 104729);
	return Stream.VRandCone(Direction, FMath::DegreesToRadians(FMath::Max(0.f, HalfAngleDegrees)));
}

void UHitmenCombatLibrary::ReportNoise(const UObject* WorldContextObject, FVector Location, float Radius, AActor* NoiseInstigator, EHitmenNoiseType Type)
{
	UHitmenAISubsystem::ReportNoise(WorldContextObject, Location, Radius, NoiseInstigator, Type);
}
