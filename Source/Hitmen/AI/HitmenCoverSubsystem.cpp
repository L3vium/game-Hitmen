// Hitmen — cover slots

#include "AI/HitmenCoverSubsystem.h"
#include "Core/HitmenGameSettings.h"
#include "Hitmen.h"
#include "World/Cover/HitmenCoverBarrier.h"
#include "NavigationSystem.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"

UHitmenCoverSubsystem* UHitmenCoverSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UHitmenCoverSubsystem>() : nullptr;
}

void UHitmenCoverSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (InWorld.GetNetMode() == NM_Client)
	{
		return;
	}
	// Low blocks tagged HitmenCover (LD blocks, PCG cover lines): slots along the long faces of each piece (each static
	// mesh, each instance of an instanced mesh). Barriers register their own.
	for (TActorIterator<AActor> It(&InWorld); It; ++It)
	{
		AActor* Actor = *It;
		if (!Actor || Actor->IsA<AHitmenCoverBarrier>() || !Actor->ActorHasTag(HitmenTags::Cover))
		{
			continue;
		}
		TArray<FHitmenCoverSlot> NewSlots;
		auto AddPiece = [&](const FTransform& PieceTransform, const FBox& MeshBox)
		{
			const FVector Center = PieceTransform.TransformPosition(MeshBox.GetCenter());
			const FVector HalfExtent = MeshBox.GetExtent() * PieceTransform.GetScale3D().GetAbs();
			MakeSlotsAlongBox(&InWorld, FTransform(FRotator(0.f, PieceTransform.Rotator().Yaw, 0.f), Center), HalfExtent, Actor, NewSlots);
		};
		TArray<UStaticMeshComponent*> Meshes;
		Actor->GetComponents(Meshes);
		for (const UStaticMeshComponent* Mesh : Meshes)
		{
			if (!Mesh || !Mesh->GetStaticMesh() || Mesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision)
			{
				continue;
			}
			const FBox MeshBox = Mesh->GetStaticMesh()->GetBoundingBox();
			if (const UInstancedStaticMeshComponent* Instances = Cast<UInstancedStaticMeshComponent>(Mesh))
			{
				for (int32 Index = 0; Index < Instances->GetInstanceCount(); ++Index)
				{
					FTransform Instance;
					Instances->GetInstanceTransform(Index, Instance, true);
					AddPiece(Instance, MeshBox);
				}
			}
			else
			{
				AddPiece(Mesh->GetComponentTransform(), MeshBox);
			}
		}
		Register(Actor, NewSlots);
	}
}

void UHitmenCoverSubsystem::Register(AActor* Source, const TArray<FHitmenCoverSlot>& NewSlots)
{
	Unregister(Source);
	for (FHitmenCoverSlot Slot : NewSlots)
	{
		Slot.Source = Source;
		Slot.Claimant = nullptr;
		Slots.Add(Slot);
	}
}

void UHitmenCoverSubsystem::Unregister(const AActor* Source)
{
	Slots.RemoveAll([Source](const FHitmenCoverSlot& Slot) { return !Slot.Source.IsValid() || Slot.Source.Get() == Source; });
}

void UHitmenCoverSubsystem::GatherSlots(const FVector& Center, float Radius, TArray<int32>& OutIndices) const
{
	const float RadiusSquared = FMath::Square(Radius);
	for (int32 Index = 0; Index < Slots.Num(); ++Index)
	{
		if (Slots[Index].Source.IsValid() && FVector::DistSquared(Slots[Index].Location, Center) <= RadiusSquared)
		{
			OutIndices.Add(Index);
		}
	}
}

bool UHitmenCoverSubsystem::IsClaimedByOther(int32 Index, const AActor* Claimant) const
{
	const AActor* Holder = Slots.IsValidIndex(Index) ? Slots[Index].Claimant.Get() : nullptr;
	return Holder && Holder != Claimant;
}

void UHitmenCoverSubsystem::Claim(int32 Index, AActor* Claimant)
{
	ReleaseAll(Claimant);
	if (Slots.IsValidIndex(Index))
	{
		Slots[Index].Claimant = Claimant;
	}
}

void UHitmenCoverSubsystem::ReleaseAll(const AActor* Claimant)
{
	for (FHitmenCoverSlot& Slot : Slots)
	{
		if (Slot.Claimant.Get() == Claimant)
		{
			Slot.Claimant = nullptr;
		}
	}
}

void UHitmenCoverSubsystem::MakeSlotsAlongBox(const UWorld* World, const FTransform& Box, const FVector& HalfExtent, AActor* Source, TArray<FHitmenCoverSlot>& OutSlots)
{
	const UHitmenGameSettings* Settings = UHitmenGameSettings::Get();
	const float Height = HalfExtent.Z * 2.f;
	if (!World || Height < Settings->MinCoverHeight || Height > Settings->MaxCoverHeight)
	{
		return;
	}
	// Along the longest horizontal side; the slots face out of the two long faces.
	const bool bAlongX = HalfExtent.X >= HalfExtent.Y;
	const FVector Long = Box.GetRotation().RotateVector(bAlongX ? FVector::ForwardVector : FVector::RightVector);
	const FVector Short = Box.GetRotation().RotateVector(bAlongX ? FVector::RightVector : FVector::ForwardVector);
	const float HalfLong = bAlongX ? HalfExtent.X : HalfExtent.Y;
	const float HalfShort = bAlongX ? HalfExtent.Y : HalfExtent.X;
	const float Spacing = FMath::Max(30.f, Settings->CoverSlotSpacing);
	const int32 Count = FMath::Max(1, FMath::FloorToInt(2.f * HalfLong / Spacing));
	const float First = -HalfLong + (2.f * HalfLong - (Count - 1) * Spacing) * 0.5f;
	const FVector Bottom = Box.GetLocation() - FVector(0.f, 0.f, HalfExtent.Z);
	const UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	for (const float Side : { 1.f, -1.f })
	{
		for (int32 Index = 0; Index < Count; ++Index)
		{
			FVector Spot = Bottom + Long * (First + Index * Spacing) + Short * Side * (HalfShort + Settings->CoverSlotStandOff);
			if (Nav)
			{
				FNavLocation OnNav;
				if (!Nav->ProjectPointToNavigation(Spot, OnNav, FVector(40.f, 40.f, 120.f)))
				{
					continue;
				}
				Spot = OnNav.Location;
			}
			// The floor itself (navmesh points float a little above it): cover is tested from heights above the floor.
			FHitResult Floor;
			FCollisionQueryParams FloorParams(SCENE_QUERY_STAT(HitmenCoverFloor), false, Source);
			if (World->LineTraceSingleByChannel(Floor, Spot + FVector(0.f, 0.f, 40.f), Spot - FVector(0.f, 0.f, 120.f), ECC_Visibility, FloorParams))
			{
				Spot.Z = Floor.ImpactPoint.Z;
			}
			FHitmenCoverSlot& Slot = OutSlots.AddDefaulted_GetRef();
			Slot.Location = Spot;
			Slot.Normal = Short * Side;
			Slot.Height = Height;
			Slot.Source = Source;
		}
	}
}
