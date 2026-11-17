// Hitmen — a playable map entry for the lobby carousel

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "HitmenMapDefinition.generated.h"

class UHitmenMatchRules;

/** How a map floor's heights are measured. */
UENUM(BlueprintType)
enum class EHitmenMapFloorMode : uint8
{
	/** Above the ground under each point (hills, terraces): a storey of a house on a hillside. */
	AboveTerrain,
	/** World heights (flat maps, the gym). */
	Absolute,
	/**
	 * Tunnels, basements and caves: world heights, drawn only under the ground (rock dark, passages light). You are on
	 * it only with the ground well above you (Project Settings -> Hitmen -> Maps -> MapUndergroundCover).
	 */
	Underground
};

/**
 * One floor of the minimap / pause map: where the map cuts through the level (its own baked image) and which feet
 * heights count as being on it. Detect floors (LD tab) proposes them from the level; Generate map bakes every one.
 * Adjust here when a floor shows the wrong rooms (cut height, depth) or switches too early (band).
 */
USTRUCT(BlueprintType)
struct HITMEN_API FHitmenMapFloor
{
	GENERATED_BODY()

	/** Shown on the floor tabs ("Ground", "Floor 1", "Underground 1"). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hitmen|Map")
	FText Name;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hitmen|Map")
	EHitmenMapFloorMode Mode = EHitmenMapFloorMode::AboveTerrain;

	/** The map cuts the level this high (above the ground, or a world height): walls crossing it are drawn as walls. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hitmen|Map", meta=(Units="cm"))
	float CutHeight = 260.f;

	/**
	 * Only floors this far under the cut belong to this floor (the storey below shows dimmed); 0 = all of them.
	 * Underground: the passages between CutHeight - FloorDepth and CutHeight.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hitmen|Map", meta=(ClampMin="0", Units="cm"))
	float FloorDepth = 0.f;

	/** You are on this floor while your feet are between these heights (same measure as Mode). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hitmen|Map", meta=(Units="cm"))
	float BandMin = -100000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hitmen|Map", meta=(Units="cm"))
	float BandMax = 100000.f;

	/** Where this floor exists seen from above (world XY; unset = the whole map). Outside it the image is empty. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hitmen|Map")
	FBox2D Region = FBox2D(ForceInit);

	/** Its baked image (Generate map writes it). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hitmen|Map")
	TSoftObjectPtr<UTexture2D> Texture;
};

UCLASS(BlueprintType)
class HITMEN_API UHitmenMapDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Map")
	FText DisplayName;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Map", meta=(MultiLine=true))
	FText Description;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Map")
	TSoftObjectPtr<UTexture2D> Thumbnail;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Map")
	TSoftObjectPtr<UWorld> Level;

	/** Hidden maps are not shown in the lobby carousel (gym, test maps). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Map")
	bool bShowInCarousel = true;

	/** Rules override for this map; falls back to the project default rules. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Map")
	TObjectPtr<UHitmenMatchRules> RulesOverride;

	/** Map bounds used by the minimap and pause map (world XY). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Map")
	FBox2D WorldBounds = FBox2D(FVector2D(-20000.f, -20000.f), FVector2D(20000.f, 20000.f));

	/** Top-down texture for the minimap / pause map (optional, team-made); the first floor's image when there are floors. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Map")
	TSoftObjectPtr<UTexture2D> MapTexture;

	/** Floors of the map, lowest first (empty: one floor, MapTexture). Detect floors / Generate map in the LD tab. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Map")
	TArray<FHitmenMapFloor> Floors;

	/** Baked image size (pixels) of each floor. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Map", meta=(ClampMin="128", ClampMax="4096"))
	int32 MapResolution = 1024;

	int32 GetFloorCount() const { return FMath::Max(1, Floors.Num()); }

	/** The image of a floor (MapTexture when the map has no floors). */
	TSoftObjectPtr<UTexture2D> GetFloorTexture(int32 Floor) const
	{
		return Floors.IsValidIndex(Floor) && !Floors[Floor].Texture.IsNull() ? Floors[Floor].Texture : MapTexture;
	}

	FText GetFloorName(int32 Floor) const { return Floors.IsValidIndex(Floor) ? Floors[Floor].Name : FText::GetEmpty(); }

	/**
	 * The floor these feet are on (TerrainZ: the top of the ground at their XY). Underground floors first (in their
	 * region and band, with the ground at least UndergroundCover above), then the band holding them, else the closest.
	 */
	int32 FindFloor(const FVector& Feet, float TerrainZ, float UndergroundCover) const
	{
		for (int32 Index = 0; Index < Floors.Num(); ++Index)
		{
			const FHitmenMapFloor& Floor = Floors[Index];
			if (Floor.Mode == EHitmenMapFloorMode::Underground && TerrainZ - Feet.Z >= UndergroundCover
				&& Feet.Z >= Floor.BandMin && Feet.Z < Floor.BandMax && (!Floor.Region.bIsValid || Floor.Region.IsInside(FVector2D(Feet))))
			{
				return Index;
			}
		}
		int32 Best = 0;
		float BestGap = TNumericLimits<float>::Max();
		for (int32 Index = 0; Index < Floors.Num(); ++Index)
		{
			const FHitmenMapFloor& Floor = Floors[Index];
			if (Floor.Mode == EHitmenMapFloorMode::Underground)
			{
				continue;
			}
			const float Height = Floor.Mode == EHitmenMapFloorMode::AboveTerrain ? Feet.Z - TerrainZ : Feet.Z;
			if (Height >= Floor.BandMin && Height < Floor.BandMax)
			{
				return Index;
			}
			const float Gap = Height < Floor.BandMin ? Floor.BandMin - Height : Height - Floor.BandMax;
			if (Gap < BestGap)
			{
				BestGap = Gap;
				Best = Index;
			}
		}
		return Best;
	}

	virtual FPrimaryAssetId GetPrimaryAssetId() const override
	{
		return FPrimaryAssetId(TEXT("HitmenMap"), GetFName());
	}
};
