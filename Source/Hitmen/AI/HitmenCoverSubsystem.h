// Hitmen — cover slots: spots behind low cover (barriers, and any low block tagged HitmenCover) that guards claim in a fight

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "HitmenCoverSubsystem.generated.h"

/** A floor spot right behind low cover; Normal points away from the cover (the side the spot is on). */
USTRUCT(BlueprintType)
struct HITMEN_API FHitmenCoverSlot
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category="Hitmen|Cover")
	FVector Location = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category="Hitmen|Cover")
	FVector Normal = FVector::ForwardVector;

	/** Height of the cover in front of the spot (cm above the floor). */
	UPROPERTY(BlueprintReadOnly, Category="Hitmen|Cover")
	float Height = 0.f;

	TWeakObjectPtr<AActor> Source;
	TWeakObjectPtr<AActor> Claimant;
};

/**
 * Server-side registry of cover slots. AHitmenCoverBarrier registers its own; at world start any other actor tagged
 * HitmenCover (LD blocks, PCG cover lines) gets slots along the long faces of its bounds. Guards claim a slot so two
 * never crouch at the same spot (UBTTask_HitmenFindCover).
 */
UCLASS()
class HITMEN_API UHitmenCoverSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UHitmenCoverSubsystem* Get(const UObject* WorldContext);

	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	/** Replaces the slots of Source. */
	void Register(AActor* Source, const TArray<FHitmenCoverSlot>& NewSlots);
	void Unregister(const AActor* Source);

	/** Slots within Radius of Center (indices, valid until the next Register / Unregister). */
	void GatherSlots(const FVector& Center, float Radius, TArray<int32>& OutIndices) const;

	const FHitmenCoverSlot& GetSlot(int32 Index) const { return Slots[Index]; }
	int32 NumSlots() const { return Slots.Num(); }

	bool IsClaimedByOther(int32 Index, const AActor* Claimant) const;
	/** Claims one slot (and releases any other the claimant held). */
	void Claim(int32 Index, AActor* Claimant);
	void ReleaseAll(const AActor* Claimant);

	/**
	 * Slots every CoverSlotSpacing along both long faces of a box (centre, rotation, half size), CoverSlotStandOff out
	 * from the face, on the navmesh when there is one (Project Settings -> Hitmen -> Cover). Boxes too low or too tall
	 * for crouching behind (MinCoverHeight, MaxCoverHeight) give none.
	 */
	static void MakeSlotsAlongBox(const UWorld* World, const FTransform& Box, const FVector& HalfExtent, AActor* Source, TArray<FHitmenCoverSlot>& OutSlots);

private:
	UPROPERTY()
	TArray<FHitmenCoverSlot> Slots;
};
