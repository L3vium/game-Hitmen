// Hitmen — cover barrier

#include "World/Cover/HitmenCoverBarrier.h"
#include "AI/HitmenCoverSubsystem.h"
#include "Data/HitmenCoverStyle.h"
#include "Hitmen.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	/** Height and depth when no style is set (the cover metric). */
	constexpr float FallbackHeight = 115.f;
	constexpr float FallbackDepth = 40.f;
}

AHitmenCoverBarrier::AHitmenCoverBarrier()
{
	PrimaryActorTick.bCanEverTick = false;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	Pieces = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Pieces"));
	Pieces->SetupAttachment(Root);
	Pieces->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (Cube.Succeeded())
	{
		Pieces->SetStaticMesh(Cube.Object);
	}
	Tags.Add(HitmenTags::Cover);
}

float AHitmenCoverBarrier::GetCoverHeight() const
{
	return Height > 0.f ? Height : (Style ? Style->DefaultHeight : FallbackHeight);
}

float AHitmenCoverBarrier::GetCoverDepth() const
{
	return Depth > 0.f ? Depth : (Style ? Style->DefaultDepth : FallbackDepth);
}

void AHitmenCoverBarrier::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	RebuildPieces();
}

void AHitmenCoverBarrier::RebuildPieces()
{
	if (!Pieces)
	{
		return;
	}
	Pieces->ClearInstances();
	if (Style && Style->Mesh)
	{
		Pieces->SetStaticMesh(Style->Mesh);
	}
	if (Style && Style->Material)
	{
		Pieces->SetMaterial(0, Style->Material);
	}
	const FVector MeshSize = Style ? Style->MeshSize.ComponentMax(FVector(1.f)) : FVector(100.f);
	const float Segment = Style ? Style->SegmentLength : 100.f;
	const float Gap = Style ? Style->PieceGap : 0.f;
	const float YawJitter = Style ? Style->YawJitter : 0.f;
	const float ScaleJitter = Style ? Style->ScaleJitter : 0.f;
	const float CoverHeight = GetCoverHeight();
	const float CoverDepth = GetCoverDepth();
	const int32 Count = FMath::Max(1, FMath::RoundToInt(Length / Segment));
	const float PieceLength = Length / Count;
	FRandomStream Random(Seed);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		// Jitter never lowers a piece: the cover height is what hides a crouched body.
		const float Shrink = 1.f - Random.FRandRange(0.f, ScaleJitter);
		const FVector Size(FMath::Max(1.f, PieceLength - Gap) * Shrink, CoverDepth * Shrink, CoverHeight);
		// Pieces stand on the actor's origin (the floor), centred along X.
		const FVector Location(-Length * 0.5f + PieceLength * (Index + 0.5f), 0.f, Size.Z * 0.5f);
		const FRotator Rotation(0.f, Random.FRandRange(-YawJitter, YawJitter), 0.f);
		Pieces->AddInstance(FTransform(Rotation, Location, Size / MeshSize));
	}
}

void AHitmenCoverBarrier::BeginPlay()
{
	Super::BeginPlay();
	if (!HasAuthority() || !bGivesCoverSlots)
	{
		return;
	}
	if (UHitmenCoverSubsystem* Cover = UHitmenCoverSubsystem::Get(this))
	{
		const float CoverHeight = GetCoverHeight();
		const FVector Center = GetActorTransform().TransformPosition(FVector(0.f, 0.f, CoverHeight * 0.5f));
		const FVector HalfExtent(Length * 0.5f, GetCoverDepth() * 0.5f, CoverHeight * 0.5f);
		TArray<FHitmenCoverSlot> Slots;
		UHitmenCoverSubsystem::MakeSlotsAlongBox(GetWorld(), FTransform(FRotator(0.f, GetActorRotation().Yaw, 0.f), Center), HalfExtent * GetActorScale3D().GetAbs(), this, Slots);
		Cover->Register(this, Slots);
	}
}

void AHitmenCoverBarrier::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UHitmenCoverSubsystem* Cover = UHitmenCoverSubsystem::Get(this))
	{
		Cover->Unregister(this);
	}
	Super::EndPlay(EndPlayReason);
}
