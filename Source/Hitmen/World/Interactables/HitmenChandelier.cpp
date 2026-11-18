// Hitmen — chandelier: shoot its rope and it falls on whoever stands under it

#include "World/Interactables/HitmenChandelier.h"
#include "Hitmen.h"
#include "Characters/HitmenPlayerCharacter.h"
#include "Weapons/HitmenCombatLibrary.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Engine/DamageEvents.h"
#include "Engine/OverlapResult.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraFunctionLibrary.h"
#include "Net/UnrealNetwork.h"

AHitmenChandelier::AHitmenChandelier()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	// Fixtures are never vaulted, climbed or hung from.
	Tags.AddUnique(HitmenTags::NoTraversal);
	bUsableWithInteract = false;
	DisplayName = HITMEN_TEXT("Hitmen.Chandelier", "Chandelier");

	Hanger = CreateDefaultSubobject<USceneComponent>(TEXT("Hanger"));
	Hanger->SetupAttachment(Root);
	Mesh->SetupAttachment(Hanger);
	Mesh->SetCollisionProfileName(TEXT("BlockAll"));
	Mesh->SetCanEverAffectNavigation(false);

	Rope = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Rope"));
	Rope->SetupAttachment(Root);
	Rope->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Rope->SetCastShadow(false);
	Rope->SetCanEverAffectNavigation(false);

	// Only bullets and projectiles meet the rope: it never blocks a pawn, a camera or a guard's sight.
	RopeHitbox = CreateDefaultSubobject<UCapsuleComponent>(TEXT("RopeHitbox"));
	RopeHitbox->SetupAttachment(Root);
	RopeHitbox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	RopeHitbox->SetCollisionObjectType(ECC_WorldDynamic);
	RopeHitbox->SetCollisionResponseToAllChannels(ECR_Ignore);
	RopeHitbox->SetCollisionResponseToChannel(HITMEN_TRACE_WEAPON, ECR_Block);
	RopeHitbox->SetCollisionResponseToChannel(HITMEN_OBJECT_PROJECTILE, ECR_Block);
	RopeHitbox->SetCanEverAffectNavigation(false);

	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(Hanger);
	Light->SetRelativeLocation(FVector(0.f, 0.f, -30.f));
	Light->SetIntensityUnits(ELightUnits::Lumens);
	Light->SetIntensity(1500.f);
	Light->SetAttenuationRadius(900.f);
	Light->SetLightColor(FLinearColor(1.f, 0.8f, 0.55f));
	Light->SetCastShadows(false);

	LayOut();
}

void AHitmenChandelier::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AHitmenChandelier, bCut);
	DOREPLIFETIME(AHitmenChandelier, CutTime);
	DOREPLIFETIME(AHitmenChandelier, FallDistance);
}

void AHitmenChandelier::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	LayOut();
}

void AHitmenChandelier::BeginPlay()
{
	Super::BeginPlay();
	LayOut();
	if (bCut)
	{
		BeginFall();
	}
}

void AHitmenChandelier::LayOut()
{
	if (bCut)
	{
		return;
	}
	Hanger->SetRelativeLocation(FVector(0.f, 0.f, -RopeLength));
	Hanger->SetRelativeRotation(FRotator::ZeroRotator);
	// The rope mesh is 100 cm tall, centred on its pivot: stretched from the hook to the chandelier.
	const FVector RopeScale = Rope->GetRelativeScale3D();
	Rope->SetRelativeScale3D(FVector(RopeScale.X, RopeScale.Y, RopeLength / 100.f));
	Rope->SetRelativeLocation(FVector(0.f, 0.f, -RopeLength * 0.5f));
	Rope->SetVisibility(true);
	RopeHitbox->SetCapsuleSize(RopeHitRadius, FMath::Max(RopeHitRadius, RopeLength * 0.5f));
	RopeHitbox->SetRelativeLocation(FVector(0.f, 0.f, -RopeLength * 0.5f));
}

float AHitmenChandelier::GetServerTime() const
{
	const UWorld* World = GetWorld();
	const AGameStateBase* GS = World ? World->GetGameState() : nullptr;
	return GS ? GS->GetServerWorldTimeSeconds() : (World ? World->GetTimeSeconds() : 0.f);
}

float AHitmenChandelier::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
	if (!HasAuthority() || bCut || !DamageEvent.IsOfType(FPointDamageEvent::ClassID))
	{
		return 0.f;
	}
	// Only a hit on the rope counts: bullets stop in the chandelier itself.
	if (static_cast<const FPointDamageEvent&>(DamageEvent).HitInfo.GetComponent() != RopeHitbox)
	{
		return 0.f;
	}
	RopeDamage += DamageAmount;
	if (RopeDamage >= RopeHealth)
	{
		CutRope(EventInstigator);
	}
	return DamageAmount;
}

void AHitmenChandelier::ReceiveExplosion_Implementation(const FVector& Origin, float Radius, AActor* InstigatorActor)
{
	if (!HasAuthority() || bCut || !bCutByExplosions)
	{
		return;
	}
	const FVector Top = GetActorLocation();
	const FVector Bottom = Hanger->GetComponentLocation();
	if (FMath::PointDistToSegment(Origin, Top, Bottom) <= Radius)
	{
		CutRope(InstigatorActor ? InstigatorActor->GetInstigatorController() : nullptr);
	}
}

void AHitmenChandelier::CutRope(AController* InstigatorController)
{
	if (!HasAuthority() || bCut)
	{
		return;
	}
	// Where it lands: the floor under its lowest point.
	const float Bottom = Mesh->GetStaticMesh() ? Mesh->Bounds.Origin.Z - Mesh->Bounds.BoxExtent.Z : Hanger->GetComponentLocation().Z;
	const FVector Start(Hanger->GetComponentLocation().X, Hanger->GetComponentLocation().Y, Bottom - 1.f);
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(HitmenChandelierFloor), false, this);
	FHitResult Floor;
	const float FloorZ = GetWorld()->LineTraceSingleByObjectType(Floor, Start, Start - FVector(0.f, 0.f, 5000.f), Objects, Params) ? Floor.ImpactPoint.Z : Bottom - 2000.f;
	FallDistance = FMath::Max(0.f, Bottom - FloorZ);
	CutTime = GetServerTime();
	CutBy = InstigatorController;
	bCut = true;
	UHitmenCombatLibrary::ReportNoise(this, Hanger->GetComponentLocation(), SnapNoiseRadius, this, EHitmenNoiseType::Impact);
	ForceNetUpdate();
	OnRep_Cut();
}

void AHitmenChandelier::OnRep_Cut()
{
	if (bCut && !bLanded)
	{
		BeginFall();
	}
}

void AHitmenChandelier::BeginFall()
{
	RopeHitbox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Rope->SetVisibility(false);
	const float Duration = FMath::Sqrt(2.f * FallDistance / FMath::Max(100.f, FallGravity));
	// Long ago (a late joiner): it already lies on the floor.
	if (GetServerTime() - CutTime > Duration + 1.f)
	{
		bJuiceCut = true;
		Land(false);
		return;
	}
	if (!bJuiceCut)
	{
		bJuiceCut = true;
		if (GetNetMode() != NM_DedicatedServer)
		{
			const FVector Snap = Hanger->GetComponentLocation();
			if (SnapSound)
			{
				UGameplayStatics::PlaySoundAtLocation(this, SnapSound, Snap);
			}
			if (SnapEffect)
			{
				UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, SnapEffect, Snap);
			}
		}
		Juice_OnRopeCut();
	}
	SetActorTickEnabled(true);
}

void AHitmenChandelier::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bCut || bLanded)
	{
		SetActorTickEnabled(false);
		return;
	}
	const float Elapsed = FMath::Max(0.f, GetServerTime() - CutTime);
	const float Drop = FMath::Min(FallDistance, 0.5f * FallGravity * Elapsed * Elapsed);
	Hanger->SetRelativeLocation(FVector(0.f, 0.f, -RopeLength - Drop));
	if (Drop >= FallDistance)
	{
		Land(true);
	}
}

void AHitmenChandelier::Land(bool bWithJuice)
{
	bLanded = true;
	SetActorTickEnabled(false);
	Hanger->SetRelativeLocation(FVector(0.f, 0.f, -RopeLength - FallDistance));
	// It lands a little askew (the same on every machine).
	Hanger->SetRelativeRotation(FRotator(5.f, 0.f, -4.f));
	if (bLightOutOnCrash)
	{
		Light->SetVisibility(false);
	}
	const FVector Impact = Hanger->GetComponentLocation();
	if (HasAuthority())
	{
		Crush();
		UHitmenCombatLibrary::ReportNoise(this, Impact, CrashNoiseRadius, this, EHitmenNoiseType::Impact);
	}
	if (!bWithJuice)
	{
		return;
	}
	if (GetNetMode() != NM_DedicatedServer)
	{
		if (CrashSound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, CrashSound, Impact);
		}
		if (CrashEffect)
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, CrashEffect, Impact, FRotator::ZeroRotator, FVector(CrashEffectScale));
		}
		const float ShakeRadius = FMath::Max(600.f, CrushRadius * 6.f);
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			const APlayerController* PC = It->Get();
			AHitmenPlayerCharacter* Player = PC && PC->IsLocalController() ? Cast<AHitmenPlayerCharacter>(PC->GetPawn()) : nullptr;
			const float Distance = Player ? FVector::Dist(Player->GetActorLocation(), Impact) : BIG_NUMBER;
			if (Player && Distance < ShakeRadius)
			{
				Player->AddCameraShake(CrashShake * (1.f - Distance / ShakeRadius), 0.4f);
			}
		}
	}
	Juice_OnCrashed();
}

void AHitmenChandelier::Crush()
{
	// Everyone standing in a column under where it landed.
	const FVector Base = Hanger->GetComponentLocation();
	const float FloorZ = Mesh->GetStaticMesh() ? Mesh->Bounds.Origin.Z - Mesh->Bounds.BoxExtent.Z : Base.Z;
	const FVector Center(Base.X, Base.Y, FloorZ + CrushHeight * 0.5f);
	TArray<FOverlapResult> Overlaps;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(HitmenChandelierCrush), false, this);
	GetWorld()->OverlapMultiByObjectType(Overlaps, Center, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn),
		FCollisionShape::MakeCapsule(CrushRadius, FMath::Max(CrushRadius, CrushHeight * 0.5f)), Params);
	TSet<AActor*> Crushed;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		APawn* Victim = Cast<APawn>(Overlap.GetActor());
		if (!Victim || Crushed.Contains(Victim))
		{
			continue;
		}
		Crushed.Add(Victim);
		if (const AHitmenCharacterBase* Character = Cast<AHitmenCharacterBase>(Victim); Character && Character->IsDead())
		{
			continue;
		}
		UGameplayStatics::ApplyDamage(Victim, CrushDamage, CutBy, this, UDamageType::StaticClass());
	}
	UE_LOG(LogHitmen, Log, TEXT("%s fell: %d crushed."), *GetName(), Crushed.Num());
}
