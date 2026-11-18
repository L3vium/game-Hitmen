// Hitmen — editor content tools

#include "HitmenContentTools.h"
#include "Data/HitmenMapDefinition.h"

#include "Editor.h"
#include "Algo/BinarySearch.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "NavMesh/RecastNavMesh.h"
#include "NavigationSystem.h"
#include "AssetCompilingManager.h"
#include "Async/TaskGraphInterfaces.h"
#include "Engine/Texture2D.h"
#include "Engine/Font.h"
#include "Engine/FontFace.h"
#include "Fonts/CompositeFont.h"
#include "ImageUtils.h"
#include "CollisionQueryParams.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "Misc/PackageName.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "MeshDescription.h"
#include "StaticMeshAttributes.h"
#include "PhysicsEngine/BodySetup.h"

DEFINE_LOG_CATEGORY_STATIC(LogHitmenContentTools, Log, All);

const FName UHitmenContentTools::TerrainTag(TEXT("HitmenTerrain"));

namespace HitmenMapBake
{
	enum class ECell : uint8 { Void, Floor, Solid };

	struct FCell
	{
		ECell Kind = ECell::Void;
		float Height = 0.f;
	};

	const FLinearColor VoidColor(0.075f, 0.08f, 0.09f);
	const FLinearColor SolidColor(0.2f, 0.215f, 0.24f);
	const FLinearColor FloorLow(0.72f, 0.74f, 0.77f);
	const FLinearColor FloorHigh(0.5f, 0.53f, 0.58f);
	const FLinearColor Outline(0.3f, 0.32f, 0.36f);
}

namespace HitmenMapBake
{
	const FLinearColor BelowColor(0.24f, 0.25f, 0.27f);

	/** A trace from above finds this ground piece (tried at a few points: tiles have holes). */
	bool IsTraceable(const UWorld* World, const AActor* Tile)
	{
		FVector Origin;
		FVector Extent;
		Tile->GetActorBounds(false, Origin, Extent);
		const FCollisionObjectQueryParams Objects(ECC_WorldStatic);
		const FCollisionQueryParams Params(SCENE_QUERY_STAT(HitmenMapTerrainReady), false);
		TArray<FHitResult> Hits;
		for (const FVector2D& Offset : { FVector2D(0.f, 0.f), FVector2D(0.5f, 0.5f), FVector2D(-0.5f, 0.5f), FVector2D(0.5f, -0.5f), FVector2D(-0.5f, -0.5f) })
		{
			const FVector Point = Origin + FVector(Offset.X * Extent.X, Offset.Y * Extent.Y, 0.f);
			Hits.Reset();
			World->LineTraceMultiByObjectType(Hits, FVector(Point.X, Point.Y, 30000.f), FVector(Point.X, Point.Y, -30000.f), Objects, Params);
			if (Hits.ContainsByPredicate([Tile](const FHitResult& Hit) { return Hit.GetActor() == Tile; }))
			{
				return true;
			}
		}
		return false;
	}

	/**
	 * Right after a level loads (the builders load a map and bake it in one go), the terrain tiles (a mesh each) are
	 * not traceable for a moment: traces would miss the ground. Waits (up to TimeOut) until every one answers.
	 */
	void PrepareTerrain(UWorld* World, double TimeOut = 15.0)
	{
		FAssetCompilingManager::Get().FinishAllCompilation();
		TArray<AActor*> Pending;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(UHitmenContentTools::TerrainTag))
			{
				Pending.Add(*It);
			}
		}
		const double Start = FPlatformTime::Seconds();
		while (Pending.Num() > 0)
		{
			Pending.RemoveAll([World](const AActor* Tile) { return IsTraceable(World, Tile); });
			if (Pending.Num() == 0 || FPlatformTime::Seconds() - Start > TimeOut)
			{
				break;
			}
			FTaskGraphInterface::Get().ProcessThreadUntilIdle(ENamedThreads::GameThread);
			FAssetCompilingManager::Get().ProcessAsyncTasks();
			FPlatformProcess::Sleep(0.05f);
		}
		const double Waited = FPlatformTime::Seconds() - Start;
		if (Pending.Num() > 0)
		{
			UE_LOG(LogHitmenContentTools, Warning, TEXT("Map bake: %d ground piece(s) still not traceable after %.1f s (first: %s)."), Pending.Num(), Waited, *Pending[0]->GetActorLabel());
		}
		else if (Waited > 0.01)
		{
			UE_LOG(LogHitmenContentTools, Log, TEXT("Map bake: waited %.2f s for the ground."), Waited);
		}
	}

	/** Ground (terrain tiles) under a point, if any. */
	bool TerrainHeight(const UWorld* World, float X, float Y, float& OutZ)
	{
		TArray<FHitResult> Hits;
		const FCollisionObjectQueryParams Objects(ECC_WorldStatic);
		const FCollisionQueryParams Params(SCENE_QUERY_STAT(HitmenMapTerrain), false);
		World->LineTraceMultiByObjectType(Hits, FVector(X, Y, 30000.f), FVector(X, Y, -30000.f), Objects, Params);
		for (const FHitResult& Hit : Hits)
		{
			if (Hit.GetActor() && Hit.GetActor()->ActorHasTag(UHitmenContentTools::TerrainTag))
			{
				OutZ = Hit.ImpactPoint.Z;
				return true;
			}
		}
		return false;
	}

	/** Drawn and counted (the invisible blockers at the map edge are not). */
	bool IsMapSurface(const FHitResult& Hit)
	{
		const AActor* Actor = Hit.GetActor();
		const UPrimitiveComponent* Component = Hit.GetComponent();
		return Actor && Component && !Actor->IsHidden() && !Component->bHiddenInGame;
	}

	/** A person fits on this surface, at least crouched (30 to 130 cm above it is free: stairs under a low lintel count). */
	bool IsStandable(const UWorld* World, const FVector& Point, const FCollisionObjectQueryParams& Objects, const FCollisionQueryParams& Params)
	{
		const FCollisionShape Sphere = FCollisionShape::MakeSphere(25.f);
		return !World->OverlapAnyTestByObjectType(Point + FVector(0.f, 0.f, 55.f), FQuat::Identity, Objects, Sphere, Params)
			&& !World->OverlapAnyTestByObjectType(Point + FVector(0.f, 0.f, 105.f), FQuat::Identity, Objects, Sphere, Params);
	}

	/** Something built (not the ground) roofs this point within Range: a room, a tunnel. */
	bool HasBuiltCeiling(const UWorld* World, const FVector& Point, float Range, const FCollisionObjectQueryParams& Objects, const FCollisionQueryParams& Params)
	{
		FHitResult Hit;
		return World->LineTraceSingleByObjectType(Hit, Point + FVector(0.f, 0.f, 10.f), Point + FVector(0.f, 0.f, Range), Objects, Params)
			&& Hit.GetActor() && !Hit.GetActor()->ActorHasTag(UHitmenContentTools::TerrainTag);
	}

	/** Ground this far over a passage makes it underground (the stairs out of a tunnel are not). */
	constexpr float UndergroundDepth = 200.f;
	/** Ceilings searched this high above a floor. */
	constexpr float CeilingRange = 800.f;

	/**
	 * Underground: the highest passage floor between Lower and Upper under the ground at (X, Y) (a person fits, a
	 * built ceiling, the ground UndergroundDepth above), false in the rock.
	 */
	bool FindPassage(const UWorld* World, float X, float Y, float Upper, float Lower, const FCollisionObjectQueryParams& Objects, const FCollisionQueryParams& Params, float& OutZ)
	{
		float Top = 0.f;
		if (!TerrainHeight(World, X, Y, Top) || Top - UndergroundDepth < Lower)
		{
			return false;
		}
		TArray<FHitResult> Hits;
		World->LineTraceMultiByObjectType(Hits, FVector(X, Y, Top + 10.f), FVector(X, Y, Lower), Objects, Params);
		for (const FHitResult& Hit : Hits)
		{
			const FVector& Point = Hit.ImpactPoint;
			if (Point.Z <= Upper && Point.Z < Top - UndergroundDepth && Hit.ImpactNormal.Z > 0.7f && IsMapSurface(Hit)
				&& IsStandable(World, Point, Objects, Params) && HasBuiltCeiling(World, Point, CeilingRange, Objects, Params))
			{
				OutZ = Point.Z;
				return true;
			}
		}
		return false;
	}

	/**
	 * Storey heights: the densest heights (counted within +-Gap/2) holding MinSamples or more, no two closer than Gap,
	 * after the Seeds; each one moved to the mean of the heights near it. Ascending.
	 */
	TArray<float> FindPeaks(TArray<float> Heights, float Gap, int32 MinSamples, const TArray<float>& Seeds)
	{
		TArray<float> Peaks = Seeds;
		if (Heights.Num() == 0)
		{
			Peaks.Sort();
			return Peaks;
		}
		Heights.Sort();
		auto CountIn = [&Heights](float Low, float High)
		{
			return int32(Algo::LowerBound(Heights, High) - Algo::LowerBound(Heights, Low));
		};
		struct FCandidate { float Height; int32 Count; };
		TArray<FCandidate> Candidates;
		for (float Height = Heights[0]; Height <= Heights.Last(); Height += 25.f)
		{
			Candidates.Add({ Height, CountIn(Height - Gap * 0.5f, Height + Gap * 0.5f) });
		}
		Candidates.Sort([](const FCandidate& A, const FCandidate& B) { return A.Count > B.Count; });
		for (const FCandidate& Candidate : Candidates)
		{
			if (Candidate.Count < MinSamples)
			{
				break;
			}
			if (!Peaks.ContainsByPredicate([&](float Peak) { return FMath::Abs(Peak - Candidate.Height) < Gap; }))
			{
				// The floor itself: the mean of the heights close to it.
				const int32 First = Algo::LowerBound(Heights, Candidate.Height - Gap * 0.25f);
				const int32 Last = Algo::LowerBound(Heights, Candidate.Height + Gap * 0.25f);
				float Sum = 0.f;
				for (int32 Index = First; Index < Last; ++Index)
				{
					Sum += Heights[Index];
				}
				Peaks.Add(Last > First ? Sum / (Last - First) : Candidate.Height);
			}
		}
		Peaks.Sort();
		return Peaks;
	}

	/** Where gameplay actors stand (doors, ladders, pickups, NPCs: every actor of a Hitmen class but the ground). */
	TArray<FVector> GameplaySpots(UWorld* World)
	{
		TArray<FVector> Spots;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			const UClass* Native = It->GetClass();
			while (Native && !Native->HasAnyClassFlags(CLASS_Native))
			{
				Native = Native->GetSuperClass();
			}
			if (!Native || !Native->GetName().StartsWith(TEXT("Hitmen")) || It->ActorHasTag(UHitmenContentTools::TerrainTag))
			{
				continue;
			}
			FVector Origin;
			FVector Extent;
			It->GetActorBounds(true, Origin, Extent);
			if (Extent.GetMax() > 1.f)
			{
				Spots.Add(FVector(Origin.X, Origin.Y, Origin.Z - Extent.Z));
			}
		}
		return Spots;
	}

	/**
	 * The navmesh polygons you can walk to from a player start or a gameplay actor (doors, ladders, pickups: ladder-only
	 * areas count through their ladders). The cave's floor and ceiling slabs reach into the rock around it: passages
	 * there have navmesh too, but nothing leads to them.
	 */
	struct FReachableNav
	{
		const ARecastNavMesh* NavMesh = nullptr;
		TSet<NavNodeRef> Polys;

		bool IsValid() const { return NavMesh && Polys.Num() > 0; }

		/** A floor at this point is reachable (true when there is no navmesh to ask). */
		bool Reaches(const FVector& Floor) const
		{
			if (!IsValid())
			{
				return true;
			}
			const NavNodeRef Poly = NavMesh->FindNearestPoly(Floor + FVector(0.f, 0.f, 20.f), FVector(45.f, 45.f, 60.f));
			return Poly != INVALID_NAVNODEREF && Polys.Contains(Poly);
		}
	};

	FReachableNav BuildReachableNav(UWorld* World)
	{
		FReachableNav Result;
		UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
		Result.NavMesh = NavSys ? Cast<ARecastNavMesh>(NavSys->GetDefaultNavDataInstance(FNavigationSystem::DontCreate)) : nullptr;
		if (!Result.NavMesh)
		{
			UE_LOG(LogHitmenContentTools, Warning, TEXT("Map bake: no navmesh in %s (bake it first): underground floors keep every passage."), *World->GetMapName());
			return Result;
		}
		TArray<FVector> Seeds = GameplaySpots(World);
		for (TActorIterator<APlayerStart> It(World); It; ++It)
		{
			Seeds.Add(It->GetActorLocation());
		}
		TArray<NavNodeRef> Queue;
		for (const FVector& Seed : Seeds)
		{
			const NavNodeRef Poly = Result.NavMesh->FindNearestPoly(Seed, FVector(150.f, 150.f, 150.f));
			if (Poly != INVALID_NAVNODEREF && !Result.Polys.Contains(Poly))
			{
				Result.Polys.Add(Poly);
				Queue.Add(Poly);
			}
		}
		TArray<NavNodeRef> Neighbors;
		for (int32 Head = 0; Head < Queue.Num(); ++Head)
		{
			Neighbors.Reset();
			Result.NavMesh->GetPolyNeighbors(Queue[Head], Neighbors);
			for (const NavNodeRef Neighbor : Neighbors)
			{
				if (!Result.Polys.Contains(Neighbor))
				{
					Result.Polys.Add(Neighbor);
					Queue.Add(Neighbor);
				}
			}
		}
		UE_LOG(LogHitmenContentTools, Log, TEXT("Map bake: %d navmesh polygons reachable from %d starts and gameplay actors."), Result.Polys.Num(), Seeds.Num());
		return Result;
	}

	/** Creates or replaces a texture asset from pixels. */
	UTexture2D* WriteTexture(const FString& TexturePath, int32 Res, const TArray<FColor>& Pixels)
	{
		const FString AssetName = FPackageName::GetLongPackageAssetName(TexturePath);
		UPackage* Package = CreatePackage(*TexturePath);
		Package->FullyLoad();
		if (UTexture2D* Existing = FindObject<UTexture2D>(Package, *AssetName))
		{
			Existing->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_NonTransactional);
		}
		FCreateTexture2DParameters TextureParams;
		TextureParams.bUseAlpha = false;
		TextureParams.bSRGB = true;
		TextureParams.CompressionSettings = TC_Default;
		TextureParams.TextureGroup = TEXTUREGROUP_UI;
		UTexture2D* Texture = FImageUtils::CreateTexture2D(Res, Res, Pixels, Package, AssetName, RF_Public | RF_Standalone, TextureParams);
		if (Texture)
		{
			Texture->PostEditChange();
			FAssetRegistryModule::AssetCreated(Texture);
			Package->MarkPackageDirty();
		}
		return Texture;
	}

	bool SaveAsset(UObject* Asset)
	{
		if (!Asset)
		{
			return false;
		}
		UPackage* Package = Asset->GetOutermost();
		const FString File = FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension());
		FSavePackageArgs Args;
		Args.TopLevelFlags = RF_Public | RF_Standalone;
		return UPackage::SavePackage(Package, Asset, *File, Args);
	}

	/**
	 * One floor's image: the level cut at the floor's height (above the ground or absolute), walls crossing the cut dark,
	 * the floors of this storey light (darker higher up, outlined where the height steps), the storey below faint.
	 */
	UTexture2D* BakeFloor(const UWorld* World, const FBox2D& Bounds, const FHitmenMapFloor& Floor, const FString& TexturePath, int32 Res)
	{
		const FVector2D Size = Bounds.GetSize();
		const FCollisionObjectQueryParams Objects(ECC_WorldStatic);
		const FCollisionQueryParams Params(SCENE_QUERY_STAT(HitmenMapBake), false);
		TArray<FCell> Cells;
		Cells.SetNum(Res * Res);
		TArray<float> Below;
		Below.Init(TNumericLimits<float>::Lowest(), Res * Res);
		float MinFloor = BIG_NUMBER;
		float MaxFloor = -BIG_NUMBER;
		const bool bUnderground = Floor.Mode == EHitmenMapFloorMode::Underground;
		for (int32 V = 0; V < Res; ++V)
		{
			for (int32 U = 0; U < Res; ++U)
			{
				const float X = Bounds.Max.X - (V + 0.5f) / Res * Size.X;
				const float Y = Bounds.Min.Y + (U + 0.5f) / Res * Size.Y;
				FCell& Cell = Cells[V * Res + U];
				if (Floor.Region.bIsValid && !Floor.Region.IsInside(FVector2D(X, Y)))
				{
					continue;
				}
				if (bUnderground)
				{
					// Passages light, the rock around them dark.
					if (FindPassage(World, X, Y, Floor.CutHeight, Floor.CutHeight - FMath::Max(100.f, Floor.FloorDepth), Objects, Params, Cell.Height))
					{
						Cell.Kind = ECell::Floor;
						MinFloor = FMath::Min(MinFloor, Cell.Height);
						MaxFloor = FMath::Max(MaxFloor, Cell.Height);
					}
					continue;
				}
				float Ground = 0.f;
				if (Floor.Mode == EHitmenMapFloorMode::AboveTerrain && !TerrainHeight(World, X, Y, Ground))
				{
					Ground = 0.f;
				}
				const float Cut = Ground + Floor.CutHeight;
				const float Lower = Floor.FloorDepth > 0.f ? Cut - Floor.FloorDepth : -30000.f;
				FHitResult Hit;
				if (World->OverlapAnyTestByObjectType(FVector(X, Y, Cut), FQuat::Identity, Objects, FCollisionShape::MakeSphere(2.f), Params))
				{
					Cell.Kind = ECell::Solid; // A wall crossing the cut.
				}
				else if (World->LineTraceSingleByObjectType(Hit, FVector(X, Y, Cut), FVector(X, Y, Lower), Objects, Params))
				{
					Cell.Kind = ECell::Floor;
					Cell.Height = Hit.ImpactPoint.Z;
					MinFloor = FMath::Min(MinFloor, Cell.Height);
					MaxFloor = FMath::Max(MaxFloor, Cell.Height);
				}
				else if (Floor.FloorDepth > 0.f && World->LineTraceSingleByObjectType(Hit, FVector(X, Y, Lower), FVector(X, Y, -30000.f), Objects, Params))
				{
					Below[V * Res + U] = Hit.ImpactPoint.Z; // The storey below, faint.
				}
			}
		}
		if (bUnderground)
		{
			// Only the passages you can walk to (the cave's floor and ceiling slabs reach into the rock around it).
			const FReachableNav Reachable = BuildReachableNav(const_cast<UWorld*>(World));
			MinFloor = BIG_NUMBER;
			MaxFloor = -BIG_NUMBER;
			for (int32 Index = 0; Index < Cells.Num(); ++Index)
			{
				FCell& Cell = Cells[Index];
				if (Cell.Kind != ECell::Floor)
				{
					continue;
				}
				const int32 U = Index % Res;
				const int32 V = Index / Res;
				if (!Reachable.Reaches(FVector(Bounds.Max.X - (V + 0.5f) / Res * Size.X, Bounds.Min.Y + (U + 0.5f) / Res * Size.Y, Cell.Height)))
				{
					Cell.Kind = ECell::Void;
					continue;
				}
				MinFloor = FMath::Min(MinFloor, Cell.Height);
				MaxFloor = FMath::Max(MaxFloor, Cell.Height);
			}
		}
		auto At = [&](int32 U, int32 V) -> const FCell&
		{
			return Cells[FMath::Clamp(V, 0, Res - 1) * Res + FMath::Clamp(U, 0, Res - 1)];
		};
		TArray<FColor> Pixels;
		Pixels.SetNum(Res * Res);
		const float HeightRange = FMath::Max(300.f, MaxFloor - MinFloor);
		for (int32 V = 0; V < Res; ++V)
		{
			for (int32 U = 0; U < Res; ++U)
			{
				const FCell& Cell = At(U, V);
				FLinearColor Color = Below[V * Res + U] > TNumericLimits<float>::Lowest() ? BelowColor : VoidColor;
				if (Cell.Kind == ECell::Solid)
				{
					Color = SolidColor;
				}
				else if (Cell.Kind == ECell::Floor)
				{
					const float Alpha = FMath::Clamp((Cell.Height - MinFloor) / HeightRange, 0.f, 1.f);
					Color = FMath::Lerp(FloorLow, FloorHigh, Alpha);
					// Outline where the floor meets a wall, the void or a step.
					for (const FIntPoint& Offset : { FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1) })
					{
						const FCell& Other = At(U + Offset.X, V + Offset.Y);
						if (Other.Kind != ECell::Floor || FMath::Abs(Other.Height - Cell.Height) > 35.f)
						{
							Color = Outline;
							break;
						}
					}
				}
				Pixels[V * Res + U] = Color.ToFColor(true);
			}
		}
		UE_LOG(LogHitmenContentTools, Log, TEXT("Baked %s (%dx%d, floors %.0f..%.0f)."), *TexturePath, Res, Res, MinFloor, MaxFloor);
		return WriteTexture(TexturePath, Res, Pixels);
	}
}

UTexture2D* UHitmenContentTools::BakeMapTexture(UHitmenMapDefinition* Map, const FString& TexturePath, int32 Resolution, float CutHeight)
{
	UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	if (!Map || !World || Resolution < 16)
	{
		UE_LOG(LogHitmenContentTools, Warning, TEXT("BakeMapTexture: no map / editor world."));
		return nullptr;
	}
	HitmenMapBake::PrepareTerrain(World);
	FHitmenMapFloor Ground;
	Ground.CutHeight = CutHeight;
	UTexture2D* Texture = HitmenMapBake::BakeFloor(World, Map->WorldBounds, Ground, TexturePath, Resolution);
	if (Texture)
	{
		Map->Modify();
		Map->MapTexture = Texture;
		Map->MarkPackageDirty();
	}
	return Texture;
}

int32 UHitmenContentTools::BakeMapFloors(UHitmenMapDefinition* Map, const FString& TextureFolder, const FString& BaseName, bool bSave)
{
	UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	if (!Map || !World)
	{
		UE_LOG(LogHitmenContentTools, Warning, TEXT("BakeMapFloors: no map / editor world."));
		return 0;
	}
	HitmenMapBake::PrepareTerrain(World);
	const int32 Res = FMath::Clamp(Map->MapResolution, 128, 4096);
	Map->Modify();
	int32 Baked = 0;
	if (Map->Floors.Num() == 0)
	{
		FHitmenMapFloor Ground;
		if (UTexture2D* Texture = HitmenMapBake::BakeFloor(World, Map->WorldBounds, Ground, TextureFolder / (TEXT("T_Map_") + BaseName), Res))
		{
			Map->MapTexture = Texture;
			Baked = 1;
			if (bSave)
			{
				HitmenMapBake::SaveAsset(Texture);
			}
		}
	}
	for (int32 Index = 0; Index < Map->Floors.Num(); ++Index)
	{
		const FString Path = TextureFolder / FString::Printf(TEXT("T_Map_%s_F%d"), *BaseName, Index);
		if (UTexture2D* Texture = HitmenMapBake::BakeFloor(World, Map->WorldBounds, Map->Floors[Index], Path, Res))
		{
			Map->Floors[Index].Texture = Texture;
			++Baked;
			if (bSave)
			{
				HitmenMapBake::SaveAsset(Texture);
			}
		}
	}
	// The lobby tile and old readers use MapTexture: the ground floor (the first above the ground, or the first).
	if (Map->Floors.Num() > 0)
	{
		int32 GroundFloor = 0;
		for (int32 Index = 0; Index < Map->Floors.Num(); ++Index)
		{
			const FHitmenMapFloor& Floor = Map->Floors[Index];
			if (Floor.Mode == EHitmenMapFloorMode::Absolute || (Floor.Mode == EHitmenMapFloorMode::AboveTerrain && Floor.BandMin <= 0.f && Floor.BandMax > 0.f))
			{
				GroundFloor = Index;
				break;
			}
		}
		Map->MapTexture = Map->Floors[GroundFloor].Texture;
	}
	Map->MarkPackageDirty();
	if (bSave)
	{
		HitmenMapBake::SaveAsset(Map);
	}
	return Baked;
}

int32 UHitmenContentTools::DetectMapFloors(UHitmenMapDefinition* Map, float SampleSpacing, float MinStoreyGap, float MinStoreyArea)
{
	using namespace HitmenMapBake;
	UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	if (!Map || !World)
	{
		return 0;
	}
	HitmenMapBake::PrepareTerrain(World);
	const FBox2D Bounds = Map->WorldBounds;
	const FCollisionObjectQueryParams Objects(ECC_WorldStatic);
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(HitmenDetectFloors), false);
	const float Step = FMath::Max(50.f, SampleSpacing);
	const float Gap = FMath::Max(100.f, MinStoreyGap);
	const int32 MinSamples = FMath::Max(3, FMath::CeilToInt(MinStoreyArea * 10000.f / (Step * Step)));

	// The ground under every sample; the map is measured above it when terrain covers most of it.
	TArray<FVector2D> Points;
	TArray<float> Tops;
	TArray<bool> HasTop;
	int32 Covered = 0;
	const int32 NumX = FMath::Max(1, FMath::CeilToInt((Bounds.Max.X - Bounds.Min.X) / Step));
	const int32 NumY = FMath::Max(1, FMath::CeilToInt((Bounds.Max.Y - Bounds.Min.Y) / Step));
	for (int32 IX = 0; IX < NumX; ++IX)
	{
		const float X = Bounds.Min.X + (IX + 0.5f) * Step;
		for (int32 IY = 0; IY < NumY; ++IY)
		{
			const float Y = Bounds.Min.Y + (IY + 0.5f) * Step;
			float Top = 0.f;
			const bool bTop = TerrainHeight(World, X, Y, Top);
			Points.Add(FVector2D(X, Y));
			Tops.Add(Top);
			HasTop.Add(bTop);
			Covered += bTop ? 1 : 0;
		}
	}
	const bool bTerrain = Covered * 2 >= Points.Num();
	UE_LOG(LogHitmenContentTools, Log, TEXT("Detect floors: %d samples, %d on the ground."), Points.Num(), Covered);

	// Indoor floors (a person fits, a built ceiling above): storeys above the ground, passages well under it.
	struct FPassage { int32 Sample; FVector2D Point; float Z; };
	TArray<float> Indoor;
	TArray<float> Open;
	TArray<FPassage> Passages;
	TArray<FHitResult> Hits;
	for (int32 Sample = 0; Sample < Points.Num(); ++Sample)
	{
		const FVector2D Point = Points[Sample];
		const bool bTop = bTerrain && HasTop[Sample];
		Hits.Reset();
		World->LineTraceMultiByObjectType(Hits, FVector(Point, 30000.f), FVector(Point, -30000.f), Objects, Params);
		for (const FHitResult& Hit : Hits)
		{
			const FVector& At = Hit.ImpactPoint;
			if (Hit.ImpactNormal.Z <= 0.7f || !IsMapSurface(Hit) || !IsStandable(World, At, Objects, Params))
			{
				continue;
			}
			if (!HasBuiltCeiling(World, At, CeilingRange, Objects, Params))
			{
				Open.Add(At.Z);
				continue;
			}
			if (bTop && At.Z < Tops[Sample] - UndergroundDepth)
			{
				Passages.Add({ Sample, Point, float(At.Z) });
			}
			else
			{
				Indoor.Add(bTop ? At.Z - Tops[Sample] : At.Z);
			}
		}
	}

	// Storeys: the ground (0 above the terrain; without terrain the most common floor height), then the indoor peaks.
	TArray<float> Seeds;
	if (bTerrain)
	{
		Seeds.Add(0.f);
	}
	else
	{
		// The most common floor height (10 cm bins): raised platforms all around must not lift it.
		TMap<int32, int32> Bins;
		for (const float Height : Open)
		{
			++Bins.FindOrAdd(FMath::RoundToInt(Height / 10.f));
		}
		for (const float Height : Indoor)
		{
			++Bins.FindOrAdd(FMath::RoundToInt(Height / 10.f));
		}
		int32 BestBin = 0;
		int32 BestCount = -1;
		for (const TPair<int32, int32>& Bin : Bins)
		{
			if (Bin.Value > BestCount)
			{
				BestCount = Bin.Value;
				BestBin = Bin.Key;
			}
		}
		Seeds.Add(BestBin * 10.f);
	}
	const float GroundHeight = Seeds[0];
	const TArray<float> Storeys = FindPeaks(Indoor.FilterByPredicate([&](float Height) { return Height >= GroundHeight - Gap * 0.5f; }), Gap, MinSamples, Seeds);

	// Underground levels: peaks of the passage heights; every passage joins the closest one. Caves and tunnels are not
	// stacked storeys (a den raised in a cave belongs to the cave): their levels are twice MinStoreyGap apart.
	const float LevelGap = Gap * 2.f;
	TArray<float> PassageHeights;
	for (const FPassage& Passage : Passages)
	{
		PassageHeights.Add(Passage.Z);
	}
	const TArray<float> Levels = FindPeaks(PassageHeights, LevelGap, FMath::Max(3, MinSamples / 4), {});
	struct FLevel { float Min = BIG_NUMBER; float Max = -BIG_NUMBER; FBox2D Region = FBox2D(ForceInit); int32 Count = 0; };
	TArray<FLevel> LevelInfo;
	LevelInfo.SetNum(Levels.Num());
	TArray<TArray<float>> LevelHeights;
	LevelHeights.SetNum(Levels.Num());
	for (TArray<float>& Heights : LevelHeights)
	{
		Heights.Init(NAN, Points.Num());
	}
	for (const FPassage& Passage : Passages)
	{
		int32 Best = INDEX_NONE;
		for (int32 Index = 0; Index < Levels.Num(); ++Index)
		{
			const float Distance = FMath::Abs(Passage.Z - Levels[Index]);
			if (Distance < LevelGap && (Best == INDEX_NONE || Distance < FMath::Abs(Passage.Z - Levels[Best])))
			{
				Best = Index;
			}
		}
		if (Best == INDEX_NONE)
		{
			continue;
		}
		float& Height = LevelHeights[Best][Passage.Sample];
		if (FMath::IsNaN(Height) || FMath::Abs(Passage.Z - Levels[Best]) < FMath::Abs(Height - Levels[Best]))
		{
			Height = Passage.Z;
		}
	}
	// Each level keeps the passages you can walk to (the slabs a builder left in the rock are not).
	const FReachableNav Reachable = BuildReachableNav(World);
	for (int32 Index = 0; Index < Levels.Num(); ++Index)
	{
		const TArray<float>& Heights = LevelHeights[Index];
		FLevel& Level = LevelInfo[Index];
		for (int32 Sample = 0; Sample < Heights.Num(); ++Sample)
		{
			if (!FMath::IsNaN(Heights[Sample]) && Reachable.Reaches(FVector(Points[Sample], Heights[Sample])))
			{
				Level.Min = FMath::Min(Level.Min, Heights[Sample]);
				Level.Max = FMath::Max(Level.Max, Heights[Sample]);
				Level.Region += Points[Sample];
				++Level.Count;
			}
		}
		if (Level.Count == 0)
		{
			UE_LOG(LogHitmenContentTools, Log, TEXT("Detect floors: passages around %.0f left out (nothing leads there)."), Levels[Index]);
		}
	}

	Map->Modify();
	Map->Floors.Reset();
	// Lowest first: the deepest underground level, up to the surface, then the storeys.
	LevelInfo.RemoveAll([](const FLevel& Level) { return Level.Count == 0; });
	const int32 NumLevels = LevelInfo.Num();
	for (int32 Index = 0; Index < NumLevels; ++Index)
	{
		const FLevel& Level = LevelInfo[Index];
		FHitmenMapFloor& Floor = Map->Floors.AddDefaulted_GetRef();
		Floor.Mode = EHitmenMapFloorMode::Underground;
		Floor.Name = FText::FromString(NumLevels == 1 ? FString(TEXT("Underground")) : FString::Printf(TEXT("Underground %d"), NumLevels - Index));
		Floor.CutHeight = Level.Max + 50.f;
		Floor.FloorDepth = Floor.CutHeight - (Level.Min - 50.f);
		Floor.BandMin = Level.Min - 150.f;
		Floor.BandMax = Level.Max + 150.f;
		Floor.Region = Level.Region.ExpandBy(Step);
		UE_LOG(LogHitmenContentTools, Log, TEXT("Floor %s: passages %.0f..%.0f (%d), region %s"), *Floor.Name.ToString(), Level.Min, Level.Max, Level.Count, *Floor.Region.ToString());
	}
	const int32 GroundIndex = Storeys.IndexOfByKey(GroundHeight);
	for (int32 Index = 0; Index < Storeys.Num(); ++Index)
	{
		const float Height = Storeys[Index];
		FHitmenMapFloor& Floor = Map->Floors.AddDefaulted_GetRef();
		Floor.Mode = bTerrain ? EHitmenMapFloorMode::AboveTerrain : EHitmenMapFloorMode::Absolute;
		const int32 Level = Index - GroundIndex;
		Floor.Name = Level == 0 ? FText::FromString(TEXT("Ground"))
			: FText::FromString(Level > 0 ? FString::Printf(TEXT("Floor %d"), Level) : FString::Printf(TEXT("Lower %d"), -Level));
		// The cut: a window's height above the floor, under the next storey's floor.
		const bool bLast = Index == Storeys.Num() - 1;
		Floor.CutHeight = Height + (bLast ? 260.f : FMath::Min(260.f, (Storeys[Index + 1] - Height) * 0.75f));
		Floor.FloorDepth = Index == 0 ? 0.f : Floor.CutHeight - (Storeys[Index - 1] + Height) * 0.5f;
		Floor.BandMin = Index == 0 ? -100000.f : (Storeys[Index - 1] + Height) * 0.5f;
		Floor.BandMax = bLast ? 100000.f : (Height + Storeys[Index + 1]) * 0.5f;
		UE_LOG(LogHitmenContentTools, Log, TEXT("Floor %s: at %.0f, cut %.0f, depth %.0f, band %.0f..%.0f"), *Floor.Name.ToString(),
			Height, Floor.CutHeight, Floor.FloorDepth, Floor.BandMin, Floor.BandMax);
	}
	Map->MarkPackageDirty();
	return Map->Floors.Num();
}

UHitmenMapDefinition* UHitmenContentTools::FindMapForEditorLevel()
{
	UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	if (!World)
	{
		return nullptr;
	}
	const FString LevelPackage = World->GetOutermost()->GetName();
	TArray<FAssetData> Assets;
	FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry").Get().GetAssetsByClass(UHitmenMapDefinition::StaticClass()->GetClassPathName(), Assets);
	for (const FAssetData& Asset : Assets)
	{
		UHitmenMapDefinition* Map = Cast<UHitmenMapDefinition>(Asset.GetAsset());
		if (Map && Map->Level.ToSoftObjectPath().GetLongPackageName() == LevelPackage)
		{
			return Map;
		}
	}
	return nullptr;
}

int32 UHitmenContentTools::GenerateMapForEditorLevel(bool bDetectFloors)
{
	UHitmenMapDefinition* Map = FindMapForEditorLevel();
	if (!Map)
	{
		UE_LOG(LogHitmenContentTools, Warning, TEXT("Generate map: no DA_Map points at the open level."));
		return 0;
	}
	if (bDetectFloors)
	{
		DetectMapFloors(Map);
	}
	FString Base = Map->GetName();
	Base.RemoveFromStart(TEXT("DA_Map_"));
	const int32 Baked = BakeMapFloors(Map, TEXT("/Game/Hitmen/UI/Maps"), Base, true);
	UE_LOG(LogHitmenContentTools, Display, TEXT("Generate map: %s, %d floor image(s)."), *Map->GetName(), Baked);
	return Baked;
}

UStaticMesh* UHitmenContentTools::BuildHeightfieldMesh(const FString& AssetPath, const TArray<float>& Heights, int32 NumX, int32 NumY, float Spacing,
	FVector2D Origin, const TArray<FBox2D>& Holes, UMaterialInterface* Material, bool bFlipWinding)
{
	if (NumX < 2 || NumY < 2 || Heights.Num() != NumX * NumY || Spacing <= 0.f)
	{
		UE_LOG(LogHitmenContentTools, Warning, TEXT("BuildHeightfieldMesh: %d heights for %d x %d."), Heights.Num(), NumX, NumY);
		return nullptr;
	}
	const FString AssetName = FPackageName::GetLongPackageAssetName(AssetPath);
	UPackage* Package = CreatePackage(*AssetPath);
	Package->FullyLoad();
	UStaticMesh* Mesh = FindObject<UStaticMesh>(Package, *AssetName);
	if (!Mesh)
	{
		Mesh = NewObject<UStaticMesh>(Package, *AssetName, RF_Public | RF_Standalone);
		FAssetRegistryModule::AssetCreated(Mesh);
	}
	Mesh->Modify();

	auto H = [&](int32 IX, int32 IY) { return Heights[FMath::Clamp(IY, 0, NumY - 1) * NumX + FMath::Clamp(IX, 0, NumX - 1)]; };

	FMeshDescription Description;
	FStaticMeshAttributes Attributes(Description);
	Attributes.Register();
	TVertexAttributesRef<FVector3f> Positions = Attributes.GetVertexPositions();
	TVertexInstanceAttributesRef<FVector3f> Normals = Attributes.GetVertexInstanceNormals();
	TVertexInstanceAttributesRef<FVector2f> UVs = Attributes.GetVertexInstanceUVs();
	TPolygonGroupAttributesRef<FName> SlotNames = Attributes.GetPolygonGroupMaterialSlotNames();
	Description.ReserveNewVertices(NumX * NumY);
	Description.ReserveNewVertexInstances(NumX * NumY);

	// One vertex and one instance per grid point (smooth shading); normals from the neighbours.
	TArray<FVertexInstanceID> Instances;
	Instances.SetNum(NumX * NumY);
	for (int32 IY = 0; IY < NumY; ++IY)
	{
		for (int32 IX = 0; IX < NumX; ++IX)
		{
			const FVertexID Vertex = Description.CreateVertex();
			Positions[Vertex] = FVector3f(IX * Spacing, IY * Spacing, H(IX, IY));
			const FVertexInstanceID Instance = Description.CreateVertexInstance(Vertex);
			const FVector3f Normal = FVector3f(-(H(IX + 1, IY) - H(IX - 1, IY)) / (2.f * Spacing), -(H(IX, IY + 1) - H(IX, IY - 1)) / (2.f * Spacing), 1.f).GetSafeNormal();
			Normals[Instance] = Normal;
			// World-scale UVs (1 UV = 10 m) so textures line up across tiles.
			UVs.Set(Instance, 0, FVector2f((Origin.X + IX * Spacing) / 1000.f, (Origin.Y + IY * Spacing) / 1000.f));
			Instances[IY * NumX + IX] = Instance;
		}
	}
	const FPolygonGroupID Group = Description.CreatePolygonGroup();
	SlotNames[Group] = TEXT("Terrain");
	int32 Quads = 0;
	for (int32 IY = 0; IY < NumY - 1; ++IY)
	{
		for (int32 IX = 0; IX < NumX - 1; ++IX)
		{
			const FVector2D Centre(Origin.X + (IX + 0.5f) * Spacing, Origin.Y + (IY + 0.5f) * Spacing);
			bool bHole = false;
			for (const FBox2D& Hole : Holes)
			{
				bHole |= Hole.IsInside(Centre);
			}
			if (bHole)
			{
				continue;
			}
			const FVertexInstanceID V00 = Instances[IY * NumX + IX];
			const FVertexInstanceID V10 = Instances[IY * NumX + IX + 1];
			const FVertexInstanceID V01 = Instances[(IY + 1) * NumX + IX];
			const FVertexInstanceID V11 = Instances[(IY + 1) * NumX + IX + 1];
			if (bFlipWinding)
			{
				Description.CreatePolygon(Group, TArray<FVertexInstanceID>{ V00, V10, V11 });
				Description.CreatePolygon(Group, TArray<FVertexInstanceID>{ V00, V11, V01 });
			}
			else
			{
				Description.CreatePolygon(Group, TArray<FVertexInstanceID>{ V00, V11, V10 });
				Description.CreatePolygon(Group, TArray<FVertexInstanceID>{ V00, V01, V11 });
			}
			++Quads;
		}
	}

	Mesh->SetNumSourceModels(0);
	FStaticMeshSourceModel& Source = Mesh->AddSourceModel();
	Source.BuildSettings.bRecomputeNormals = false;
	Source.BuildSettings.bRecomputeTangents = true;
	Source.BuildSettings.bGenerateLightmapUVs = false;
	Source.BuildSettings.bUseMikkTSpace = true;
	Mesh->CreateMeshDescription(0, MoveTemp(Description));
	Mesh->CommitMeshDescription(0);
	TArray<FStaticMaterial> Materials;
	Materials.Add(FStaticMaterial(Material, TEXT("Terrain"), TEXT("Terrain")));
	Mesh->SetStaticMaterials(Materials);
	Mesh->Build(true);

	// The mesh is its own collision: the navmesh, traces and footsteps follow every slope.
	Mesh->CreateBodySetup();
	if (UBodySetup* Body = Mesh->GetBodySetup())
	{
		Body->Modify();
		Body->CollisionTraceFlag = CTF_UseComplexAsSimple;
		Body->InvalidatePhysicsData();
		Body->CreatePhysicsMeshes();
	}
	Mesh->PostEditChange();
	Mesh->MarkPackageDirty();

	const FString Filename = FPackageName::LongPackageNameToFilename(AssetPath, FPackageName::GetAssetPackageExtension());
	FSavePackageArgs SaveArgs;
	SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
	UPackage::SavePackage(Package, Mesh, *Filename, SaveArgs);
	UE_LOG(LogHitmenContentTools, Log, TEXT("Terrain tile %s: %d x %d, %d quads."), *AssetPath, NumX, NumY, Quads);
	return Mesh;
}

UFont* UHitmenContentTools::BuildCompositeFont(const FString& FontPath, const TArray<UFontFace*>& Faces, const TArray<FName>& TypefaceNames)
{
	if (Faces.Num() == 0 || Faces.Num() != TypefaceNames.Num())
	{
		UE_LOG(LogHitmenContentTools, Warning, TEXT("BuildCompositeFont: faces and names must match."));
		return nullptr;
	}
	const FString AssetName = FPackageName::GetLongPackageAssetName(FontPath);
	UPackage* Package = CreatePackage(*FontPath);
	Package->FullyLoad();
	UFont* Font = FindObject<UFont>(Package, *AssetName);
	if (!Font)
	{
		Font = NewObject<UFont>(Package, *AssetName, RF_Public | RF_Standalone);
		FAssetRegistryModule::AssetCreated(Font);
	}
	Font->Modify();
	Font->FontCacheType = EFontCacheType::Runtime;
	FTypeface& Typeface = Font->GetMutableInternalCompositeFont().DefaultTypeface;
	Typeface.Fonts.Reset();
	for (int32 Index = 0; Index < Faces.Num(); ++Index)
	{
		if (Faces[Index])
		{
			FTypefaceEntry& Entry = Typeface.Fonts.AddDefaulted_GetRef();
			Entry.Name = TypefaceNames[Index];
			Entry.Font = FFontData(Faces[Index]);
		}
	}
	Font->PostEditChange();
	Package->MarkPackageDirty();
	return Font;
}
