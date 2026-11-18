// Hitmen — cover barrier: a low wall (jersey barrier, sandbags, crates...) a crouched body hides behind and guards fight from

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HitmenCoverBarrier.generated.h"

class UInstancedStaticMeshComponent;
class UHitmenCoverStyle;
struct FHitmenCoverSlot;

/**
 * Low cover laid along its X axis: pieces of its Style repeated over Length, Height high (the cover metric, 115 by
 * default: a crouched body is fully hidden behind it, a standing one shoots over it, and it can be vaulted).
 * On the server it gives guards cover slots on both faces (UHitmenCoverSubsystem).
 */
UCLASS(Blueprintable)
class HITMEN_API AHitmenCoverBarrier : public AActor
{
	GENERATED_BODY()

public:
	AHitmenCoverBarrier();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION(BlueprintPure, Category="Hitmen|Cover")
	float GetCoverHeight() const;

	UFUNCTION(BlueprintPure, Category="Hitmen|Cover")
	float GetCoverDepth() const;

	/** Rebuilds the pieces (after changing the style asset). */
	UFUNCTION(CallInEditor, BlueprintCallable, Category="Hitmen|Cover")
	void RebuildPieces();

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Hitmen|Components")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Hitmen|Components")
	TObjectPtr<UInstancedStaticMeshComponent> Pieces;

	/** Blasts break it piece by piece (category Cover: its toggle and Project Settings -> Hitmen -> Destruction). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Hitmen|Components")
	TObjectPtr<class UHitmenDestructibleComponent> Destructible;

	/** Server: the cover slots again, without the broken pieces. */
	UFUNCTION()
	void HandlePiecesBroken(FVector Location);

	void RegisterSlots();

	/** The look (DA_CoverStyle_*): piece mesh, material, spacing, default height and depth. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hitmen|Cover")
	TObjectPtr<UHitmenCoverStyle> Style;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hitmen|Cover", meta=(ClampMin="50", Units="cm"))
	float Length = 300.f;

	/** 0 = the style's height (the cover metric). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hitmen|Cover", meta=(ClampMin="0", Units="cm"))
	float Height = 0.f;

	/** 0 = the style's depth. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hitmen|Cover", meta=(ClampMin="0", Units="cm"))
	float Depth = 0.f;

	/** Seed of the random turn / size of the pieces (sandbags, crates). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hitmen|Cover")
	int32 Seed = 0;

	/** Guards take cover at it (slots on both faces). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hitmen|Cover")
	bool bGivesCoverSlots = true;
};
