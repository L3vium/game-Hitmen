// Hitmen — tracers and light bursts

#include "Weapons/HitmenCosmeticActors.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	const FName ColorParameter(TEXT("Color"));
	const FName OpacityParameter(TEXT("Opacity"));
}

// ---------------------------------------------------------------------------------------------
// Tracer
// ---------------------------------------------------------------------------------------------

AHitmenTracer::AHitmenTracer()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = false;
	SetCanBeDamaged(false);
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);
	Mesh->SetGenerateOverlapEvents(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (Cylinder.Succeeded())
	{
		Mesh->SetStaticMesh(Cylinder.Object);
	}
}

void AHitmenTracer::SpawnTracer(UWorld* World, const FVector& Start, const FVector& End, UMaterialInterface* Material, const FLinearColor& Color,
	const FHitmenTracerStyle& Style)
{
	if (!World || World->GetNetMode() == NM_DedicatedServer || FVector::DistSquared(Start, End) < 100.f)
	{
		return;
	}
	UHitmenCosmeticPool* Pool = UHitmenCosmeticPool::Get(World);
	if (AHitmenTracer* Tracer = Pool ? Pool->AcquireTracer(Start) : nullptr)
	{
		Tracer->Style = Style;
		Tracer->Prepare(Start, End, Material, false);
		if (Tracer->Instance)
		{
			Tracer->Instance->SetVectorParameterValue(ColorParameter, Color);
			Tracer->Instance->SetScalarParameterValue(OpacityParameter, 1.f);
		}
		Tracer->Tick(0.f);
	}
}

void AHitmenTracer::Prepare(const FVector& InStart, const FVector& InEnd, UMaterialInterface* Material, bool bInSmoke)
{
	Start = InStart;
	End = InEnd;
	bSmoke = bInSmoke;
	Age = 0.f;
	Travelled = 0.f;
	// One material instance per tracer, made again only when the material changes.
	if (Material && (!Instance || Instance->Parent != Material))
	{
		Instance = UMaterialInstanceDynamic::Create(Material, this);
	}
	Mesh->SetMaterial(0, Material ? Instance.Get() : nullptr);
	Mesh->SetTranslucentSortPriority(bSmoke ? -1 : 0);
	SetActorHiddenInGame(false);
	SetActorTickEnabled(true);
}

void AHitmenTracer::SpawnSmokeTrail(UWorld* World, const FVector& Start, const FVector& End, UMaterialInterface* Material, const FHitmenTracerStyle& Style)
{
	if (!World || World->GetNetMode() == NM_DedicatedServer || Style.SmokeLifetime <= 0.f || !Material || FVector::DistSquared(Start, End) < 100.f)
	{
		return;
	}
	UHitmenCosmeticPool* Pool = UHitmenCosmeticPool::Get(World);
	if (AHitmenTracer* Smoke = Pool ? Pool->AcquireTracer(Start) : nullptr)
	{
		// Starts a little out of the barrel, so it never fills the shooter's own view.
		const FVector Direction = (End - Start).GetSafeNormal();
		Smoke->Style = Style;
		Smoke->Prepare(Start + Direction * 60.f, End, Material, true);
		Smoke->Instance->SetScalarParameterValue(OpacityParameter, Style.SmokeOpacity);
		Smoke->Tick(0.f);
	}
}

void AHitmenTracer::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const FVector Direction = (End - Start).GetSafeNormal();
	const float Total = FVector::Dist(Start, End);
	if (bSmoke)
	{
		// Smoke: the whole line, widening and thinning out (ease-out), then gone.
		Age += DeltaSeconds;
		const float Life = FMath::Clamp(1.f - Age / FMath::Max(Style.SmokeLifetime, 0.01f), 0.f, 1.f);
		if (Life <= 0.f)
		{
			UHitmenCosmeticPool::Get(GetWorld())->Release(this);
			return;
		}
		if (Instance)
		{
			Instance->SetScalarParameterValue(OpacityParameter, Style.SmokeOpacity * Life * Life);
		}
		const float Width = Style.SmokeThickness + Style.SmokeGrowth * Age;
		SetActorLocationAndRotation(Start + Direction * Total * 0.5f, FRotationMatrix::MakeFromZ(Direction).Rotator());
		SetActorScale3D(FVector(Width / 100.f, Width / 100.f, FMath::Max(Total, 1.f) / 100.f));
		return;
	}
	if (Style.Speed <= 0.f)
	{
		// Trail: the whole line at once, thinning and fading out.
		Age += DeltaSeconds;
		const float Life = FMath::Clamp(1.f - Age / FMath::Max(Style.FadeTime, 0.01f), 0.f, 1.f);
		if (Life <= 0.f)
		{
			UHitmenCosmeticPool::Get(GetWorld())->Release(this);
			return;
		}
		if (Instance)
		{
			Instance->SetScalarParameterValue(OpacityParameter, Life);
		}
		const float Width = Style.Thickness * (0.4f + 0.6f * Life);
		SetActorLocationAndRotation(Start + Direction * Total * 0.5f, FRotationMatrix::MakeFromZ(Direction).Rotator());
		SetActorScale3D(FVector(Width / 100.f, Width / 100.f, FMath::Max(Total, 1.f) / 100.f));
		return;
	}
	Travelled += Style.Speed * DeltaSeconds;
	const float Head = FMath::Min(Travelled, Total);
	const float Tail = FMath::Clamp(Travelled - Style.Length, 0.f, Total);
	if (Tail >= Total)
	{
		UHitmenCosmeticPool::Get(GetWorld())->Release(this);
		return;
	}
	// The basic cylinder is 100 cm tall along Z: lay it along the shot, from tail to head.
	const float Segment = FMath::Max(Head - Tail, 1.f);
	SetActorLocationAndRotation(Start + Direction * (Tail + Segment * 0.5f), FRotationMatrix::MakeFromZ(Direction).Rotator());
	SetActorScale3D(FVector(Style.Thickness / 100.f, Style.Thickness / 100.f, Segment / 100.f));
}

// ---------------------------------------------------------------------------------------------
// Flash burst
// ---------------------------------------------------------------------------------------------

AHitmenFlashBurst::AHitmenFlashBurst()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = false;
	SetCanBeDamaged(false);
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);
	Mesh->SetGenerateOverlapEvents(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (Sphere.Succeeded())
	{
		Mesh->SetStaticMesh(Sphere.Object);
	}
	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(Mesh);
	Light->SetCastShadows(false);
	Light->SetIntensityUnits(ELightUnits::Candelas);
	Light->SetIntensity(0.f);
}

void AHitmenFlashBurst::SpawnBurst(UWorld* World, const FVector& Location, UMaterialInterface* InMaterial, const FLinearColor& InColor,
	float InStartRadius, float InEndRadius, float InDuration, float InLightIntensity, float InLightRadius)
{
	if (!World || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	UHitmenCosmeticPool* Pool = UHitmenCosmeticPool::Get(World);
	if (AHitmenFlashBurst* Burst = Pool ? Pool->AcquireBurst(Location) : nullptr)
	{
		Burst->Prepare(InMaterial);
		Burst->Color = InColor;
		Burst->StartRadius = InStartRadius;
		Burst->EndRadius = InEndRadius;
		Burst->Duration = FMath::Max(0.02f, InDuration);
		Burst->LightIntensity = InLightIntensity;
		Burst->Light->SetAttenuationRadius(InLightRadius);
		Burst->Light->SetLightColor(InColor);
		Burst->Light->SetVisibility(InLightIntensity > 0.f);
		Burst->Tick(0.f);
	}
}

void AHitmenFlashBurst::Prepare(UMaterialInterface* InMaterial)
{
	Elapsed = 0.f;
	if (InMaterial && (!Material || Material->Parent != InMaterial))
	{
		Material = UMaterialInstanceDynamic::Create(InMaterial, this);
	}
	Mesh->SetMaterial(0, InMaterial ? Material.Get() : nullptr);
	Mesh->SetVisibility(InMaterial != nullptr);
	SetActorHiddenInGame(false);
	SetActorTickEnabled(true);
}

void AHitmenFlashBurst::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Elapsed += DeltaSeconds;
	const float T = FMath::Clamp(Elapsed / Duration, 0.f, 1.f);
	if (T >= 1.f)
	{
		Light->SetIntensity(0.f);
		UHitmenCosmeticPool::Get(GetWorld())->Release(this);
		return;
	}
	// Grows fast, fades out (ease-out size, quadratic fade).
	const float Radius = FMath::Lerp(StartRadius, EndRadius, 1.f - FMath::Square(1.f - T));
	const float Fade = FMath::Square(1.f - T);
	SetActorScale3D(FVector(Radius / 50.f));
	if (Material)
	{
		Material->SetVectorParameterValue(ColorParameter, Color);
		Material->SetScalarParameterValue(OpacityParameter, Fade);
	}
	Light->SetIntensity(LightIntensity * Fade);
}

// ---------------------------------------------------------------------------------------------
// Pool
// ---------------------------------------------------------------------------------------------

UHitmenCosmeticPool* UHitmenCosmeticPool::Get(const UWorld* World)
{
	return World ? World->GetSubsystem<UHitmenCosmeticPool>() : nullptr;
}

namespace
{
	template <typename T>
	T* AcquireFrom(UWorld* World, TArray<TObjectPtr<T>>& Idle, const FVector& Location)
	{
		while (Idle.Num() > 0)
		{
			T* Actor = Idle.Pop(EAllowShrinking::No);
			if (IsValid(Actor))
			{
				Actor->SetActorLocationAndRotation(Location, FRotator::ZeroRotator);
				return Actor;
			}
		}
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Params.ObjectFlags |= RF_Transient;
		return World ? World->SpawnActor<T>(Location, FRotator::ZeroRotator, Params) : nullptr;
	}
}

AHitmenTracer* UHitmenCosmeticPool::AcquireTracer(const FVector& Location)
{
	return AcquireFrom(GetWorld(), IdleTracers, Location);
}

AHitmenFlashBurst* UHitmenCosmeticPool::AcquireBurst(const FVector& Location)
{
	return AcquireFrom(GetWorld(), IdleBursts, Location);
}

void UHitmenCosmeticPool::Release(AActor* Cosmetic)
{
	if (!IsValid(Cosmetic))
	{
		return;
	}
	Cosmetic->SetActorHiddenInGame(true);
	Cosmetic->SetActorTickEnabled(false);
	if (AHitmenTracer* Tracer = Cast<AHitmenTracer>(Cosmetic); Tracer && IdleTracers.Num() < MaxIdle)
	{
		IdleTracers.Add(Tracer);
		return;
	}
	if (AHitmenFlashBurst* Burst = Cast<AHitmenFlashBurst>(Cosmetic); Burst && IdleBursts.Num() < MaxIdle)
	{
		IdleBursts.Add(Burst);
		return;
	}
	Cosmetic->Destroy();
}
