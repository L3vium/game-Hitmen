// Hitmen — cover barrier look: the piece mesh repeated along a cover barrier (jersey barrier, sandbags, crates...)

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "HitmenCoverStyle.generated.h"

class UStaticMesh;
class UMaterialInterface;

/**
 * One look for AHitmenCoverBarrier: a piece mesh laid along the barrier's length, scaled to the barrier's height and
 * depth. Duplicate DA_CoverStyle_Jersey to make a new one and swap the mesh / material: no code involved.
 */
UCLASS(BlueprintType)
class HITMEN_API UHitmenCoverStyle : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** One piece; scaled from MeshSize to SegmentLength x depth x height. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Cover")
	TObjectPtr<UStaticMesh> Mesh;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Cover")
	TObjectPtr<UMaterialInterface> Material;

	/** The mesh's own size (cm): the engine cube is 100 x 100 x 100. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Cover")
	FVector MeshSize = FVector(100.f);

	/** One piece every this many cm along the barrier. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Cover", meta=(ClampMin="10", Units="cm"))
	float SegmentLength = 100.f;

	/** Gap left between two pieces (crates); 0 = a continuous wall. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Cover", meta=(ClampMin="0", Units="cm"))
	float PieceGap = 0.f;

	/** Height of a barrier of this style (the cover metric: a crouched body fits under it, and it can be vaulted). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Cover", meta=(ClampMin="40", Units="cm"))
	float DefaultHeight = 115.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Cover", meta=(ClampMin="10", Units="cm"))
	float DefaultDepth = 40.f;

	/** Random turn of each piece (sandbags, crates). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Cover", meta=(ClampMin="0", Units="deg"))
	float YawJitter = 0.f;

	/** Random size change of each piece's length and depth (0.05 = up to 5 % smaller); the height never changes. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Cover", meta=(ClampMin="0", ClampMax="0.5"))
	float ScaleJitter = 0.f;
};
