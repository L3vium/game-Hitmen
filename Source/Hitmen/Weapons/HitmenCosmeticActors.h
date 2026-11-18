// Hitmen — short-lived cosmetic actors (local only, never replicated): bullet tracers and light bursts

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "Data/HitmenWeaponData.h"
#include "HitmenCosmeticActors.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;

/**
 * A bright streak that runs from the muzzle to the impact (shotgun pellets, machine guns, turrets).
 * Spawn with AHitmenTracer::SpawnTracer; it goes back to the pool (UHitmenCosmeticPool) once it reached the end.
 */
UCLASS(NotBlueprintable)
class HITMEN_API AHitmenTracer : public AActor
{
	GENERATED_BODY()

public:
	AHitmenTracer();

	/** Local cosmetic: a tracer from Start to End (nothing on a dedicated server): a moving streak, or with Speed 0 a
	 *  trail over the whole line that fades out. */
	static void SpawnTracer(UWorld* World, const FVector& Start, const FVector& End, UMaterialInterface* Material, const FLinearColor& Color,
		const FHitmenTracerStyle& Style = FHitmenTracerStyle());

	/** Local cosmetic: a soft smoke trail over the whole line that lingers, widens and fades (Style.Smoke*). */
	static void SpawnSmokeTrail(UWorld* World, const FVector& Start, const FVector& End, UMaterialInterface* Material, const FHitmenTracerStyle& Style);

	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(VisibleAnywhere, Category="Hitmen|Components")
	TObjectPtr<UStaticMeshComponent> Mesh;

	FHitmenTracerStyle Style;

	/** Ready for a new shot (the pool's): visible, ticking, from the start, with this material. */
	void Prepare(const FVector& InStart, const FVector& InEnd, UMaterialInterface* Material, bool bInSmoke);

private:
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Instance;
	float Age = 0.f;
	bool bSmoke = false;
	FVector Start = FVector::ZeroVector;
	FVector End = FVector::ZeroVector;
	float Travelled = 0.f;
};

/**
 * A glowing sphere that grows and fades with a point light: muzzle glows, flashbang flashes.
 * Uses a translucent unlit material with a vector "Color" and a scalar "Opacity" parameter.
 */
UCLASS(NotBlueprintable)
class HITMEN_API AHitmenFlashBurst : public AActor
{
	GENERATED_BODY()

public:
	AHitmenFlashBurst();

	/** Local cosmetic burst (nothing on a dedicated server). Radii in cm; LightIntensity in candelas (0 = no light). */
	static void SpawnBurst(UWorld* World, const FVector& Location, UMaterialInterface* Material, const FLinearColor& Color,
		float StartRadius, float EndRadius, float Duration, float LightIntensity, float LightRadius);

	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(VisibleAnywhere, Category="Hitmen|Components")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, Category="Hitmen|Components")
	TObjectPtr<UPointLightComponent> Light;

	/** Ready for a new burst (the pool's): visible, ticking, with this material (none: light only). */
	void Prepare(UMaterialInterface* InMaterial);

private:
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Material;

	FLinearColor Color = FLinearColor::White;
	float StartRadius = 10.f;
	float EndRadius = 100.f;
	float Duration = 0.1f;
	float LightIntensity = 0.f;
	float Elapsed = 0.f;
};

/**
 * Tracers and bursts are spawned once and reused: a finished one hides and waits here (up to MaxIdle of each) instead
 * of being destroyed, so a minigun or a shotgun does not spawn an actor per pellet. Local only.
 */
UCLASS()
class HITMEN_API UHitmenCosmeticPool : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UHitmenCosmeticPool* Get(const UWorld* World);

	AHitmenTracer* AcquireTracer(const FVector& Location);
	AHitmenFlashBurst* AcquireBurst(const FVector& Location);

	/** Hides it and keeps it for the next one (destroys it past MaxIdle). */
	void Release(AActor* Cosmetic);

	static constexpr int32 MaxIdle = 64;

private:
	UPROPERTY(Transient)
	TArray<TObjectPtr<AHitmenTracer>> IdleTracers;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AHitmenFlashBurst>> IdleBursts;
};
