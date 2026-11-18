// Hitmen — destructible

#include "World/Destruction/HitmenDestructibleComponent.h"
#include "Core/HitmenGameSettings.h"
#include "Data/HitmenSoundSet.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "NavigationSystem.h"
#include "NiagaraFunctionLibrary.h"
#include "TimerManager.h"

UHitmenDestructibleComponent::UHitmenDestructibleComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UHitmenDestructibleComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UHitmenDestructibleComponent, BrokenPieces);
	DOREPLIFETIME(UHitmenDestructibleComponent, bBrokenWhole);
}

void UHitmenDestructibleComponent::BeginPlay()
{
	Super::BeginPlay();
	if (AActor* Owner = GetOwner())
	{
		TArray<UInstancedStaticMeshComponent*> Instanced;
		Owner->GetComponents(Instanced);
		PieceMeshes.Reset();
		for (UInstancedStaticMeshComponent* Mesh : Instanced)
		{
			PieceMeshes.Add(Mesh);
		}
		if (Owner->HasAuthority() && BulletHealth > 0.f)
		{
			Owner->OnTakeAnyDamage.AddUniqueDynamic(this, &UHitmenDestructibleComponent::HandleOwnerDamaged);
		}
	}
	// A late joiner gets what already broke without the juice.
	ApplyBroken(false);
}

bool UHitmenDestructibleComponent::CanBreak() const
{
	if (!bDestructible || bBrokenWhole)
	{
		return false;
	}
	const UHitmenGameSettings* Settings = UHitmenGameSettings::Get();
	switch (Category)
	{
	case EHitmenDestructibleCategory::Wall: return Settings->bDestroyWalls;
	case EHitmenDestructibleCategory::Cover: return Settings->bDestroyCover;
	case EHitmenDestructibleCategory::Prop: return Settings->bDestroyProps;
	default: return false;
	}
}

bool UHitmenDestructibleComponent::IsPieceBroken(int32 MeshIndex, int32 Instance) const
{
	if (bBrokenWhole)
	{
		return true;
	}
	for (const FHitmenBrokenPiece& Piece : BrokenPieces)
	{
		if (Piece.MeshIndex == MeshIndex && Piece.Instance == Instance)
		{
			return true;
		}
	}
	return false;
}

FBox UHitmenDestructibleComponent::GetPieceBox(int32 MeshIndex, int32 Instance) const
{
	const UInstancedStaticMeshComponent* Mesh = PieceMeshes.IsValidIndex(MeshIndex) ? PieceMeshes[MeshIndex].Get() : nullptr;
	FTransform Transform;
	if (!Mesh || !Mesh->GetStaticMesh() || !Mesh->GetInstanceTransform(Instance, Transform, true))
	{
		return FBox(ForceInit);
	}
	return Mesh->GetStaticMesh()->GetBoundingBox().TransformBy(Transform);
}

void UHitmenDestructibleComponent::ApplyBlast(const FVector& Origin, const FHitmenBlastDestruction& Blast)
{
	AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority() || !CanBreak() || Blast.Radius <= 0.f)
	{
		return;
	}
	auto Strength = [&](const FBox& Box)
	{
		const float Distance = FMath::Sqrt(Box.ComputeSquaredDistanceToPoint(Origin));
		return Blast.Damage * FMath::Clamp(1.f - Distance / Blast.Radius, 0.f, 1.f);
	};
	bool bChanged = false;
	if (PieceMeshes.Num() > 0)
	{
		// Piece by piece: only what the blast reaches strongly enough.
		for (int32 MeshIndex = 0; MeshIndex < PieceMeshes.Num(); ++MeshIndex)
		{
			const UInstancedStaticMeshComponent* Mesh = PieceMeshes[MeshIndex];
			for (int32 Instance = 0; Mesh && Instance < Mesh->GetInstanceCount(); ++Instance)
			{
				if (!IsPieceBroken(MeshIndex, Instance) && Strength(GetPieceBox(MeshIndex, Instance)) >= BreakDamage)
				{
					BrokenPieces.Add({ static_cast<uint8>(MeshIndex), Instance });
					bChanged = true;
				}
			}
		}
	}
	else if (Strength(Owner->GetComponentsBoundingBox(true)) >= BreakDamage)
	{
		bBrokenWhole = true;
		bChanged = true;
	}
	if (bChanged)
	{
		ApplyBroken(true);
		Owner->ForceNetUpdate();
	}
}

void UHitmenDestructibleComponent::BreakAll()
{
	AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority() || bBrokenWhole)
	{
		return;
	}
	bBrokenWhole = true;
	ApplyBroken(true);
	Owner->ForceNetUpdate();
}

void UHitmenDestructibleComponent::HandleOwnerDamaged(AActor* DamagedActor, float Damage, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser)
{
	if (!CanBreak() || Damage <= 0.f)
	{
		return;
	}
	BulletDamageTaken += Damage;
	if (BulletDamageTaken >= BulletHealth)
	{
		BreakAll();
	}
}

void UHitmenDestructibleComponent::OnRep_Broken()
{
	// The first state a late joiner receives is applied quietly; later breaks play their juice.
	ApplyBroken(bReceivedFirstState);
	bReceivedFirstState = true;
}

void UHitmenDestructibleComponent::ApplyBroken(bool bWithJuice)
{
	AActor* Owner = GetOwner();
	if (!Owner || !HasBegunPlay())
	{
		return;
	}
	const bool bCosmetic = bWithJuice && GetNetMode() != NM_DedicatedServer;
	FVector LastLocation = Owner->GetActorLocation();
	bool bAnything = false;
	for (; AppliedPieces < BrokenPieces.Num(); ++AppliedPieces)
	{
		const FHitmenBrokenPiece& Piece = BrokenPieces[AppliedPieces];
		UInstancedStaticMeshComponent* Mesh = PieceMeshes.IsValidIndex(Piece.MeshIndex) ? PieceMeshes[Piece.MeshIndex].Get() : nullptr;
		FTransform Transform;
		if (!Mesh || !Mesh->GetInstanceTransform(Piece.Instance, Transform, true))
		{
			continue;
		}
		const FBox Box = GetPieceBox(Piece.MeshIndex, Piece.Instance);
		if (bCosmetic)
		{
			PlayPieceJuice(Box, Mesh->GetMaterial(0));
		}
		// Gone: shrunk to nothing where it stood (indices stay the same on every machine).
		Transform.SetScale3D(FVector(KINDA_SMALL_NUMBER));
		Mesh->UpdateInstanceTransform(Piece.Instance, Transform, true, true, true);
		LastLocation = Box.GetCenter();
		bAnything = true;
	}
	if (bBrokenWhole && !bAppliedWhole)
	{
		bAppliedWhole = true;
		const FBox Box = Owner->GetComponentsBoundingBox(true);
		TArray<UPrimitiveComponent*> Primitives;
		Owner->GetComponents(Primitives);
		UMaterialInterface* Material = nullptr;
		for (UPrimitiveComponent* Primitive : Primitives)
		{
			if (!Material && Cast<UStaticMeshComponent>(Primitive))
			{
				Material = Primitive->GetMaterial(0);
			}
			Primitive->SetVisibility(false);
			Primitive->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
		if (bCosmetic)
		{
			PlayPieceJuice(Box, Material);
		}
		LastLocation = Box.GetCenter();
		bAnything = true;
	}
	if (!bAnything)
	{
		return;
	}
	// The way through is open (when the navmesh rebuilds at runtime).
	if (UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
	{
		Nav->UpdateActorAndComponentsInNavOctree(*Owner);
	}
	OnBroken.Broadcast(LastLocation);
	if (bWithJuice)
	{
		Juice_OnBroken(LastLocation);
	}
}

void UHitmenDestructibleComponent::PlayPieceJuice(const FBox& Box, UMaterialInterface* Material) const
{
	AActor* Owner = GetOwner();
	const FVector Center = Box.GetCenter();
	const FVector Extent = Box.GetExtent();
	if (BreakFX)
	{
		const float Size = FMath::Clamp(FMath::Max(Extent.X, Extent.Y) / 150.f, 0.4f, 3.f) * BreakFXScale;
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(Owner, BreakFX, Center, Owner->GetActorRotation(), FVector(Size));
	}
	if (BreakSound)
	{
		UHitmenSoundLibrary::PlaySoundInSpace(Owner, BreakSound, Center, EHitmenSoundSpace::Gunshot, 1.f, FMath::FRandRange(0.9f, 1.05f));
	}
	else
	{
		UHitmenSoundLibrary::PlayHitmenSoundAt(Owner, EHitmenSound::WallBreak, Center);
	}
	SpawnDebris(Owner, Box, Material, DebrisCount, DebrisLifetime, DebrisMesh);
}

void UHitmenDestructibleComponent::SpawnDebris(AActor* Owner, const FBox& Box, UMaterialInterface* Material, int32 Count, float Lifetime, UStaticMesh* Mesh)
{
	if (!Owner || Owner->GetNetMode() == NM_DedicatedServer || Count <= 0)
	{
		return;
	}
	UStaticMesh* ChunkMesh = Mesh ? Mesh : LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	USceneComponent* Root = Owner->GetRootComponent();
	if (!ChunkMesh || !Root)
	{
		return;
	}
	const FVector Center = Box.GetCenter();
	const FVector Extent = Box.GetExtent();
	const float ChunkScale = FMath::Clamp(Extent.GetMax() / 300.f, 0.08f, 0.3f);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FVector Spot = Center + FVector(FMath::FRandRange(-Extent.X, Extent.X), FMath::FRandRange(-Extent.Y, Extent.Y), FMath::FRandRange(-Extent.Z, Extent.Z) * 0.8f);
		UStaticMeshComponent* Chunk = NewObject<UStaticMeshComponent>(Owner);
		Chunk->SetStaticMesh(ChunkMesh);
		if (Material)
		{
			Chunk->SetMaterial(0, Material);
		}
		Chunk->SetUsingAbsoluteLocation(true);
		Chunk->SetUsingAbsoluteRotation(true);
		Chunk->SetUsingAbsoluteScale(true);
		Chunk->SetupAttachment(Root);
		Chunk->RegisterComponent();
		Chunk->SetWorldLocationAndRotation(Spot, FRotator(FMath::FRandRange(0.f, 360.f), FMath::FRandRange(0.f, 360.f), 0.f));
		Chunk->SetWorldScale3D(FVector(ChunkScale * FMath::FRandRange(0.6f, 1.3f)));
		Chunk->SetCollisionProfileName(TEXT("PhysicsActor"));
		Chunk->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
		Chunk->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		Chunk->SetCanEverAffectNavigation(false);
		Chunk->SetVisibility(true);
		Chunk->SetSimulatePhysics(true);
		const FVector Out = (Spot - Center).GetSafeNormal() + FVector(0.f, 0.f, 0.6f);
		Chunk->AddImpulse(Out.GetSafeNormal() * FMath::FRandRange(250.f, 650.f), NAME_None, true);
		TWeakObjectPtr<UStaticMeshComponent> WeakChunk(Chunk);
		FTimerHandle Handle;
		Owner->GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(Owner, [WeakChunk]()
		{
			if (WeakChunk.IsValid())
			{
				WeakChunk->DestroyComponent();
			}
		}), FMath::Max(0.5f, Lifetime + FMath::FRandRange(-0.5f, 0.5f)), false);
	}
}
