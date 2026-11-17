// Hitmen — map floors at runtime

#include "UI/HitmenMapFloorSubsystem.h"
#include "UI/HitmenUIFactory.h"
#include "Data/HitmenMapDefinition.h"
#include "Core/HitmenGameSettings.h"
#include "Hitmen.h"
#include "Engine/World.h"

UHitmenMapFloorSubsystem* UHitmenMapFloorSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UHitmenMapFloorSubsystem>() : nullptr;
}

void UHitmenMapFloorSubsystem::Resolve()
{
	if (!bResolved)
	{
		bResolved = true;
		Map = HitmenUI::FindCurrentMap(this);
	}
}

const UHitmenMapDefinition* UHitmenMapFloorSubsystem::GetMap() const
{
	const_cast<UHitmenMapFloorSubsystem*>(this)->Resolve();
	return Map;
}

int32 UHitmenMapFloorSubsystem::GetFloorCount() const
{
	const UHitmenMapDefinition* Definition = GetMap();
	return Definition ? Definition->GetFloorCount() : 1;
}

void UHitmenMapFloorSubsystem::BuildGrid()
{
	bGridBuilt = true;
	const UWorld* World = GetWorld();
	if (!Map || !World)
	{
		return;
	}
	// The ground under the map, once: terrain tiles only (tagged), every TerrainGridCell.
	GridBounds = Map->WorldBounds;
	const FVector2D Size = GridBounds.GetSize();
	const float Cell = FMath::Max(100.f, UHitmenGameSettings::Get()->MapTerrainGridCell);
	GridSize = FMath::Clamp(FMath::CeilToInt(FMath::Max(Size.X, Size.Y) / Cell) + 1, 2, 256);
	TerrainGrid.Init(0.f, GridSize * GridSize);
	TerrainKnown.Init(false, GridSize * GridSize);
	const FCollisionObjectQueryParams Objects(ECC_WorldStatic);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(HitmenMapTerrainGrid), false);
	TArray<FHitResult> Hits;
	for (int32 Y = 0; Y < GridSize; ++Y)
	{
		for (int32 X = 0; X < GridSize; ++X)
		{
			const FVector2D Point = GridBounds.Min + FVector2D(X, Y) * Size / (GridSize - 1);
			Hits.Reset();
			World->LineTraceMultiByObjectType(Hits, FVector(Point, 30000.f), FVector(Point, -30000.f), Objects, Params);
			for (const FHitResult& Hit : Hits)
			{
				if (Hit.GetActor() && Hit.GetActor()->ActorHasTag(HitmenTags::Terrain))
				{
					TerrainGrid[Y * GridSize + X] = Hit.ImpactPoint.Z;
					TerrainKnown[Y * GridSize + X] = true;
					break;
				}
			}
		}
	}
}

float UHitmenMapFloorSubsystem::GetTerrainHeight(const FVector& Feet)
{
	Resolve();
	if (!bGridBuilt)
	{
		BuildGrid();
	}
	if (GridSize < 2)
	{
		return Feet.Z;
	}
	// Bilinear over the known corners.
	const FVector2D Alpha = (FVector2D(Feet) - GridBounds.Min) / GridBounds.GetSize() * (GridSize - 1);
	const int32 X0 = FMath::Clamp(FMath::FloorToInt(Alpha.X), 0, GridSize - 2);
	const int32 Y0 = FMath::Clamp(FMath::FloorToInt(Alpha.Y), 0, GridSize - 2);
	const float FX = FMath::Clamp(Alpha.X - X0, 0.f, 1.f);
	const float FY = FMath::Clamp(Alpha.Y - Y0, 0.f, 1.f);
	float Sum = 0.f;
	float Weight = 0.f;
	const int32 Corners[4][2] = { { 0, 0 }, { 1, 0 }, { 0, 1 }, { 1, 1 } };
	for (const auto& Corner : Corners)
	{
		const int32 Index = (Y0 + Corner[1]) * GridSize + X0 + Corner[0];
		const float W = (Corner[0] ? FX : 1.f - FX) * (Corner[1] ? FY : 1.f - FY);
		if (TerrainKnown[Index] && W > 0.f)
		{
			Sum += TerrainGrid[Index] * W;
			Weight += W;
		}
	}
	return Weight > 0.f ? Sum / Weight : Feet.Z;
}

int32 UHitmenMapFloorSubsystem::FindFloorAt(const FVector& Feet)
{
	Resolve();
	if (!Map || Map->Floors.Num() <= 1)
	{
		return 0;
	}
	return Map->FindFloor(Feet, GetTerrainHeight(Feet), UHitmenGameSettings::Get()->MapUndergroundCover);
}
