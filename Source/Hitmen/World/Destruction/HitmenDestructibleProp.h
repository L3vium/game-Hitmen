// Hitmen — destructible prop: a crate, a fence, a wall section... that blasts (and bullets, if set) break

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HitmenDestructibleProp.generated.h"

class UStaticMeshComponent;
class UHitmenDestructibleComponent;

/** One mesh and a destructible component (category, toggle, strength, bullets, juice set on the Blueprint). */
UCLASS(Blueprintable)
class HITMEN_API AHitmenDestructibleProp : public AActor
{
	GENERATED_BODY()

public:
	AHitmenDestructibleProp();

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Hitmen|Components")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Hitmen|Components")
	TObjectPtr<UHitmenDestructibleComponent> Destructible;
};
