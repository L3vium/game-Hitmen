// Hitmen — destruction

#include "World/Destruction/HitmenDestructionSubsystem.h"
#include "World/Destruction/HitmenDestructibleComponent.h"
#include "World/Destruction/HitmenTerrainTile.h"
#include "Core/HitmenGameSettings.h"
#include "Framework/HitmenGameState.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"

UHitmenDestructionSubsystem* UHitmenDestructionSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UHitmenDestructionSubsystem>() : nullptr;
}

void UHitmenDestructionSubsystem::ApplyBlast(const UObject* WorldContext, const FVector& Origin, const FHitmenBlastDestruction& Blast)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World || World->GetNetMode() == NM_Client)
	{
		return;
	}
	// Destructible pieces in reach.
	if (Blast.Radius > 0.f)
	{
		TArray<FOverlapResult> Overlaps;
		World->OverlapMultiByObjectType(Overlaps, Origin, FQuat::Identity, FCollisionObjectQueryParams(FCollisionObjectQueryParams::AllObjects),
			FCollisionShape::MakeSphere(Blast.Radius));
		TSet<UHitmenDestructibleComponent*> Hit;
		for (const FOverlapResult& Overlap : Overlaps)
		{
			if (const AActor* Actor = Overlap.GetActor())
			{
				if (UHitmenDestructibleComponent* Destructible = Actor->FindComponentByClass<UHitmenDestructibleComponent>(); Destructible && !Hit.Contains(Destructible))
				{
					Hit.Add(Destructible);
					Destructible->ApplyBlast(Origin, Blast);
				}
			}
		}
	}
	// A crater where it touches deformable ground.
	const UHitmenGameSettings* Settings = UHitmenGameSettings::Get();
	if (Blast.CraterRadius <= 0.f || Blast.CraterDepth <= 0.f || !Settings->bGroundCraters)
	{
		return;
	}
	AHitmenGameState* GameState = World->GetGameState<AHitmenGameState>();
	if (!GameState)
	{
		return;
	}
	// The ground right under the blast (it must touch it: a blast in the air digs nothing).
	FHitResult Ground;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(HitmenCraterGround), false);
	const float Reach = Blast.CraterRadius * 0.5f;
	if (!World->LineTraceSingleByChannel(Ground, Origin + FVector(0.f, 0.f, 50.f), Origin - FVector(0.f, 0.f, Reach), ECC_Visibility, Params))
	{
		return;
	}
	const AHitmenTerrainTile* Tile = Cast<AHitmenTerrainTile>(Ground.GetActor());
	if (!Tile || !Tile->AllowsCraters())
	{
		return;
	}
	FHitmenCrater Crater;
	Crater.Center = Ground.ImpactPoint;
	Crater.Radius = Blast.CraterRadius;
	// Never deeper than a walkable bowl (its sides stay a slope you walk out of).
	Crater.Depth = FMath::Min(Blast.CraterDepth, Blast.CraterRadius * Settings->CraterMaxDepthRatio);
	GameState->AddCrater(Crater);
}

void UHitmenDestructionSubsystem::ApplyCrater(const FHitmenCrater& Crater)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const float Reach = Crater.Radius * 1.4f;
	for (TActorIterator<AHitmenTerrainTile> It(World); It; ++It)
	{
		if (It->AllowsCraters() && It->OverlapsXY(Crater.Center, Reach))
		{
			It->ApplyCrater(Crater);
		}
	}
}
