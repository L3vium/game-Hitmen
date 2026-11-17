// Hitmen — map floors at runtime: which floor of the minimap / pause map a point is on

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "HitmenMapFloorSubsystem.generated.h"

class UHitmenMapDefinition;

/**
 * Answers "which floor is this point on" for the maps (the local player's floor, markers on other floors). Floors
 * measured above the ground read the ground from a coarse grid of the terrain under the map, traced once.
 */
UCLASS()
class HITMEN_API UHitmenMapFloorSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UHitmenMapFloorSubsystem* Get(const UObject* WorldContext);

	/** The current map's definition (null in maps without one). */
	const UHitmenMapDefinition* GetMap() const;

	int32 GetFloorCount() const;

	/** Floor of a point (feet height: a character's location minus its half height). */
	int32 FindFloorAt(const FVector& Feet);

	/** Height of the ground (terrain tiles) under a point; Feet.Z when there is none. */
	float GetTerrainHeight(const FVector& Feet);

private:
	UPROPERTY(Transient)
	TObjectPtr<const UHitmenMapDefinition> Map;

	bool bResolved = false;
	bool bGridBuilt = false;
	int32 GridSize = 0;
	FBox2D GridBounds;
	TArray<float> TerrainGrid;
	TArray<bool> TerrainKnown;

	void Resolve();
	void BuildGrid();
};
