// Hitmen — destruction: blasts break destructible pieces and dig craters in deformable ground

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "World/Destruction/HitmenDestructionTypes.h"
#include "HitmenDestructionSubsystem.generated.h"

/**
 * Server: ApplyBlast breaks the destructible pieces a blast reaches (UHitmenDestructibleComponent) and, when it touches
 * deformable ground (AHitmenTerrainTile), records a crater on the game state. Every machine: craters recorded there are
 * dug into the tiles they cover (ApplyCrater), the same everywhere and for late joiners.
 */
UCLASS()
class HITMEN_API UHitmenDestructionSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UHitmenDestructionSubsystem* Get(const UObject* WorldContext);

	/** Server: the destruction part of a blast at Origin (call it with the explosion). */
	static void ApplyBlast(const UObject* WorldContext, const FVector& Origin, const FHitmenBlastDestruction& Blast);

	/** Every machine: digs a crater into the deformable tiles it covers. */
	void ApplyCrater(const FHitmenCrater& Crater);
};
