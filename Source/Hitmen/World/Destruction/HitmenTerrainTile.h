// Hitmen — terrain tile: a piece of ground that blasts dig craters into (heightfield tiles, dirt patches)

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "World/Destruction/HitmenDestructionTypes.h"
#include "HitmenTerrainTile.generated.h"

class UStaticMeshComponent;
class UDynamicMeshComponent;
class UMaterialInterface;

/**
 * Ground that can be dug. Either a heightfield tile (Ground: the map's static mesh, tagged HitmenTerrain) that turns
 * into a deformable copy of itself at its first crater, or, without a mesh, a generated dirt patch (PatchSize, a mound
 * MoundHeight high with sloped edges) that is deformable from the start. Craters come from the game state's replicated
 * list (UHitmenDestructionSubsystem), so every machine digs the same; bAllowCraters switches it off for this tile, and
 * Project Settings -> Hitmen -> Destruction -> bGroundCraters for every tile.
 */
UCLASS(Blueprintable)
class HITMEN_API AHitmenTerrainTile : public AActor
{
	GENERATED_BODY()

public:
	AHitmenTerrainTile();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;

	UFUNCTION(BlueprintPure, Category="Hitmen|Destruction")
	bool AllowsCraters() const { return bAllowCraters; }

	/** The tile covers this point (within Radius) seen from above. */
	bool OverlapsXY(const FVector& Point, float Radius) const;

	/** Every machine: digs the crater into this tile (a bowl with a low rim). */
	void ApplyCrater(const FHitmenCrater& Crater);

	UFUNCTION(BlueprintPure, Category="Hitmen|Terrain")
	UStaticMeshComponent* GetGround() const { return Ground; }

	/** Builds the patch again (no Ground mesh), or puts a heightfield tile back to its own mesh (after a mesh change). */
	UFUNCTION(CallInEditor, BlueprintCallable, Category="Hitmen|Terrain")
	void RefreshTile();

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Hitmen|Components")
	TObjectPtr<UStaticMeshComponent> Ground;

	/** The deformable copy (takes over from Ground at the first crater; the generated patch always). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Hitmen|Components")
	TObjectPtr<UDynamicMeshComponent> Deformed;

	/** Blasts dig craters here. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hitmen|Destruction")
	bool bAllowCraters = true;

	/** Height of the low rim around a crater, as a share of its depth. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hitmen|Destruction", meta=(ClampMin="0", ClampMax="1"))
	float CraterRimShare = 0.25f;

	/** Grid spacing of the deformable copy (the heightfield's own cells are 100 cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hitmen|Terrain", meta=(ClampMin="25", Units="cm"))
	float CellSize = 100.f;

	// ---- Generated patch (no Ground mesh) ----
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hitmen|Terrain|Patch")
	FVector2D PatchSize = FVector2D(2000.f, 2000.f);

	/** The patch is a mound this high: craters dig into it, never through the floor under it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hitmen|Terrain|Patch", meta=(ClampMin="0", Units="cm"))
	float MoundHeight = 100.f;

	/** Width of its sloped edges. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hitmen|Terrain|Patch", meta=(ClampMin="0", Units="cm"))
	float MoundSlope = 400.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hitmen|Terrain|Patch")
	TObjectPtr<UMaterialInterface> PatchMaterial;

	/** Juice: a crater was dug here (dust, debris: every machine). */
	UFUNCTION(BlueprintImplementableEvent, Category="Hitmen|Juice")
	void Juice_OnCrater(FVector Center, float Radius);

private:
	bool bDeformable = false;
	int32 NumX = 0;
	int32 NumY = 0;
	FVector2D GridMin = FVector2D::ZeroVector;
	/** Local heights per grid vertex, and whether there is ground there (heightfields have holes for stair wells). */
	TArray<float> Heights;
	TArray<bool> Solid;
	TArray<int32> VertexIds;

	bool IsPatch() const;
	/** Reads the ground into the grid (traces against Ground, or the patch shape). */
	void BuildGrid();
	/** Builds the deformable mesh from the grid and swaps it in for Ground. */
	void BuildDeformedMesh();
};
