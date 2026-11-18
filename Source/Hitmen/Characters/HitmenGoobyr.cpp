// Hitmen — Goobyr: the Goobyr gun's critter

#include "Characters/HitmenGoobyr.h"
#include "Characters/HitmenCharacterBase.h"
#include "Core/HitmenTeamLibrary.h"
#include "Core/HitmenText.h"
#include "Data/HitmenSoundSet.h"
#include "AIController.h"
#include "Navigation/PathFollowingComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "NiagaraFunctionLibrary.h"
#include "UObject/ConstructorHelpers.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "TimerManager.h"

namespace
{
	UStaticMeshComponent* MakePart(AHitmenGoobyr* Owner, USceneComponent* Parent, const TCHAR* Name, UStaticMesh* Mesh, const FVector& Location, const FVector& Scale)
	{
		UStaticMeshComponent* Part = Owner->CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(Parent);
		Part->SetStaticMesh(Mesh);
		Part->SetRelativeLocation(Location);
		Part->SetRelativeScale3D(Scale);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		return Part;
	}

	/** Where a body is bitten / leapt at: its chest. */
	FVector ChestOf(const AActor* Target)
	{
		if (const ACharacter* Character = Cast<ACharacter>(Target))
		{
			if (const UCapsuleComponent* Capsule = Character->GetCapsuleComponent())
			{
				return Character->GetActorLocation() + FVector(0.f, 0.f, Capsule->GetScaledCapsuleHalfHeight() * 0.35f);
			}
		}
		return Target->GetActorLocation();
	}

	FVector FeetOf(const AActor* Target)
	{
		if (const ACharacter* Character = Cast<ACharacter>(Target))
		{
			if (const UCapsuleComponent* Capsule = Character->GetCapsuleComponent())
			{
				return Character->GetActorLocation() - FVector(0.f, 0.f, Capsule->GetScaledCapsuleHalfHeight());
			}
		}
		return Target->GetActorLocation();
	}
}

AHitmenGoobyr::AHitmenGoobyr(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// Everything runs on timers: no Tick.
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetReplicateMovement(true);
	AIControllerClass = AAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::Spawned;

	GetCapsuleComponent()->InitCapsuleSize(12.f, 12.f);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->MaxWalkSpeed = RunSpeed;
	Movement->bOrientRotationToMovement = true;
	Movement->RotationRate = FRotator(0.f, 900.f, 0.f);
	Movement->bUseControllerDesiredRotation = false;
	Movement->GetNavAgentPropertiesRef().bCanJump = true;
	Movement->AirControl = 0.2f;
	bUseControllerRotationYaw = false;
	GetMesh()->SetVisibility(false);

	// A round brown body, a head, two pink ears and a little tail: basic shapes, swappable in the Blueprint.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	UStaticMesh* Ball = Sphere.Succeeded() ? Sphere.Object : nullptr;
	USceneComponent* RootPart = GetCapsuleComponent();
	Body = MakePart(this, RootPart, TEXT("Body"), Ball, FVector(0.f, 0.f, -2.f), FVector(0.3f, 0.22f, 0.2f));
	Head = MakePart(this, RootPart, TEXT("Head"), Ball, FVector(13.f, 0.f, 3.f), FVector(0.15f, 0.15f, 0.14f));
	EarLeft = MakePart(this, RootPart, TEXT("EarLeft"), Ball, FVector(13.f, -5.f, 10.f), FVector(0.05f, 0.03f, 0.06f));
	EarRight = MakePart(this, RootPart, TEXT("EarRight"), Ball, FVector(13.f, 5.f, 10.f), FVector(0.05f, 0.03f, 0.06f));
	Tail = MakePart(this, RootPart, TEXT("Tail"), Cylinder.Succeeded() ? Cylinder.Object : nullptr, FVector(-15.f, 0.f, 0.f), FVector(0.02f, 0.02f, 0.06f));
	Tail->SetRelativeRotation(FRotator(-70.f, 0.f, 0.f));
}

void AHitmenGoobyr::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AHitmenGoobyr, Master);
	DOREPLIFETIME(AHitmenGoobyr, State);
	DOREPLIFETIME(AHitmenGoobyr, Cling);
}

void AHitmenGoobyr::BeginPlay()
{
	Super::BeginPlay();
	GetCharacterMovement()->MaxWalkSpeed = RunSpeed;
	// Fur and belly colours on the basic shapes (BasicShapeMaterial's "Color").
	auto Paint = [](UStaticMeshComponent* Part, const FLinearColor& Color)
	{
		if (Part)
		{
			if (UMaterialInstanceDynamic* Material = Part->CreateDynamicMaterialInstance(0))
			{
				Material->SetVectorParameterValue(TEXT("Color"), Color);
			}
		}
	};
	Paint(Body, FurColor);
	Paint(Head, BellyColor);
	Paint(EarLeft, FLinearColor(1.f, 0.6f, 0.65f));
	Paint(EarRight, FLinearColor(1.f, 0.6f, 0.65f));
	Paint(Tail, FurColor);

	FTimerManager& Timers = GetWorldTimerManager();
	if (HasAuthority())
	{
		SetLifeSpan(0.f);
		FTimerHandle LifeTimer;
		Timers.SetTimer(LifeTimer, this, &AHitmenGoobyr::Vanish, Lifetime, false);
		Timers.SetTimer(ThinkTimer, this, &AHitmenGoobyr::Think, ThinkInterval, true, FMath::FRandRange(0.f, ThinkInterval));
	}
	if (GetNetMode() != NM_DedicatedServer)
	{
		ScheduleSqueak();
	}
	// A machine joining late gets the current state straight away.
	if (State == EHitmenGoobyrState::Flying)
	{
		Juice_OnLaunched();
	}
	else if (!HasAuthority())
	{
		ApplyState(EHitmenGoobyrState::Flying);
		ApplyCling();
	}
}

void AHitmenGoobyr::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearAllTimersForObject(this);
	Super::EndPlay(EndPlayReason);
}

void AHitmenGoobyr::Launch(AActor* InMaster, const FVector& Velocity)
{
	Master = InMaster;
	// Never stopped by the shooter it leaves.
	if (InMaster)
	{
		GetCapsuleComponent()->IgnoreActorWhenMoving(InMaster, true);
		TWeakObjectPtr<AActor> WeakMaster(InMaster);
		FTimerHandle Handle;
		GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this, WeakMaster]()
		{
			if (WeakMaster.IsValid())
			{
				GetCapsuleComponent()->IgnoreActorWhenMoving(WeakMaster.Get(), false);
			}
		}), 0.5f, false);
	}
	LaunchCharacter(Velocity, true, true);
}

int32 AHitmenGoobyr::GetHitmenTeamId_Implementation() const
{
	return Master ? UHitmenTeamLibrary::GetTeamId(Master) : HitmenTeams::Neutral;
}

AHitmenGoobyr* AHitmenGoobyr::FindClingingTo(const AActor* Victim)
{
	if (!Victim)
	{
		return nullptr;
	}
	TArray<AActor*> Attached;
	Victim->GetAttachedActors(Attached, true, false);
	for (AActor* Actor : Attached)
	{
		AHitmenGoobyr* Goobyr = Cast<AHitmenGoobyr>(Actor);
		if (Goobyr && Goobyr->GetClingTarget() == Victim)
		{
			return Goobyr;
		}
	}
	return nullptr;
}

// ---------------------------------------------------------------------------------------------
// State (server decides, every machine shows)
// ---------------------------------------------------------------------------------------------

void AHitmenGoobyr::SetState(EHitmenGoobyrState NewState)
{
	if (!HasAuthority() || State == NewState)
	{
		return;
	}
	const EHitmenGoobyrState OldState = State;
	State = NewState;
	ApplyState(OldState);
	ForceNetUpdate();
}

void AHitmenGoobyr::OnRep_State(EHitmenGoobyrState OldState)
{
	ApplyState(OldState);
}

void AHitmenGoobyr::ApplyState(EHitmenGoobyrState OldState)
{
	switch (State)
	{
	case EHitmenGoobyrState::Seeking:
		if (OldState == EHitmenGoobyrState::Flying)
		{
			Juice_OnLanded();
		}
		break;
	case EHitmenGoobyrState::Leaping:
		Juice_OnLeap();
		break;
	case EHitmenGoobyrState::Clinging:
		Juice_OnLatched(Cling.Target);
		break;
	case EHitmenGoobyrState::Stunned:
		if (OldState == EHitmenGoobyrState::Clinging)
		{
			Juice_OnShakenOff();
		}
		break;
	case EHitmenGoobyrState::Vanishing:
		// The only particle it ever makes: the puff as it goes.
		PlayPuff(GetActorLocation());
		Juice_OnVanished(GetActorLocation());
		GetWorldTimerManager().ClearTimer(SqueakTimer);
		SetActorHiddenInGame(true);
		SetActorEnableCollision(false);
		GetCharacterMovement()->DisableMovement();
		break;
	default:
		break;
	}
}

void AHitmenGoobyr::OnRep_Cling()
{
	ApplyCling();
}

void AHitmenGoobyr::ApplyCling()
{
	const ACharacter* Victim = Cast<ACharacter>(Cling.Target);
	USkeletalMeshComponent* VictimMesh = Victim ? Victim->GetMesh() : nullptr;
	if (VictimMesh)
	{
		GetCharacterMovement()->DisableMovement();
		SetCollisionForCling(true);
		AttachToComponent(VictimMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, Cling.Bone);
		GetRootComponent()->SetRelativeLocationAndRotation(Cling.RelativeLocation, Cling.RelativeRotation);
		return;
	}
	if (GetAttachParentActor())
	{
		DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
		// Upright again whatever bone it hung on.
		SetActorRotation(FRotator(0.f, GetActorRotation().Yaw, 0.f));
	}
	SetCollisionForCling(false);
	if (State != EHitmenGoobyrState::Vanishing)
	{
		GetCharacterMovement()->SetMovementMode(MOVE_Falling);
	}
}

void AHitmenGoobyr::SetCollisionForCling(bool bClinging)
{
	UCapsuleComponent* Capsule = GetCapsuleComponent();
	static const ECollisionChannel Moving[] = { ECC_WorldStatic, ECC_WorldDynamic, ECC_Pawn, ECC_PhysicsBody, ECC_Visibility };
	// Hanging on a body it must not push it, block its moves or hide it from sight; shots still hit it.
	for (const ECollisionChannel Channel : Moving)
	{
		Capsule->SetCollisionResponseToChannel(Channel, bClinging ? ECR_Ignore : (Channel == ECC_Visibility ? ECR_Ignore : ECR_Block));
	}
}

// ---------------------------------------------------------------------------------------------
// Server brain
// ---------------------------------------------------------------------------------------------

bool AHitmenGoobyr::IsValidPrey(const AActor* Candidate) const
{
	const AHitmenCharacterBase* Character = Cast<AHitmenCharacterBase>(Candidate);
	if (!Character || Character == Master || Character->IsDead())
	{
		return false;
	}
	const int32 MasterTeam = Master ? UHitmenTeamLibrary::GetTeamId(Master) : HitmenTeams::Neutral;
	return UHitmenTeamLibrary::AreTeamIdsHostile(MasterTeam, UHitmenTeamLibrary::GetTeamId(Character));
}

AActor* AHitmenGoobyr::FindPrey() const
{
	// The nearest living enemy of whoever fired it, within SeekRadius.
	AActor* Best = nullptr;
	float BestDistance = SeekRadius * SeekRadius;
	for (TActorIterator<AHitmenCharacterBase> It(GetWorld()); It; ++It)
	{
		if (!IsValidPrey(*It))
		{
			continue;
		}
		const float Distance = FVector::DistSquared(GetActorLocation(), It->GetActorLocation());
		if (Distance < BestDistance)
		{
			BestDistance = Distance;
			Best = *It;
		}
	}
	return Best;
}

void AHitmenGoobyr::Think()
{
	AAIController* Brain = Cast<AAIController>(GetController());
	const float Now = GetWorld()->GetTimeSeconds();
	switch (State)
	{
	case EHitmenGoobyrState::Clinging:
	{
		AActor* Victim = Cling.Target;
		if (!IsValidPrey(Victim))
		{
			// Its prey died (or left): it drops and looks for another.
			Detach();
			SetState(EHitmenGoobyrState::Seeking);
			return;
		}
		if (Now >= NextBite)
		{
			NextBite = Now + BiteInterval;
			Bite(Victim);
		}
		return;
	}
	case EHitmenGoobyrState::Seeking:
		break;
	default:
		// Flying, leaping, dazed or gone: nothing to decide.
		return;
	}

	AActor* Target = Prey.Get();
	if (!IsValidPrey(Target))
	{
		Target = FindPrey();
		Prey = Target;
	}
	if (!Target)
	{
		if (Brain)
		{
			Brain->StopMovement();
		}
		return;
	}
	if (!GetCharacterMovement()->IsMovingOnGround())
	{
		return;
	}
	// Close and in clear view: it jumps on.
	const FVector Chest = ChestOf(Target);
	if (FVector::Dist(GetActorLocation(), Chest) <= LeapRange)
	{
		FCollisionQueryParams Params(SCENE_QUERY_STAT(HitmenGoobyrLeap), false, this);
		Params.AddIgnoredActor(Target);
		if (!GetWorld()->LineTraceTestByChannel(GetActorLocation(), Chest, ECC_Visibility, Params) && LeapAt(Target))
		{
			return;
		}
	}
	if (!Brain)
	{
		return;
	}
	const EPathFollowingRequestResult::Type Request = Brain->MoveToActor(Target, LeapRange * 0.5f, true, true, true);
	const UPathFollowingComponent* Path = Brain->GetPathFollowingComponent();
	const bool bNoWay = Request == EPathFollowingRequestResult::Failed || (Path && Path->HasPartialPath());
	const bool bStuck = GetVelocity().Size2D() < 20.f;
	// Climbing: its prey is up a ledge it cannot walk to, so it hops.
	if ((bNoWay || bStuck) && FeetOf(Target).Z - GetActorLocation().Z > HopMinHeight
		&& FVector::Dist2D(GetActorLocation(), Target->GetActorLocation()) <= HopRange && Now >= NextHop)
	{
		HopToward(Target);
	}
}

bool AHitmenGoobyr::LeapAt(AActor* Target)
{
	FVector Velocity;
	if (!UGameplayStatics::SuggestProjectileVelocity_CustomArc(this, Velocity, GetActorLocation(), ChestOf(Target), 0.f, LeapArc))
	{
		return false;
	}
	if (AAIController* Brain = Cast<AAIController>(GetController()))
	{
		Brain->StopMovement();
	}
	Prey = Target;
	LaunchCharacter(Velocity, true, true);
	SetState(EHitmenGoobyrState::Leaping);
	FTimerManager& Timers = GetWorldTimerManager();
	Timers.SetTimer(LeapTimer, this, &AHitmenGoobyr::CheckLeap, 0.05f, true);
	Timers.SetTimer(StateTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		if (State == EHitmenGoobyrState::Leaping)
		{
			GetWorldTimerManager().ClearTimer(LeapTimer);
			SetState(EHitmenGoobyrState::Seeking);
		}
	}), LeapTimeout, false);
	return true;
}

void AHitmenGoobyr::CheckLeap()
{
	AActor* Target = Prey.Get();
	if (State != EHitmenGoobyrState::Leaping || !IsValidPrey(Target))
	{
		GetWorldTimerManager().ClearTimer(LeapTimer);
		return;
	}
	if (FVector::Dist(GetActorLocation(), ChestOf(Target)) < 70.f)
	{
		Latch(Target);
	}
}

bool AHitmenGoobyr::HopToward(const AActor* Target)
{
	// Onto the ledge its prey stands on: a little short of the prey, at its feet.
	const FVector Feet = FeetOf(Target);
	const FVector Toward = (GetActorLocation() - Feet).GetSafeNormal2D();
	const FVector Landing = Feet + Toward * 60.f + FVector(0.f, 0.f, 20.f);
	FVector Velocity;
	if (!UGameplayStatics::SuggestProjectileVelocity_CustomArc(this, Velocity, GetActorLocation(), Landing, 0.f, HopArc))
	{
		return false;
	}
	NextHop = GetWorld()->GetTimeSeconds() + HopCooldown;
	if (AAIController* Brain = Cast<AAIController>(GetController()))
	{
		Brain->StopMovement();
	}
	LaunchCharacter(Velocity, true, true);
	return true;
}

void AHitmenGoobyr::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	// Fired or a missed leap: it runs again (a shaken-off one stays dazed until its timer ends).
	if (HasAuthority() && (State == EHitmenGoobyrState::Flying || State == EHitmenGoobyrState::Leaping))
	{
		GetWorldTimerManager().ClearTimer(LeapTimer);
		SetState(EHitmenGoobyrState::Seeking);
	}
}

void AHitmenGoobyr::NotifyHit(UPrimitiveComponent* MyComp, AActor* Other, UPrimitiveComponent* OtherComp, bool bSelfMoved,
	FVector HitLocation, FVector HitNormal, FVector NormalImpulse, const FHitResult& Hit)
{
	Super::NotifyHit(MyComp, Other, OtherComp, bSelfMoved, HitLocation, HitNormal, NormalImpulse, Hit);
	// Fired straight at someone, or its leap lands: it hangs on.
	if (HasAuthority() && (State == EHitmenGoobyrState::Flying || State == EHitmenGoobyrState::Leaping) && IsValidPrey(Other))
	{
		Latch(Other);
	}
}

void AHitmenGoobyr::Latch(AActor* Target)
{
	const ACharacter* Victim = Cast<ACharacter>(Target);
	USkeletalMeshComponent* VictimMesh = Victim ? Victim->GetMesh() : nullptr;
	if (!VictimMesh || State == EHitmenGoobyrState::Clinging || State == EHitmenGoobyrState::Vanishing)
	{
		return;
	}
	// The nearest bone it can hang on, on the skin facing it.
	FName Bone = NAME_None;
	float BestDistance = TNumericLimits<float>::Max();
	for (const FName& Candidate : ClingBones)
	{
		if (VictimMesh->GetBoneIndex(Candidate) == INDEX_NONE)
		{
			continue;
		}
		const float Distance = FVector::DistSquared(VictimMesh->GetSocketLocation(Candidate), GetActorLocation());
		if (Distance < BestDistance)
		{
			BestDistance = Distance;
			Bone = Candidate;
		}
	}
	const FTransform BoneTransform = VictimMesh->GetSocketTransform(Bone);
	FVector Out = GetActorLocation() - BoneTransform.GetLocation();
	if (!Out.Normalize())
	{
		Out = -Target->GetActorForwardVector();
	}
	const FVector Spot = BoneTransform.GetLocation() + Out * ClingSurfaceOffset;
	const FTransform World(FRotationMatrix::MakeFromXZ(-Out, FVector::UpVector).Rotator(), Spot);
	const FTransform Relative = World.GetRelativeTransform(BoneTransform);

	GetWorldTimerManager().ClearTimer(LeapTimer);
	GetWorldTimerManager().ClearTimer(StateTimer);
	if (AAIController* Brain = Cast<AAIController>(GetController()))
	{
		Brain->StopMovement();
	}
	Prey = Target;
	Cling.Target = Target;
	Cling.Bone = Bone;
	Cling.RelativeLocation = Relative.GetLocation();
	Cling.RelativeRotation = Relative.Rotator();
	// Every machine hangs it on the bone itself (OnRep_Cling): no movement updates while it clings.
	SetReplicateMovement(false);
	ApplyCling();
	NextBite = GetWorld()->GetTimeSeconds() + BiteInterval * 0.5f;
	SetState(EHitmenGoobyrState::Clinging);

	// Guards shake it off after a moment; players tear it off with F.
	const APawn* VictimPawn = Cast<APawn>(Target);
	if (!VictimPawn || !VictimPawn->IsPlayerControlled())
	{
		TWeakObjectPtr<AActor> WeakVictim(Target);
		GetWorldTimerManager().SetTimer(StateTimer, FTimerDelegate::CreateWeakLambda(this, [this, WeakVictim]()
		{
			if (WeakVictim.IsValid())
			{
				ShakeOff(WeakVictim->GetActorLocation());
			}
		}), FMath::FRandRange(NPCShakeOffTime.X, FMath::Max(NPCShakeOffTime.X, NPCShakeOffTime.Y)), false);
	}
}

void AHitmenGoobyr::Detach()
{
	if (!HasAuthority())
	{
		return;
	}
	GetWorldTimerManager().ClearTimer(StateTimer);
	Cling = FHitmenGoobyrCling();
	ApplyCling();
	SetReplicateMovement(true);
	ForceNetUpdate();
}

void AHitmenGoobyr::ShakeOff(const FVector& AwayFrom)
{
	if (!HasAuthority() || State != EHitmenGoobyrState::Clinging)
	{
		return;
	}
	Detach();
	FVector Away = GetActorLocation() - AwayFrom;
	Away.Z = 0.f;
	if (!Away.Normalize())
	{
		Away = FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f).Vector();
	}
	LaunchCharacter(Away * ShakeOffSpeed + FVector(0.f, 0.f, ShakeOffSpeed * 0.6f), true, true);
	SetState(EHitmenGoobyrState::Stunned);
	GetWorldTimerManager().SetTimer(StateTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		if (State == EHitmenGoobyrState::Stunned)
		{
			SetState(EHitmenGoobyrState::Seeking);
		}
	}), StunTime, false);
}

void AHitmenGoobyr::Bite(AActor* Target)
{
	// No instigator: the bitten guard is alarmed where it stands, it never learns who fired the Goobyr.
	FHitResult Hit;
	Hit.ImpactPoint = GetActorLocation();
	Hit.Location = Hit.ImpactPoint;
	UGameplayStatics::ApplyPointDamage(Target, BiteDamage, (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal(), Hit, nullptr, this, UDamageType::StaticClass());
	Multicast_Bite(Hit.ImpactPoint);
}

void AHitmenGoobyr::Multicast_Bite_Implementation(FVector_NetQuantize Location)
{
	UHitmenSoundLibrary::PlayHitmenSoundAt(this, EHitmenSound::GoobyrBite, Location);
	// A little hop with each bite.
	if (Body)
	{
		Body->AddRelativeLocation(FVector(0.f, 0.f, 4.f));
		TWeakObjectPtr<UStaticMeshComponent> WeakBody(Body);
		FTimerHandle Handle;
		GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [WeakBody]()
		{
			if (WeakBody.IsValid())
			{
				WeakBody->AddRelativeLocation(FVector(0.f, 0.f, -4.f));
			}
		}), 0.12f, false);
	}
	Juice_OnBite(Location);
}

float AHitmenGoobyr::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	const float Taken = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
	if (HasAuthority() && DamageAmount > 0.f && State != EHitmenGoobyrState::Vanishing)
	{
		DamageTaken += DamageAmount;
		if (DamageTaken >= Health)
		{
			Vanish();
		}
	}
	return Taken;
}

void AHitmenGoobyr::Vanish()
{
	if (!HasAuthority() || State == EHitmenGoobyrState::Vanishing || IsActorBeingDestroyed())
	{
		return;
	}
	FTimerManager& Timers = GetWorldTimerManager();
	Timers.ClearTimer(ThinkTimer);
	Timers.ClearTimer(LeapTimer);
	Timers.ClearTimer(StateTimer);
	if (AAIController* Brain = Cast<AAIController>(GetController()))
	{
		Brain->StopMovement();
	}
	if (State == EHitmenGoobyrState::Clinging)
	{
		Detach();
	}
	SetState(EHitmenGoobyrState::Vanishing);
	// Kept a moment so every machine gets the state (and its puff) before the actor goes.
	SetLifeSpan(0.5f);
}

void AHitmenGoobyr::PlayPuff(const FVector& Location) const
{
	if (PuffFX && GetNetMode() != NM_DedicatedServer)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), PuffFX, Location, FRotator::ZeroRotator, FVector(PuffScale));
	}
}

void AHitmenGoobyr::ScheduleSqueak()
{
	const float Wait = FMath::FRandRange(SqueakInterval.X, FMath::Max(SqueakInterval.X, SqueakInterval.Y));
	GetWorldTimerManager().SetTimer(SqueakTimer, this, &AHitmenGoobyr::Squeak, FMath::Max(0.1f, Wait), false);
}

void AHitmenGoobyr::Squeak()
{
	if (State == EHitmenGoobyrState::Vanishing)
	{
		return;
	}
	if (USoundBase* Sound = UHitmenSoundLibrary::GetHitmenSound(EHitmenSound::GoobyrSqueak))
	{
		UHitmenSoundLibrary::PlaySoundInSpace(this, Sound, GetActorLocation(), EHitmenSoundSpace::Footstep,
			UHitmenSoundLibrary::GetHitmenSoundVolume(EHitmenSound::GoobyrSqueak), FMath::FRandRange(0.85f, 1.25f));
	}
	ScheduleSqueak();
}

// ---------------------------------------------------------------------------------------------
// F: tear it off
// ---------------------------------------------------------------------------------------------

bool AHitmenGoobyr::CanInteract_Implementation(AActor* Interactor) const
{
	return State == EHitmenGoobyrState::Clinging && Interactor && UHitmenTeamLibrary::AreHostile(this, Interactor);
}

FText AHitmenGoobyr::GetInteractionText_Implementation(AActor* Interactor) const
{
	return HITMEN_TEXT("Hitmen.ShakeOffGoobyr", "Shake off");
}

void AHitmenGoobyr::Interact_Implementation(AActor* Interactor)
{
	ShakeOff(Interactor ? Interactor->GetActorLocation() : GetActorLocation());
}
