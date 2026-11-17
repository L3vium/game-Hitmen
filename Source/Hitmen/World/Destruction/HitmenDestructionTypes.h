// Hitmen — destruction data: what a blast breaks and digs, what kind of piece breaks

#pragma once

#include "CoreMinimal.h"
#include "HitmenDestructionTypes.generated.h"

/** What a destructible piece is: each kind has its own switch (Project Settings -> Hitmen -> Destruction). */
UENUM(BlueprintType)
enum class EHitmenDestructibleCategory : uint8
{
	Wall,
	Cover,
	Prop
};

/**
 * What a blast (shell, rocket, grenade, C4, barrel, a tank blowing up) breaks and digs, on top of its damage. By
 * default it follows the explosion itself (its radius and damage, with the shares in Project Settings -> Hitmen ->
 * Destruction), so every explosion in the game breaks walls, cover and props and digs the ground the same way.
 */
USTRUCT(BlueprintType)
struct HITMEN_API FHitmenBlastDestruction
{
	GENERATED_BODY()

	/** On: worked out from the explosion's radius and damage (every explosion alike). Off: the values below. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Destruction")
	bool bFromExplosion = true;

	/** Destructible pieces this close break when the blast is strong enough for them (0 = none). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Destruction", meta=(ClampMin="0", Units="cm"))
	float Radius = 0.f;

	/** Strength at the centre, falling off to none at Radius; a piece breaks when it gets its BreakDamage. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Destruction", meta=(ClampMin="0"))
	float Damage = 100.f;

	/** A crater in the ground this wide when the blast touches deformable terrain (0 = none). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Destruction", meta=(ClampMin="0", Units="cm"))
	float CraterRadius = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Destruction", meta=(ClampMin="0", Units="cm"))
	float CraterDepth = 0.f;
};

/** A crater dug in the ground (replicated on the game state: every machine digs the same, late joiners too). */
USTRUCT(BlueprintType)
struct HITMEN_API FHitmenCrater
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category="Hitmen|Destruction")
	FVector_NetQuantize Center = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category="Hitmen|Destruction")
	float Radius = 0.f;

	UPROPERTY(BlueprintReadOnly, Category="Hitmen|Destruction")
	float Depth = 0.f;
};
