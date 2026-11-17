// Hitmen — terrain tile

#include "World/Destruction/HitmenTerrainTile.h"
#include "Hitmen.h"
#include "Components/DynamicMeshComponent.h"
#include "UDynamicMesh.h"
#include "Components/StaticMeshComponent.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "DynamicMesh/MeshNormals.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "NavigationSystem.h"

using namespace UE::Geometry;

AHitmenTerrainTile::AHitmenTerrainTile()
{
	PrimaryActorTick.bCanEverTick = false;
	Ground = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Ground"));
	SetRootComponent(Ground);
	Ground->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	Deformed = CreateDefaultSubobject<UDynamicMeshComponent>(TEXT("Deformed"));
	Deformed->SetupAttachment(Ground);
	Deformed->SetVisibility(false);
	Deformed->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Deformed->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	Tags.Add(HitmenTags::Terrain);
}

bool AHitmenTerrainTile::IsPatch() const
{
	return !Ground || !Ground->GetStaticMesh();
}

void AHitmenTerrainTile::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	RefreshTile();
}

void AHitmenTerrainTile::RefreshTile()
{
	bDeformable = false;
	if (IsPatch())
	{
		// A generated patch shows (and blocks) in the editor too.
		BuildGrid();
		BuildDeformedMesh();
		return;
	}
	// A heightfield tile draws and blocks with its own mesh until its first crater: no copy before that.
	Deformed->GetDynamicMesh()->Reset();
	Deformed->SetVisibility(false);
	Deformed->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Ground->SetVisibility(true);
	Ground->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
}

void AHitmenTerrainTile::BeginPlay()
{
	Super::BeginPlay();
	RefreshTile();
}

bool AHitmenTerrainTile::OverlapsXY(const FVector& Point, float Radius) const
{
	FVector Origin, Extent;
	GetActorBounds(false, Origin, Extent);
	if (IsPatch())
	{
		Origin = GetActorLocation();
		Extent = FVector(PatchSize * 0.5f * FVector2D(GetActorScale3D()), 0.f);
	}
	return FMath::Abs(Point.X - Origin.X) <= Extent.X + Radius && FMath::Abs(Point.Y - Origin.Y) <= Extent.Y + Radius;
}

void AHitmenTerrainTile::BuildGrid()
{
	FVector2D Size;
	float TopZ = 0.f;
	float BottomZ = 0.f;
	if (IsPatch())
	{
		Size = PatchSize;
		GridMin = -PatchSize * 0.5f;
	}
	else
	{
		const FBox Box = Ground->GetStaticMesh()->GetBoundingBox();
		GridMin = FVector2D(Box.Min.X, Box.Min.Y);
		Size = FVector2D(Box.Max.X - Box.Min.X, Box.Max.Y - Box.Min.Y);
		TopZ = Box.Max.Z + 100.f;
		BottomZ = Box.Min.Z - 100.f;
	}
	const float Cell = FMath::Max(25.f, CellSize);
	NumX = FMath::Max(2, FMath::RoundToInt(Size.X / Cell) + 1);
	NumY = FMath::Max(2, FMath::RoundToInt(Size.Y / Cell) + 1);
	const FVector2D Step(Size.X / (NumX - 1), Size.Y / (NumY - 1));
	Heights.SetNumZeroed(NumX * NumY);
	Solid.SetNumZeroed(NumX * NumY);
	const FTransform& ToWorld = Ground->GetComponentTransform();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(HitmenTerrainGrid), true);
	for (int32 Y = 0; Y < NumY; ++Y)
	{
		for (int32 X = 0; X < NumX; ++X)
		{
			const int32 Index = Y * NumX + X;
			const FVector2D Local = GridMin + FVector2D(X * Step.X, Y * Step.Y);
			if (IsPatch())
			{
				// A mound: flat on top, sloped edges down to the floor.
				const float Edge = FMath::Min(FMath::Min(Local.X - GridMin.X, GridMin.X + Size.X - Local.X), FMath::Min(Local.Y - GridMin.Y, GridMin.Y + Size.Y - Local.Y));
				Heights[Index] = MoundHeight * FMath::SmoothStep(0.f, FMath::Max(1.f, MoundSlope), Edge);
				Solid[Index] = true;
				continue;
			}
			// The heightfield's own surface (holes stay holes).
			FHitResult Hit;
			const FVector Start = ToWorld.TransformPosition(FVector(Local, TopZ));
			const FVector End = ToWorld.TransformPosition(FVector(Local, BottomZ));
			if (Ground->LineTraceComponent(Hit, Start, End, Params))
			{
				Heights[Index] = ToWorld.InverseTransformPosition(Hit.ImpactPoint).Z;
				Solid[Index] = true;
			}
		}
	}
}

void AHitmenTerrainTile::BuildDeformedMesh()
{
	if (NumX < 2 || NumY < 2)
	{
		return;
	}
	const FVector2D Step = IsPatch()
		? FVector2D(PatchSize.X / (NumX - 1), PatchSize.Y / (NumY - 1))
		: FVector2D((Ground->GetStaticMesh()->GetBoundingBox().Max.X - GridMin.X) / (NumX - 1), (Ground->GetStaticMesh()->GetBoundingBox().Max.Y - GridMin.Y) / (NumY - 1));
	FDynamicMesh3 Mesh;
	Mesh.EnableAttributes();
	FDynamicMeshUVOverlay* UVs = Mesh.Attributes()->PrimaryUV();
	VertexIds.Init(INDEX_NONE, NumX * NumY);
	TArray<int32> UVIds;
	UVIds.Init(INDEX_NONE, NumX * NumY);
	for (int32 Index = 0; Index < NumX * NumY; ++Index)
	{
		if (Solid[Index])
		{
			const FVector2D Local = GridMin + FVector2D((Index % NumX) * Step.X, (Index / NumX) * Step.Y);
			VertexIds[Index] = Mesh.AppendVertex(FVector3d(Local.X, Local.Y, Heights[Index]));
			UVIds[Index] = UVs->AppendElement(FVector2f(Local.X / 100.f, Local.Y / 100.f));
		}
	}
	for (int32 Y = 0; Y + 1 < NumY; ++Y)
	{
		for (int32 X = 0; X + 1 < NumX; ++X)
		{
			const int32 A = Y * NumX + X, B = A + 1, C = A + NumX, D = C + 1;
			if (!Solid[A] || !Solid[B] || !Solid[C] || !Solid[D])
			{
				continue;
			}
			// The same winding as the engine's rectangle generator: facing up.
			const int32 T0 = Mesh.AppendTriangle(VertexIds[A], VertexIds[D], VertexIds[B]);
			const int32 T1 = Mesh.AppendTriangle(VertexIds[A], VertexIds[C], VertexIds[D]);
			if (T0 >= 0)
			{
				UVs->SetTriangle(T0, FIndex3i(UVIds[A], UVIds[D], UVIds[B]));
			}
			if (T1 >= 0)
			{
				UVs->SetTriangle(T1, FIndex3i(UVIds[A], UVIds[C], UVIds[D]));
			}
		}
	}
	FMeshNormals::InitializeOverlayToPerVertexNormals(Mesh.Attributes()->PrimaryNormals(), false);
	Deformed->SetMesh(MoveTemp(Mesh));
	UMaterialInterface* Material = IsPatch() ? PatchMaterial.Get() : Ground->GetMaterial(0);
	if (Material)
	{
		Deformed->SetMaterial(0, Material);
	}
	Deformed->SetComplexAsSimpleCollisionEnabled(true, true);
	Deformed->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Deformed->SetVisibility(true);
	if (!IsPatch())
	{
		// The copy takes over: the original stops drawing and blocking.
		Ground->SetVisibility(false);
		Ground->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	bDeformable = true;
}

void AHitmenTerrainTile::ApplyCrater(const FHitmenCrater& Crater)
{
	if (!bAllowCraters)
	{
		return;
	}
	if (!bDeformable)
	{
		BuildGrid();
		BuildDeformedMesh();
	}
	if (!bDeformable)
	{
		return;
	}
	const FTransform& ToWorld = Deformed->GetComponentTransform();
	const float RimRadius = Crater.Radius * 1.35f;
	bool bChanged = false;
	Deformed->EditMesh([&](FDynamicMesh3& Mesh)
	{
		for (int32 Index = 0; Index < VertexIds.Num(); ++Index)
		{
			const int32 Vertex = VertexIds[Index];
			if (Vertex == INDEX_NONE)
			{
				continue;
			}
			const FVector World = ToWorld.TransformPosition(FVector(Mesh.GetVertex(Vertex)));
			const float Distance = FVector::Dist2D(World, Crater.Center);
			if (Distance >= RimRadius)
			{
				continue;
			}
			// A bowl (deepest in the middle), then a low rim of thrown earth.
			float Offset = 0.f;
			if (Distance < Crater.Radius)
			{
				const float T = Distance / Crater.Radius;
				Offset = -Crater.Depth * (1.f - T * T);
			}
			else
			{
				const float T = (Distance - Crater.Radius) / (RimRadius - Crater.Radius);
				Offset = Crater.Depth * CraterRimShare * FMath::Sin(T * PI);
			}
			const float TargetZ = World.Z + Offset;
			const FVector LocalPoint = ToWorld.InverseTransformPosition(FVector(World.X, World.Y, TargetZ));
			Mesh.SetVertex(Vertex, FVector3d(LocalPoint));
			Heights[Index] = LocalPoint.Z;
			bChanged = true;
		}
		if (bChanged)
		{
			FMeshNormals::QuickRecomputeOverlayNormals(Mesh);
		}
	}, EDynamicMeshComponentRenderUpdateMode::FullUpdate);
	if (!bChanged)
	{
		return;
	}
	Deformed->UpdateCollision(false);
	if (UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
	{
		Nav->UpdateComponentInNavOctree(*Deformed);
	}
	if (GetNetMode() != NM_DedicatedServer)
	{
		Juice_OnCrater(Crater.Center, Crater.Radius);
	}
}
