// Hitmen — player character

#include "Characters/HitmenPlayerCharacter.h"
#include "Components/HitmenCoverComponent.h"
#include "Core/HitmenText.h"
#include "Characters/HitmenAnimNodes.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "Engine/StaticMesh.h"
#include "Data/HitmenSoundSet.h"
#include "Framework/HitmenPlayerState.h"
#include "Framework/HitmenGameState.h"
#include "AI/HitmenAIController.h"
#include "Core/HitmenTypes.h"
#include "Core/HitmenUserSettings.h"
#include "Core/HitmenTeamLibrary.h"
#include "Data/HitmenWeaponData.h"
#include "Data/HitmenAbilityData.h"
#include "Components/HitmenHealthComponent.h"
#include "Components/HitmenFootstepComponent.h"
#include "Components/HitmenCosmeticComponent.h"
#include "Components/HitmenMeleeComponent.h"
#include "Components/HitmenBodyCarryComponent.h"
#include "Components/HitmenSightroomComponent.h"
#include "Components/HitmenEmoteComponent.h"
#include "StatusEffects/HitmenStatusEffectComponent.h"
#include "Inventory/HitmenInventoryComponent.h"
#include "Abilities/HitmenAbilityComponent.h"
#include "Abilities/Move/HitmenMoveAbilities.h"
#include "Interaction/HitmenInteractionComponent.h"
#include "Movement/HitmenCharacterMovementComponent.h"
#include "UI/HitmenUIEventSubsystem.h"
#include "Weapons/HitmenWeaponBase.h"
#include "World/Interactables/HitmenTraversal.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Net/VoiceConfig.h"
#include "Core/HitmenGameSettings.h"
#include "Sound/SoundAttenuation.h"
#include "Net/UnrealNetwork.h"
#include "AIController.h"
#include "Engine/World.h"

AHitmenPlayerCharacter::AHitmenPlayerCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = true;
	bUseControllerRotationYaw = true;
	// Players last much longer than guards (default of the Health component's MaxHealth on the
	// player; BP_PlayerCharacter can still change it).
	static constexpr float DefaultPlayerMaxHealth = 150.f;
	if (UHitmenHealthComponent* PlayerHealth = GetHealth())
	{
		PlayerHealth->SetDefaultMaxHealth(DefaultPlayerMaxHealth);
		// Out of a fight for a while, players heal back (Hitman-like).
		PlayerHealth->SetRegenerates(true);
	}

	// The eye follows the capsule (smoothed stance height), never an animated bone: crouch and
	// slide lower the view even without crouch animations, and nothing shakes it.
	FirstPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));
	FirstPersonCamera->SetupAttachment(GetCapsuleComponent());
	FirstPersonCamera->SetRelativeLocation(FVector(0.f, 0.f, StandingViewHeight));
	FirstPersonCamera->bUsePawnControlRotation = true;

	// Arms only (head and legs hidden), attached to the view; shown with a weapon or while acting.
	FirstPersonMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("FirstPersonMesh"));
	FirstPersonMesh->SetupAttachment(FirstPersonCamera);
	FirstPersonMesh->SetRelativeLocationAndRotation(ArmsHipOffset, FRotator(0.f, ArmsYawOffset, 0.f));
	FirstPersonMesh->SetOnlyOwnerSee(true);
	FirstPersonMesh->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::FirstPerson;
	FirstPersonMesh->SetCollisionProfileName(TEXT("NoCollision"));
	FirstPersonMesh->CastShadow = false;
	FirstPersonMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	FirstPersonMesh->SetVisibility(false, true);
	FirstPersonCamera->bEnableFirstPersonFieldOfView = true;
	FirstPersonCamera->bEnableFirstPersonScale = true;
	FirstPersonCamera->FirstPersonFieldOfView = 70.f;
	FirstPersonCamera->FirstPersonScale = FirstPersonViewScale;

	SpectatorCapture = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("SpectatorCapture"));
	SpectatorCapture->SetupAttachment(FirstPersonCamera);
	SpectatorCapture->bCaptureEveryFrame = false;
	SpectatorCapture->bCaptureOnMovement = false;
	SpectatorCapture->SetAutoActivate(false);

	// The body is invisible to its owner but still casts its shadow for them.
	GetMesh()->SetOwnerNoSee(true);
	GetMesh()->bCastHiddenShadow = true;
	GetMesh()->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::WorldSpaceRepresentation;

	InventoryComponent = CreateDefaultSubobject<UHitmenInventoryComponent>(TEXT("Inventory"));
	AbilityComponent = CreateDefaultSubobject<UHitmenAbilityComponent>(TEXT("Abilities"));
	InteractionComponent = CreateDefaultSubobject<UHitmenInteractionComponent>(TEXT("Interaction"));
	MeleeComponent = CreateDefaultSubobject<UHitmenMeleeComponent>(TEXT("Melee"));
	BodyCarryComponent = CreateDefaultSubobject<UHitmenBodyCarryComponent>(TEXT("BodyCarry"));
	SightroomComponent = CreateDefaultSubobject<UHitmenSightroomComponent>(TEXT("Sightroom"));
	EmoteComponent = CreateDefaultSubobject<UHitmenEmoteComponent>(TEXT("Emote"));
	CoverComponent = CreateDefaultSubobject<UHitmenCoverComponent>(TEXT("Cover"));

	ParachuteCanopy = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ParachuteCanopy"));
	ParachuteCanopy->SetupAttachment(GetCapsuleComponent());
	ParachuteCanopy->SetRelativeLocation(FVector(0.f, 0.f, 330.f));
	ParachuteCanopy->SetRelativeScale3D(FVector(4.2f, 3.2f, 0.7f));
	ParachuteCanopy->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ParachuteCanopy->SetVisibility(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CanopyMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (CanopyMesh.Succeeded())
	{
		ParachuteCanopy->SetStaticMesh(CanopyMesh.Object);
	}

	CharmedControllerClass = AHitmenAIController::StaticClass();
}

void AHitmenPlayerCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AHitmenPlayerCharacter, bIsAiming, COND_SkipOwner);
	DOREPLIFETIME(AHitmenPlayerCharacter, bParachuting);
}

void AHitmenPlayerCharacter::BeginPlay()
{
	Super::BeginPlay();
	CurrentEyeHeight = StandingViewHeight;
	FirstPersonCamera->SetRelativeLocation(FVector(0.f, 0.f, CurrentEyeHeight));
	FirstPersonCamera->FirstPersonScale = FirstPersonViewScale;
	CurrentArmsOffset = ArmsHipOffset;
	for (const FName& Bone : FirstPersonHiddenBones)
	{
		FirstPersonMesh->HideBoneByName(Bone, EPhysBodyOp::PBO_None);
	}
	if (IsLocallyControlled())
	{
		BindLocalSettings();
	}
	EmoteComponent->OnEmoteChanged.AddUniqueDynamic(this, &AHitmenPlayerCharacter::HandleEmoteChanged);
	SetupProximityVoice();
}

void AHitmenPlayerCharacter::NotifyControllerChanged()
{
	Super::NotifyControllerChanged();
	if (IsLocallyControlled())
	{
		BindLocalSettings();
	}
}

void AHitmenPlayerCharacter::BindLocalSettings()
{
	if (UHitmenUserSettings* Settings = UHitmenUserSettings::GetHitmenUserSettings(); Settings && !bLocalSettingsBound)
	{
		Settings->OnHitmenSettingsChanged.AddUniqueDynamic(this, &AHitmenPlayerCharacter::ApplyUserSettings);
		bLocalSettingsBound = true;
	}
	ApplyUserSettings();
}

void AHitmenPlayerCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UHitmenUserSettings* Settings = UHitmenUserSettings::GetHitmenUserSettings())
	{
		Settings->OnHitmenSettingsChanged.RemoveAll(this);
	}
	ReleaseProximityVoice();
	Super::EndPlay(EndPlayReason);
}

void AHitmenPlayerCharacter::GetMontageMeshes(TArray<USkeletalMeshComponent*>& OutMeshes) const
{
	// Body montages (fire, equip, punch, takedown, throw) play on the body only: the first-person arms move
	// procedurally (UpdateFirstPersonArms), so you never see a third-person motion (the body leaning into a punch).
	Super::GetMontageMeshes(OutMeshes);
}

void AHitmenPlayerCharacter::ApplyUserSettings()
{
	const UHitmenUserSettings* Settings = UHitmenUserSettings::GetHitmenUserSettings();
	if (!Settings || !IsLocallyControlled())
	{
		return;
	}
	BaseFOV = Settings->FieldOfView;
	if (!bIsAiming)
	{
		FirstPersonCamera->SetFieldOfView(BaseFOV);
	}
	if (UHitmenCharacterMovementComponent* Movement = GetHitmenMovement())
	{
		Movement->SetClimbRelativeToCamera(!Settings->bLadderForwardAlwaysUp);
	}
	Server_SetClimbRelative(!Settings->bLadderForwardAlwaysUp);
}

void AHitmenPlayerCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	if (const AHitmenPlayerState* PS = GetPlayerState<AHitmenPlayerState>())
	{
		CosmeticComponent->SetCosmetics(PS->GetCosmetics());
	}
}

void AHitmenPlayerCharacter::StartParachute()
{
	if (!HasAuthority())
	{
		return;
	}
	bParachuting = true;
	OnRep_Parachuting();
}

void AHitmenPlayerCharacter::OnRep_Parachuting()
{
	ParachuteCanopy->SetVisibility(bParachuting);
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		// Steering is done in Tick (ParachuteSteerSpeed); plain air control would fight it.
		Movement->AirControl = bParachuting ? 0.f : 0.35f;
		if (bParachuting)
		{
			Movement->SetMovementMode(MOVE_Falling);
		}
	}
	if (bParachuting)
	{
		UHitmenSoundLibrary::PlayHitmenSoundAt(this, EHitmenSound::Parachute, GetActorLocation());
	}
	Juice_OnParachute(bParachuting);
}

bool AHitmenPlayerCharacter::IsIntroProtected() const
{
	return bParachuting || (GetWorld() && GetWorld()->GetTimeSeconds() - ParachuteLandTime < IntroSightGraceTime);
}

void AHitmenPlayerCharacter::Landed(const FHitResult& Hit)
{
	const float FallSpeed = -GetVelocity().Z;
	Super::Landed(Hit);
	if (!bParachuting && FallSpeed >= LandingSoundSpeed)
	{
		// Every landing is heard (soft or hard); a hard one dips the view.
		const bool bHard = FallSpeed >= HardLandingSpeed;
		// The surface you land on (the same query as your steps), plus a body thump.
		if (FootstepComponent)
		{
			FootstepComponent->PlayLanding(FallSpeed, bHard);
		}
		else
		{
			UHitmenSoundLibrary::PlayHitmenSoundAt(this, bHard ? EHitmenSound::LandingHard : EHitmenSound::Landing, GetActorLocation());
		}
		if (IsLocallyControlled())
		{
			// Every landing dips the view a little (more from higher); a hard one also shakes it.
			ViewBounce = FMath::Min(ViewBounce, -LandingViewDip * FMath::Min(FallSpeed / 1000.f, 2.f));
			if (bHard)
			{
				AddCameraShake(FMath::GetMappedRangeValueClamped(FVector2D(HardLandingSpeed, HardLandingSpeed * 2.f), FVector2D(0.8f, 2.f), FallSpeed), 0.3f);
			}
		}
	}
	if (bParachuting)
	{
		ParachuteLandTime = GetWorld()->GetTimeSeconds();
		if (HasAuthority())
		{
			bParachuting = false;
			OnRep_Parachuting();
			PlayAnimSetMontage(EHitmenAnimMontage::ParachuteLand);
		}
		UHitmenSoundLibrary::PlayHitmenSoundAt(this, EHitmenSound::Landing, GetActorLocation());
		if (IsLocallyControlled())
		{
			AddCameraShake(1.2f, 0.35f);
		}
	}
}

void AHitmenPlayerCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (IsLocallyControlled())
	{
		UpdateJetpackFromSpace();
	}
	if (bParachuting)
	{
		// Slow, steady descent steered with the move keys (a little drift when no key is held).
		if (UCharacterMovementComponent* Movement = GetCharacterMovement(); Movement && (HasAuthority() || IsLocallyControlled()))
		{
			const float Time = GetWorld()->GetTimeSeconds();
			Movement->Velocity.Z = FMath::Max(Movement->Velocity.Z, -ParachuteFallSpeed);
			const FVector Steer = Movement->GetCurrentAcceleration().GetSafeNormal2D();
			const FVector Drift(FMath::Sin(Time * 0.7f) * ParachuteDrift, FMath::Cos(Time * 0.5f) * ParachuteDrift, 0.f);
			const FVector Target = Steer.IsNearlyZero() ? Drift : Steer * ParachuteSteerSpeed;
			const FVector Horizontal = FMath::VInterpTo(FVector(Movement->Velocity.X, Movement->Velocity.Y, 0.f), Target, DeltaSeconds, ParachuteSteerResponse);
			Movement->Velocity.X = Horizontal.X;
			Movement->Velocity.Y = Horizontal.Y;
		}
		ParachuteCanopy->SetRelativeRotation(FRotator(FMath::Sin(GetWorld()->GetTimeSeconds() * 1.3f) * 6.f, 0.f, FMath::Cos(GetWorld()->GetTimeSeconds()) * 5.f));
	}
	if (bDeathCameraActive)
	{
		UpdateDeathCamera(DeltaSeconds);
		return;
	}
	if (!IsLocallyControlled())
	{
		return;
	}
	if ((bEmoteView || EmoteViewAlpha > 0.f) && UpdateEmoteCamera(DeltaSeconds))
	{
		return;
	}
	if ((bOutsideView || OutsideViewAlpha > 0.f) && UpdateOutsideCamera(DeltaSeconds))
	{
		return;
	}
	if (FootstepComponent)
	{
		// Your own steps fall on the head bob (UpdateHeadBob); everyone else's come from their animation.
		FootstepComponent->SetExternalStepTiming(true);
	}
	AimHeldTime = bIsAiming ? AimHeldTime + DeltaSeconds : 0.f;
	float TargetFOV = BaseFOV;
	const UHitmenWeaponData* AimData = InventoryComponent->GetActiveWeaponData();
	if (bIsAiming && AimData)
	{
		// Scoped weapons first come up to the eye and steady themselves, then the zoom comes in.
		const float ScopeDelay = AimData->bScopeOverlay ? AimData->FPMotion.ScopeRaiseTime + AimData->FPMotion.ScopeWobbleTime : 0.f;
		if (AimHeldTime >= ScopeDelay)
		{
			TargetFOV = AimData->AimFOV;
		}
	}
	FirstPersonCamera->SetFieldOfView(FMath::FInterpTo(FirstPersonCamera->FieldOfView, TargetFOV, DeltaSeconds, AimInterpSpeed));
	// Zoomed in, the aim breathes a little (a real offset of the view, so the shot follows it).
	FVector2D ScopeSway = FVector2D::ZeroVector;
	if (bIsAiming && AimData && AimData->bScopeOverlay && FirstPersonCamera->FieldOfView < BaseFOV - 5.f)
	{
		const float Time = GetWorld()->GetTimeSeconds();
		const float Amount = AimData->FPMotion.ScopeSway;
		ScopeSway = FVector2D(FMath::Sin(Time * 0.9f) * Amount, FMath::Sin(Time * 1.3f + 1.f) * Amount * 0.7f);
	}
	if (AController* ViewController = GetController(); ViewController && !ScopeSway.Equals(ScopeSwayApplied, 0.0001f))
	{
		const FVector2D Delta = ScopeSway - ScopeSwayApplied;
		ViewController->SetControlRotation(ViewController->GetControlRotation() + FRotator(Delta.X, Delta.Y, 0.f));
		ScopeSwayApplied = ScopeSway;
	}
	UpdateHeadBob(DeltaSeconds);
	UpdateEyeHeight(DeltaSeconds);
	UpdateViewFeel(DeltaSeconds);
	UpdateDamageFeel(DeltaSeconds);
	UpdateRecoil(DeltaSeconds);
	UpdateFirstPersonArms(DeltaSeconds);
	UpdateHUDHints(DeltaSeconds);
}

void AHitmenPlayerCharacter::UpdateHUDHints(float DeltaSeconds)
{
	UHitmenUIEventSubsystem* UI = UHitmenUIEventSubsystem::GetFromPawn(this);
	if (!UI)
	{
		return;
	}
	const UHitmenWeaponData* Data = InventoryComponent->GetActiveWeaponData();
	UI->SetScoped(bIsAiming && Data && Data->bScopeOverlay && FirstPersonCamera->FieldOfView < BaseFOV - 5.f);

	HintAccumulator += DeltaSeconds;
	if (HintAccumulator < 0.1f)
	{
		return;
	}
	HintAccumulator = 0.f;
	FText Hint;
	if (const UHitmenCharacterMovementComponent* Movement = GetHitmenMovement(); Movement && CanAct() && StatusEffectComponent->CanMove())
	{
		switch (Movement->QueryTraversalAction())
		{
		case EHitmenTraversalAction::Vault:     Hint = HITMEN_TEXT("Hitmen.HintVault", "Vault"); break;
		case EHitmenTraversalAction::Climb:     Hint = HITMEN_TEXT("Hitmen.HintClimb", "Climb"); break;
		case EHitmenTraversalAction::ClimbOver: Hint = HITMEN_TEXT("Hitmen.HintClimbOver", "Climb over"); break;
		case EHitmenTraversalAction::Hang:      Hint = HITMEN_TEXT("Hitmen.HintHang", "Climb out"); break;
		default: break;
		}
	}
	UI->SetTraversalHint(Hint);
}

// ---------------------------------------------------------------------------------------------
// First-person view: eye height, recoil, arms, death camera (local only)
// ---------------------------------------------------------------------------------------------

float AHitmenPlayerCharacter::GetTargetEyeHeight() const
{
	if (const UHitmenCharacterMovementComponent* Movement = GetHitmenMovement())
	{
		if (Movement->IsSliding())
		{
			return SlideViewHeight;
		}
		if (Movement->IsLowOpeningPass())
		{
			// Through a window: the crouched eye (kept under the lintel by UpdateEyeHeight).
			return CrouchedViewHeight;
		}
		if (Movement->IsMantling())
		{
			// Dip in the middle of the pull-up, back up when landing; a low ledge is a quick step-up with a level view.
			const float Alpha = Movement->GetMantleAlpha();
			const float DipScale = FMath::GetMappedRangeValueClamped(FVector2D(Movement->MantleNoDipHeight, Movement->MantleNoDipHeight + 80.f),
				FVector2D(0.f, 0.8f), Movement->GetMantleLedgeHeight());
			return FMath::Lerp(StandingViewHeight, CrouchedViewHeight, FMath::Sin(Alpha * PI) * DipScale);
		}
	}
	return bIsCrouched ? CrouchedViewHeight : StandingViewHeight;
}

void AHitmenPlayerCharacter::OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
	Super::OnStartCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);
	CoverComponent->SetCrouched(true);
	// The capsule centre just dropped: keep the eye where it was, then ease it down.
	CurrentEyeHeight += ScaledHalfHeightAdjust;
	FirstPersonCamera->SetRelativeLocation(FVector(0.f, 0.f, CurrentEyeHeight));
}

void AHitmenPlayerCharacter::OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
	Super::OnEndCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);
	CoverComponent->SetCrouched(false);
	CurrentEyeHeight -= ScaledHalfHeightAdjust;
	FirstPersonCamera->SetRelativeLocation(FVector(0.f, 0.f, CurrentEyeHeight));
}

void AHitmenPlayerCharacter::UpdateEyeHeight(float DeltaSeconds)
{
	const UHitmenCharacterMovementComponent* Movement = GetHitmenMovement();
	const bool bLowPass = Movement && Movement->IsLowOpeningPass();
	CurrentEyeHeight = FMath::FInterpTo(CurrentEyeHeight, GetTargetEyeHeight(), DeltaSeconds, EyeHeightInterpSpeed * (bLowPass ? 2.f : 1.f));
	if (bLowPass)
	{
		// Never into the wall above the opening.
		CurrentEyeHeight = FMath::Min(CurrentEyeHeight, Movement->GetLowOpeningCeilingZ() - LowOpeningEyeMargin - GetActorLocation().Z);
	}
	ViewBounce = FMath::FInterpTo(ViewBounce, 0.f, DeltaSeconds, 7.f);
	FirstPersonCamera->SetRelativeLocation(FVector(0.f, HeadBobOffset.Y, CurrentEyeHeight + HeadBobOffset.Z + ViewBounce));
}

void AHitmenPlayerCharacter::UpdateHeadBob(float DeltaSeconds)
{
	const UHitmenCharacterMovementComponent* Movement = GetHitmenMovement();
	const bool bGrounded = Movement && Movement->IsMovingOnGround() && !Movement->IsSliding();
	const float Speed = GetVelocity().Size2D();
	const bool bSprint = Movement && Movement->IsSprinting();
	const bool bCrouch = bIsCrouched;
	const bool bWalking = bGrounded && Speed > 40.f;

	// Takeoff: the view lifts at once (no dip toward the next step), and the bob fades out in the air.
	const bool bAirborne = Movement && Movement->IsFalling();
	if (bAirborne && bWasGroundedForBob && GetVelocity().Z > 0.f)
	{
		ViewBounce = FMath::Max(ViewBounce, JumpViewLift);
	}
	bWasGroundedForBob = !bAirborne;

	HeadBobAlpha = FMath::FInterpTo(HeadBobAlpha, bWalking ? 1.f : 0.f, DeltaSeconds, bAirborne ? 12.f : 8.f);
	if (bWalking)
	{
		// One step per half turn of the phase: the view is lowest (the foot lands) at every multiple of PI.
		const float StepLength = bCrouch ? CrouchStepLength : (bSprint ? SprintStepLength : WalkStepLength);
		HeadBobPhase += Speed * DeltaSeconds / StepLength * PI;
		const int32 Step = FMath::FloorToInt(HeadBobPhase / PI);
		if (Step != HeadBobStep)
		{
			HeadBobStep = Step;
			if (FootstepComponent)
			{
				FootstepComponent->HandleTimedFootstep();
			}
		}
	}
	else if (!bAirborne)
	{
		// Standing still: settle on the next low point so the first step starts there.
		const float Rest = FMath::CeilToFloat(HeadBobPhase / PI) * PI;
		HeadBobPhase = FMath::FInterpTo(HeadBobPhase, Rest, DeltaSeconds, 6.f);
		HeadBobStep = FMath::FloorToInt(HeadBobPhase / PI);
	}
	const UHitmenUserSettings* Settings = UHitmenUserSettings::GetHitmenUserSettings();
	const float UserScale = Settings ? FMath::Clamp(Settings->HeadBobScale, 0.f, 2.f) : 1.f;
	const float GaitScale = bSprint ? HeadBobSprintScale : (bCrouch ? HeadBobCrouchScale : 1.f);
	const float Scale = UserScale * GaitScale * HeadBobAlpha * (bIsAiming ? 0.3f : 1.f);
	// Walking forward / back bobs (low on each footfall, high mid-stride); strafing sways over the left foot, then the
	// right (one cycle every two steps) with the view rolling along. Each follows its share of the move, so walking
	// straight ahead never sways and strafing never bobs.
	const FVector LocalVelocity = FRotator(0.f, GetControlRotation().Yaw, 0.f).UnrotateVector(GetVelocity());
	const float Planar = FMath::Max(FVector2D(LocalVelocity.X, LocalVelocity.Y).Size(), 1.f);
	const float ForwardShare = FMath::Abs(LocalVelocity.X) / Planar;
	const float SideShare = FMath::Abs(LocalVelocity.Y) / Planar;
	const float Side = FMath::Sin(HeadBobPhase);
	HeadBobOffset = FVector(0.f, Side * HeadBobSide * SideShare * Scale, (FMath::Abs(Side) - 0.5f) * HeadBobHeight * ForwardShare * Scale);
	HeadBobRollCurrent = Side * HeadBobRoll * SideShare * Scale;
}

void AHitmenPlayerCharacter::UpdateViewFeel(float DeltaSeconds)
{
	// Slides widen the view and roll it toward the steering; the head bob rolls it with the sway. Applied as the
	// camera's additive offset: the aim (control rotation) never moves.
	const UHitmenCharacterMovementComponent* Movement = GetHitmenMovement();
	const float Strength = Movement ? Movement->GetSlideStrength() : 0.f;
	float SteerRoll = 0.f;
	if (Strength > 0.f)
	{
		const FVector Local = FRotator(0.f, GetControlRotation().Yaw, 0.f).UnrotateVector(GetVelocity());
		SteerRoll = FMath::Clamp(Local.Y / FMath::Max(Local.Size2D(), 1.f), -1.f, 1.f) * SlideRoll;
	}
	SlideFOVCurrent = FMath::FInterpTo(SlideFOVCurrent, SlideFOVKick * Strength, DeltaSeconds, Strength > SlideFOVCurrent / FMath::Max(SlideFOVKick, 0.01f) ? 18.f : 6.f);
	SlideRollCurrent = FMath::FInterpTo(SlideRollCurrent, SteerRoll, DeltaSeconds, 8.f);

	// Climbing a ledge below the eye: the view dips toward it while the hands are on it, so you see them land.
	float ClimbLook = 0.f;
	if (Movement && Movement->IsMantling() && bFPLedgeValid)
	{
		const float Alpha = Movement->GetMantleAlpha();
		const float Reach = FMath::SmoothStep(0.f, 0.18f, Alpha) * (1.f - FMath::SmoothStep(0.72f, 0.95f, Alpha));
		const FVector Eye = FirstPersonCamera->GetComponentLocation();
		const FVector ToLedge = FPLedgePoint - Eye;
		const float Down = FMath::RadiansToDegrees(FMath::Atan2(ToLedge.Z, FMath::Max(ToLedge.Size2D(), 1.f))) - GetControlRotation().GetNormalized().Pitch;
		ClimbLook = FMath::Clamp(Down + 12.f, -ClimbLookMaxPitch, 0.f) * Reach;
	}
	ClimbLookCurrent = FMath::FInterpTo(ClimbLookCurrent, ClimbLook, DeltaSeconds, 12.f);
	// Hit / dash kicks: the view widens at once and eases back.
	float Kick = 0.f;
	if (FOVKickTimeLeft > 0.f)
	{
		FOVKickTimeLeft = FMath::Max(0.f, FOVKickTimeLeft - DeltaSeconds);
		Kick = FOVKickAmount * FMath::Square(FOVKickTimeLeft / FMath::Max(FOVKickDuration, KINDA_SMALL_NUMBER));
	}
	FirstPersonCamera->ClearAdditiveOffset();
	FirstPersonCamera->AddAdditiveOffset(FTransform(FRotator(ClimbLookCurrent, 0.f, HeadBobRollCurrent + SlideRollCurrent)), SlideFOVCurrent + Kick);
}

void AHitmenPlayerCharacter::Server_TrapMash_Implementation()
{
	if (!StatusEffectComponent->HasStatus(EHitmenStatusEffect::Trapped))
	{
		TrapEscapeProgress = 0.f;
		return;
	}
	TrapEscapeProgress += 1.f / FMath::Max(1, TrapMashPresses);
	if (TrapEscapeProgress >= 1.f)
	{
		TrapEscapeProgress = 0.f;
		StatusEffectComponent->RemoveStatus(EHitmenStatusEffect::Trapped);
	}
}

void AHitmenPlayerCharacter::UpdateDamageFeel(float DeltaSeconds)
{
	// Each hit: a colour fringe, a red tint and a small shake; the lower the health, the greyer the world.
	const UHitmenHealthComponent* Health = GetHealth();
	if (!Health)
	{
		return;
	}
	const float Current = Health->GetHealth();
	if (LastHealthSeen >= 0.f && Current < LastHealthSeen - 0.5f && !IsDead())
	{
		HitPulse = 1.f;
		AddCameraShake(HitShake, 0.2f);
	}
	LastHealthSeen = Current;
	HitPulse = FMath::Max(0.f, HitPulse - DeltaSeconds * 3.f);
	const float Ratio = Health->GetMaxHealth() > 0.f ? Current / Health->GetMaxHealth() : 1.f;
	const float Low = IsDead() ? 0.f : FMath::Clamp(1.f - Ratio / 0.6f, 0.f, 1.f);
	FPostProcessSettings& Post = FirstPersonCamera->PostProcessSettings;
	FirstPersonCamera->PostProcessBlendWeight = 1.f;
	Post.bOverride_SceneFringeIntensity = HitPulse > 0.f;
	Post.SceneFringeIntensity = HitPulse * HitFringeIntensity;
	Post.bOverride_SceneColorTint = HitPulse > 0.f;
	Post.SceneColorTint = FMath::Lerp(FLinearColor::White, FLinearColor(1.f, 0.6f, 0.6f), HitPulse * 0.6f);
	Post.bOverride_ColorSaturation = Low > 0.f;
	const float Saturation = FMath::Lerp(1.f, LowHealthSaturation, Low);
	Post.ColorSaturation = FVector4(Saturation, Saturation, Saturation, 1.f);

	// Invisible: a cool, slightly warped view with dark edges. Armored: steel-blue edges, a flash when the armor
	// takes a hit.
	const bool bInvisible = StatusEffectComponent->HasStatus(EHitmenStatusEffect::Invisible);
	const bool bArmored = StatusEffectComponent->HasStatus(EHitmenStatusEffect::Armored) || Health->GetArmor() > 0.f;
	const float Armor = Health->GetArmor();
	if (LastArmorSeen >= 0.f && Armor < LastArmorSeen - 0.5f)
	{
		ArmorPulse = 1.f;
	}
	LastArmorSeen = Armor;
	ArmorPulse = FMath::Max(0.f, ArmorPulse - DeltaSeconds * 2.5f);
	// The invisible look fades in and out (InvisibilityFadeInTime / InvisibilityFadeOutTime) instead of popping.
	const float FadeTime = bInvisible ? InvisibilityFadeInTime : InvisibilityFadeOutTime;
	InvisibleViewAlpha = FadeTime > 0.f ? FMath::FInterpConstantTo(InvisibleViewAlpha, bInvisible ? 1.f : 0.f, DeltaSeconds, 1.f / FadeTime) : (bInvisible ? 1.f : 0.f);
	const float Inv = FMath::SmoothStep(0.f, 1.f, InvisibleViewAlpha);
	const bool bInvisibleLook = Inv > 0.001f;
	const FVector4 ArmorGain = bArmored ? FVector4(0.92f + 0.3f * ArmorPulse, 0.97f + 0.3f * ArmorPulse, 1.06f + 0.3f * ArmorPulse, 1.f) : FVector4(1.f, 1.f, 1.f, 1.f);
	Post.bOverride_VignetteIntensity = bInvisibleLook || bArmored;
	Post.VignetteIntensity = FMath::Lerp(bArmored ? 0.55f + 0.4f * ArmorPulse : 0.4f, 0.9f, Inv);
	Post.bOverride_ColorGain = bInvisibleLook || bArmored;
	Post.ColorGain = FMath::Lerp(ArmorGain, FVector4(0.8f, 0.92f, 1.15f, 1.f), Inv);
	if (bInvisibleLook)
	{
		Post.bOverride_SceneFringeIntensity = true;
		Post.SceneFringeIntensity = FMath::Max(Post.SceneFringeIntensity, (2.5f + FMath::Sin(GetWorld()->GetTimeSeconds() * 3.f)) * Inv);
	}

	// Trapped: the escape slowly drains between presses (server); the HUD asks to mash.
	if (HasAuthority() && TrapEscapeProgress > 0.f)
	{
		TrapEscapeProgress = FMath::Max(0.f, TrapEscapeProgress - TrapEscapeDrain * DeltaSeconds);
	}
	if (StatusEffectComponent->HasStatus(EHitmenStatusEffect::Trapped))
	{
		if (UHitmenUIEventSubsystem* UI = UHitmenUIEventSubsystem::GetFromPawn(this))
		{
			UI->SetTraversalHint(HITMEN_TEXT("Hitmen.HintTrapMash", "Mash Z Q S D to break free"));
		}
	}
}

void AHitmenPlayerCharacter::PlayFirstPersonAction(EHitmenFPAction Action, float Duration)
{
	FPAction = Action;
	FPActionStart = GetWorld()->GetTimeSeconds();
	FPActionDuration = FMath::Max(0.05f, Duration);
	if (Action == EHitmenFPAction::Punch)
	{
		// Left, right, left...
		FPActionSide = -FPActionSide;
	}
	ShowFirstPersonArms(FPActionDuration + 0.1f);
}

void AHitmenPlayerCharacter::OnFirstPersonFired(const UHitmenWeaponData* Weapon)
{
	if (!Weapon || !IsLocallyControlled())
	{
		return;
	}
	if (!Weapon->bUsesAmmo && Weapon->MeleeRange > 0.f)
	{
		PlayFirstPersonAction(EHitmenFPAction::KnifeSlash, FMath::Clamp(Weapon->GetFireInterval() * 0.9f, 0.3f, 0.55f));
		return;
	}
	// A spring kick per shot: an initial speed of Amount * sqrt(K) peaks at about Amount.
	const FHitmenFPMotion& Motion = Weapon->FPMotion;
	KickStiffness = Motion.KickStiffness;
	const float Omega = FMath::Sqrt(KickStiffness);
	const float AimScale = bIsAiming ? 0.6f : 1.f;
	KickOffsetVelocity += FVector(-Motion.KickBack, 0.f, Motion.KickBack * 0.15f) * Omega * AimScale;
	KickRotationVelocity += FVector(Motion.KickUp, FMath::FRandRange(-Motion.KickSide, Motion.KickSide), FMath::FRandRange(-Motion.KickSide, Motion.KickSide) * 1.5f) * Omega * AimScale;
}

void AHitmenPlayerCharacter::HandleWeaponThrown(UHitmenWeaponData* Weapon)
{
	Super::HandleWeaponThrown(Weapon);
	if (IsLocallyControlled())
	{
		PlayFirstPersonAction(EHitmenFPAction::Throw, 0.5f);
	}
}

void AHitmenPlayerCharacter::EvaluateFirstPersonAction(FVector& OutOffset, FRotator& OutRotation) const
{
	OutOffset = FVector::ZeroVector;
	OutRotation = FRotator::ZeroRotator;
	const float Elapsed = GetFirstPersonActionElapsed();
	if (FPAction == EHitmenFPAction::None || Elapsed < 0.f || Elapsed > FPActionDuration)
	{
		return;
	}
	struct FKey { float T; FVector Offset; FRotator Rotation; };
	// Keys in camera space (X forward, Y right, Z up; pitch up, yaw right, roll right), eased between keys.
	const float S = FPActionSide;
	TArray<FKey> Keys;
	switch (FPAction)
	{
	case EHitmenFPAction::Punch:
		// The fist itself travels by IK (GetFirstPersonBodyIK); the shoulders cock back, then turn into the punch.
		Keys = { { 0.f, FVector::ZeroVector, FRotator::ZeroRotator },
				 { 0.12f, FVector(-3.f, 2.f * S, -1.f), FRotator(-1.f, 4.f * S, -3.f * S) },
				 { 0.3f, FVector(10.f, -3.f * S, 1.f), FRotator(1.5f, -6.f * S, 8.f * S) },
				 { 1.f, FVector::ZeroVector, FRotator::ZeroRotator } };
		break;
	case EHitmenFPAction::KnifeSlash:
		Keys = { { 0.f, FVector::ZeroVector, FRotator::ZeroRotator },
				 { 0.25f, FVector(-6.f, 7.f, 5.f), FRotator(10.f, 30.f, 25.f) },
				 { 0.55f, FVector(18.f, -12.f, -4.f), FRotator(-12.f, -40.f, -20.f) },
				 { 1.f, FVector::ZeroVector, FRotator::ZeroRotator } };
		break;
	case EHitmenFPAction::Throw:
		Keys = { { 0.f, FVector::ZeroVector, FRotator::ZeroRotator },
				 { 0.4f, FVector(-10.f, -2.f, 14.f), FRotator(35.f, 5.f, -15.f) },
				 { 0.6f, FVector(28.f, -6.f, -10.f), FRotator(-30.f, -8.f, 10.f) },
				 { 1.f, FVector::ZeroVector, FRotator::ZeroRotator } };
		break;
	case EHitmenFPAction::Takedown:
		Keys = { { 0.f, FVector::ZeroVector, FRotator::ZeroRotator },
				 { 0.25f, FVector(24.f, -4.f, -14.f), FRotator(-22.f, -6.f, 10.f) },
				 { 0.7f, FVector(20.f, -3.f, -12.f), FRotator(-18.f, -4.f, 8.f) },
				 { 1.f, FVector::ZeroVector, FRotator::ZeroRotator } };
		break;
	default:
		return;
	}
	const float T = FMath::Clamp(Elapsed / FPActionDuration, 0.f, 1.f);
	for (int32 Index = 1; Index < Keys.Num(); ++Index)
	{
		if (T <= Keys[Index].T)
		{
			const FKey& A = Keys[Index - 1];
			const FKey& B = Keys[Index];
			const float Alpha = FMath::SmoothStep(0.f, 1.f, (T - A.T) / FMath::Max(B.T - A.T, KINDA_SMALL_NUMBER));
			OutOffset = FMath::Lerp(A.Offset, B.Offset, Alpha);
			OutRotation = FRotator(FMath::Lerp(A.Rotation.Pitch, B.Rotation.Pitch, Alpha), FMath::Lerp(A.Rotation.Yaw, B.Rotation.Yaw, Alpha),
				FMath::Lerp(A.Rotation.Roll, B.Rotation.Roll, Alpha));
			return;
		}
	}
}

FVector AHitmenPlayerCharacter::FirstPersonViewToWorld(const FVector& ViewPoint) const
{
	float Spread = 1.f;
	if (FirstPersonCamera->bEnableFirstPersonFieldOfView && FirstPersonCamera->FirstPersonFieldOfView > 1.f)
	{
		Spread = FMath::Tan(FMath::DegreesToRadians(FirstPersonCamera->FieldOfView * 0.5f)) / FMath::Tan(FMath::DegreesToRadians(FirstPersonCamera->FirstPersonFieldOfView * 0.5f));
	}
	const float Inverse = 1.f / FMath::Max(Spread, KINDA_SMALL_NUMBER);
	FVector Local(ViewPoint.X, ViewPoint.Y * Inverse, ViewPoint.Z * Inverse);
	// Along the view ray it still shows at the same place, but never close enough to be clipped.
	if (Local.X > 1.f && Local.X < FirstPersonMinHandDepth)
	{
		Local *= FirstPersonMinHandDepth / Local.X;
	}
	return GetFirstPersonViewTransform().TransformPosition(Local);
}

FTransform AHitmenPlayerCharacter::GetFirstPersonViewTransform() const
{
	return FTransform(FRotator(ClimbLookCurrent, 0.f, HeadBobRollCurrent + SlideRollCurrent)) * FirstPersonCamera->GetComponentTransform();
}

void AHitmenPlayerCharacter::GetFirstPersonBodyIK(FHitmenBodyIKState& Out) const
{
	if (!bArmsVisible || !FirstPersonCamera)
	{
		return;
	}
	const FTransform Camera = GetFirstPersonViewTransform();
	const UHitmenCharacterMovementComponent* Movement = GetHitmenMovement();
	const bool bArmed = InventoryComponent && InventoryComponent->GetActiveWeapon() != nullptr;

	// Climbing: reach the ledge, keep the hands planted while the view rises over it, let go at the top.
	if (Movement && Movement->IsMantling() && bFPLedgeValid)
	{
		const float Alpha = Movement->GetMantleAlpha();
		const float Reach = FMath::SmoothStep(0.f, 0.18f, Alpha) * (1.f - FMath::SmoothStep(0.72f, 0.95f, Alpha));
		const FVector Along = FVector::CrossProduct(FVector::UpVector, FPLedgeNormal).GetSafeNormal();
		for (int32 Side = 0; Side < 2; ++Side)
		{
			if (bArmed && Side == 1)
			{
				continue; // The gun stays in the right hand.
			}
			const float Sign = Side == 0 ? -1.f : 1.f;
			Out.HandAlpha[Side] = Reach;
			// Drawn over the ledge on screen (the arms use their own field of view).
			const FVector OnLedge = FPLedgePoint - FPLedgeNormal * 8.f + Along * (ClimbHandSpacing * Sign) + FVector::UpVector * 3.f;
			Out.HandTarget[Side] = FirstPersonViewToWorld(Camera.InverseTransformPosition(OnLedge));
			Out.ElbowPole[Side] = Camera.TransformVector(FVector(0.f, 40.f * Sign, -50.f));
		}
		return;
	}

	// Unarmed: a guard with closed fists; a punch drives one fist out toward the crosshair and back.
	if (bArmed)
	{
		return;
	}
	Out.FistAlpha = 1.f;
	const float Elapsed = GetFirstPersonActionElapsed();
	const bool bPunching = FPAction == EHitmenFPAction::Punch && Elapsed >= 0.f && Elapsed <= FPActionDuration;
	const int32 PunchingSide = FPActionSide > 0.f ? 1 : 0;
	float Extension = 0.f;
	if (bPunching)
	{
		const float T = FMath::Clamp(Elapsed / FMath::Max(FPActionDuration, KINDA_SMALL_NUMBER), 0.f, 1.f);
		// Wind-up (the fist cocks back a little), snap out to the crosshair, hold, ease back to the guard.
		const float OutStart = PunchWindUpShare;
		const float OutEnd = OutStart + PunchOutShare;
		const float BackStart = OutEnd + PunchHoldShare;
		if (T < OutStart)
		{
			Extension = -PunchWindUpAmount * FMath::SmoothStep(0.f, 1.f, T / FMath::Max(OutStart, KINDA_SMALL_NUMBER));
		}
		else if (T < OutEnd)
		{
			Extension = FMath::Lerp(-PunchWindUpAmount, 1.f, FMath::InterpEaseOut(0.f, 1.f, (T - OutStart) / PunchOutShare, 3.f));
		}
		else
		{
			Extension = T < BackStart ? 1.f : 1.f - FMath::SmoothStep(0.f, 1.f, (T - BackStart) / FMath::Max(1.f - BackStart, KINDA_SMALL_NUMBER));
		}
	}
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const float Sign = Side == 0 ? -1.f : 1.f;
		const FVector Guard(PunchGuardOffset.X, PunchGuardOffset.Y * Sign, PunchGuardOffset.Z);
		const FVector Jab(PunchJabOffset.X, PunchJabOffset.Y * Sign, PunchJabOffset.Z);
		// The other fist tucks in to guard the face while one jabs.
		const FVector Tucked = Guard + FVector(-6.f, -3.f * Sign, 3.f) * FMath::Max(Extension, 0.f);
		const FVector Local = Side == PunchingSide ? FMath::Lerp(Guard, Jab, Extension) : Tucked;
		Out.HandAlpha[Side] = 1.f;
		Out.HandTarget[Side] = FirstPersonViewToWorld(Local);
		Out.ElbowPole[Side] = Camera.TransformVector(FVector(5.f, 35.f * Sign, -60.f));
	}
}

void AHitmenPlayerCharacter::AddRecoil(float PitchDegrees, float YawDegrees)
{
	const FVector2D Kick(PitchDegrees, YawDegrees);
	RecoilTarget += Kick;
	RecoilSettled += Kick * (1.f - RecoilRecoveryRatio);
}

void AHitmenPlayerCharacter::AddFOVKick(float Degrees, float Duration)
{
	const float Current = FOVKickTimeLeft > 0.f ? FOVKickAmount * FMath::Square(FOVKickTimeLeft / FMath::Max(FOVKickDuration, KINDA_SMALL_NUMBER)) : 0.f;
	if (Degrees >= Current)
	{
		FOVKickAmount = Degrees;
		FOVKickDuration = FMath::Max(Duration, 0.05f);
		FOVKickTimeLeft = FOVKickDuration;
	}
}

void AHitmenPlayerCharacter::AddFirstPersonHitStop(float Seconds)
{
	if (Seconds <= 0.f)
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	FPHitStopStart = Now;
	FPHitStopEnd = Now + Seconds;
	// The action's clock stops meanwhile, so the arms stay up that much longer.
	ShowFirstPersonArms(FMath::Max(0.f, FPActionDuration - GetFirstPersonActionElapsed()) + Seconds + 0.1f);
}

void AHitmenPlayerCharacter::PlayMeleeHitFeedback(float Shake, float FOVKick, float HitStop)
{
	if (!IsLocallyControlled())
	{
		return;
	}
	if (Shake > 0.f)
	{
		AddCameraShake(Shake, 0.18f);
	}
	if (FOVKick > 0.f)
	{
		AddFOVKick(FOVKick, 0.25f);
	}
	AddFirstPersonHitStop(HitStop);
}

float AHitmenPlayerCharacter::GetFirstPersonActionElapsed() const
{
	const float Now = GetWorld()->GetTimeSeconds();
	float Elapsed = Now - FPActionStart;
	if (FPHitStopEnd > FPHitStopStart && FPHitStopStart >= FPActionStart)
	{
		Elapsed -= FMath::Clamp(Now, FPHitStopStart, FPHitStopEnd) - FPHitStopStart;
	}
	return Elapsed;
}

void AHitmenPlayerCharacter::AddCameraShake(float Intensity, float Duration)
{
	if (Intensity >= ShakeIntensity * (ShakeDuration > 0.f ? ShakeTimeLeft / ShakeDuration : 0.f))
	{
		ShakeIntensity = Intensity;
		ShakeDuration = FMath::Max(Duration, 0.05f);
		ShakeTimeLeft = ShakeDuration;
	}
}

void AHitmenPlayerCharacter::UpdateRecoil(float DeltaSeconds)
{
	// Shake: random kicks through the recoil spring, so the view always settles back.
	if (ShakeTimeLeft > 0.f)
	{
		ShakeTimeLeft = FMath::Max(0.f, ShakeTimeLeft - DeltaSeconds);
		const float Strength = ShakeIntensity * (ShakeTimeLeft / ShakeDuration) * DeltaSeconds * 30.f;
		AddRecoil(FMath::FRandRange(-Strength, Strength), FMath::FRandRange(-Strength, Strength));
		RecoilSettled = FVector2D::ZeroVector;
	}
	AController* PC = GetController();
	if (!PC || (RecoilTarget.IsNearlyZero(0.001f) && RecoilCurrent.IsNearlyZero(0.001f)))
	{
		return;
	}
	const FVector2D Previous = RecoilCurrent;
	RecoilCurrent.X = FMath::FInterpTo(RecoilCurrent.X, RecoilTarget.X, DeltaSeconds, RecoilKickInterpSpeed);
	RecoilCurrent.Y = FMath::FInterpTo(RecoilCurrent.Y, RecoilTarget.Y, DeltaSeconds, RecoilKickInterpSpeed);
	RecoilTarget.X = FMath::FInterpTo(RecoilTarget.X, RecoilSettled.X, DeltaSeconds, RecoilRecoveryInterpSpeed);
	RecoilTarget.Y = FMath::FInterpTo(RecoilTarget.Y, RecoilSettled.Y, DeltaSeconds, RecoilRecoveryInterpSpeed);

	// Only the change is applied, so the player's own mouse movement is never overridden.
	const FVector2D Delta = RecoilCurrent - Previous;
	FRotator Control = PC->GetControlRotation();
	Control.Pitch = FRotator::NormalizeAxis(Control.Pitch + Delta.X);
	Control.Yaw += Delta.Y;
	PC->SetControlRotation(Control);

	// Settled: forget the history (the view stays where it is).
	if ((RecoilTarget - RecoilSettled).IsNearlyZero(0.01f) && (RecoilCurrent - RecoilTarget).IsNearlyZero(0.01f))
	{
		RecoilTarget = RecoilCurrent = RecoilSettled = FVector2D::ZeroVector;
	}
}

void AHitmenPlayerCharacter::ShowFirstPersonArms(float Duration)
{
	ArmsVisibleUntil = FMath::Max(ArmsVisibleUntil, GetWorld()->GetTimeSeconds() + Duration);
}

void AHitmenPlayerCharacter::UpdateFirstPersonArms(float DeltaSeconds)
{
	const UHitmenWeaponData* Data = InventoryComponent->GetActiveWeaponData();
	AHitmenWeaponBase* Weapon = InventoryComponent->GetActiveWeapon();
	const float Now = GetWorld()->GetTimeSeconds();
	const bool bScoped = bIsAiming && Data && Data->bScopeOverlay && FirstPersonCamera->FieldOfView < BaseFOV - 1.f;
	const UHitmenCharacterMovementComponent* Movement = GetHitmenMovement();
	const bool bBusy = Movement && (Movement->IsClimbing() || Movement->IsHanging());
	const bool bActing = FPAction != EHitmenFPAction::None && GetFirstPersonActionElapsed() < FPActionDuration;
	// Climbing a ledge: the hands come into view and land on it.
	const bool bMantling = Movement && Movement->IsMantling();
	if (bMantling && !bFPWasMantling)
	{
		bFPLedgeValid = FindLedgeInFront(FPLedgePoint, FPLedgeNormal);
	}
	bFPWasMantling = bMantling;
	const bool bWantArms = !IsDead() && !bScoped && !bBusy && (Weapon != nullptr || Now < ArmsVisibleUntil || bActing || (bMantling && bFPLedgeValid));
	if (bWantArms != bArmsVisible || !bArmsInitialised)
	{
		bArmsVisible = bWantArms;
		bArmsInitialised = true;
		FirstPersonMesh->SetVisibility(bArmsVisible, true);
	}
	if (!bArmsVisible)
	{
		LastControlRotation = GetControlRotation();
		LastArmsWeapon = Weapon;
		return;
	}
	const FHitmenFPMotion Motion = Data ? Data->FPMotion : FHitmenFPMotion();
	const float SafeDelta = FMath::Max(DeltaSeconds, KINDA_SMALL_NUMBER);

	// Equip: every weapon that comes into hand rises from below the view (fast, eased out).
	if (Weapon != LastArmsWeapon.Get())
	{
		LastArmsWeapon = Weapon;
		EquipStartTime = Weapon ? Now : -100.f;
	}
	const float EquipAlpha = FMath::Clamp((Now - EquipStartTime) / FMath::Max(Motion.EquipTime, 0.01f), 0.f, 1.f);
	const float EquipLeft = FMath::Pow(1.f - EquipAlpha, 3.f);
	const FVector EquipOffset = Motion.EquipFrom * EquipLeft;
	const FRotator EquipRotation = Motion.EquipFromRotation * EquipLeft;

	// Hip <-> aim: a spring toward the target (the gun travels to the centre, overshoots a hair and settles).
	const FVector TargetArmsOffset = !Weapon ? ArmsUnarmedOffset : (bIsAiming ? ArmsAimOffset + Motion.AimOffset : ArmsHipOffset + Motion.HipOffset);
	const int32 Steps = FMath::Clamp(FMath::CeilToInt(SafeDelta / 0.005f), 1, 40);
	const float H = SafeDelta / Steps;
	if (!Weapon)
	{
		CurrentArmsOffset = TargetArmsOffset;
		ArmsOffsetVelocity = FVector::ZeroVector;
	}
	else if (!TargetArmsOffset.Equals(LastArmsTargetOffset, 0.01f))
	{
		// A new target (aim pressed / released): the gun leaves at once instead of easing out of rest.
		ArmsOffsetVelocity += (TargetArmsOffset - CurrentArmsOffset) * ArmsAimLaunch;
	}
	LastArmsTargetOffset = TargetArmsOffset;
	const float AimDampingC = 2.f * FMath::Sqrt(ArmsAimStiffness) * ArmsAimDamping;
	const float KickDampingC = 2.f * FMath::Sqrt(KickStiffness) * 0.6f;
	for (int32 Step = 0; Step < Steps; ++Step)
	{
		if (Weapon)
		{
			ArmsOffsetVelocity += (ArmsAimStiffness * (TargetArmsOffset - CurrentArmsOffset) - AimDampingC * ArmsOffsetVelocity) * H;
			CurrentArmsOffset += ArmsOffsetVelocity * H;
		}
		// Fire kick springs back to rest.
		KickOffsetVelocity += (-KickStiffness * KickOffset - KickDampingC * KickOffsetVelocity) * H;
		KickOffset += KickOffsetVelocity * H;
		KickRotationVelocity += (-KickStiffness * KickRotation - KickDampingC * KickRotationVelocity) * H;
		KickRotation += KickRotationVelocity * H;
	}

	// Sway: the arms lag behind fast view turns, then catch up (and lean into the turn).
	const FRotator Control = GetControlRotation();
	const FRotator Turn = (Control - LastControlRotation).GetNormalized();
	LastControlRotation = Control;
	const float SwayScale = bIsAiming ? 0.35f : 1.f;
	const float SwayPitch = FMath::Clamp(-Turn.Pitch / SafeDelta * ArmsSwayAmount * SwayScale, -ArmsSwayMax, ArmsSwayMax);
	const float SwayYaw = FMath::Clamp(-Turn.Yaw / SafeDelta * ArmsSwayAmount * SwayScale, -ArmsSwayMax, ArmsSwayMax);
	ArmsSway = FMath::RInterpTo(ArmsSway, FRotator(SwayPitch, SwayYaw, SwayYaw * 0.6f), DeltaSeconds, 10.f);

	// Moving: walking forward / back pushes the arms a little, strafing tilts them.
	const float WalkSpeed = Movement ? FMath::Max(1.f, Movement->WalkSpeed) : 480.f;
	const FVector LocalVelocity = FRotator(0.f, Control.Yaw, 0.f).UnrotateVector(GetVelocity());
	const FVector2D MoveTarget(-LocalVelocity.X / WalkSpeed * ArmsMoveLag, LocalVelocity.Y / WalkSpeed * ArmsStrafeTilt);
	ArmsMoveState = FMath::Vector2DInterpTo(ArmsMoveState, MoveTarget * (bIsAiming ? 0.3f : 1.f), DeltaSeconds, 8.f);

	// Bob on the same phase as the head bob (one dip per step).
	const float Speed = GetVelocity().Size2D();
	const bool bGrounded = Movement && Movement->IsMovingOnGround();
	const float BobAlpha = HeadBobAlpha * FMath::Clamp(Speed / WalkSpeed, 0.f, 1.6f) * (bIsAiming ? 0.25f : 1.f);
	// Same split as the head: a sideways bob only when strafing, an up-and-down one walking forward / back.
	const float MovePlanar = FMath::Max(FVector2D(LocalVelocity.X, LocalVelocity.Y).Size(), 1.f);
	const float ArmsForwardShare = FMath::Abs(LocalVelocity.X) / MovePlanar;
	const float ArmsSideShare = FMath::Abs(LocalVelocity.Y) / MovePlanar;
	const FVector Bob(0.f, FMath::Sin(HeadBobPhase) * ArmsBobAmount * BobAlpha * ArmsSideShare,
		-FMath::Abs(FMath::Sin(HeadBobPhase)) * ArmsBobAmount * BobAlpha * ArmsForwardShare);

	// Sprinting with a weapon: lowered and tilted, still in view.
	const bool bSprinting = Movement && Movement->IsSprinting() && bGrounded && Speed > WalkSpeed * 1.05f && !bIsAiming && Weapon;
	ArmsSprintAlpha = FMath::FInterpTo(ArmsSprintAlpha, bSprinting ? 1.f : 0.f, DeltaSeconds, 9.f);
	const FVector SprintShift = (ArmsSprintOffset - ArmsHipOffset) * ArmsSprintAlpha;
	const FRotator SprintTilt = ArmsSprintRotation * ArmsSprintAlpha;

	// Scoped weapons: once raised, the gun wobbles and steadies before the zoom.
	FRotator Wobble = FRotator::ZeroRotator;
	if (bIsAiming && Data && Data->bScopeOverlay)
	{
		const float T = AimHeldTime - Motion.ScopeRaiseTime;
		if (T > 0.f && T < Motion.ScopeWobbleTime + 0.2f)
		{
			const float Decay = FMath::Exp(-T * 9.f) * Motion.ScopeWobble;
			Wobble = FRotator(FMath::Sin(T * 31.f) * Decay, FMath::Cos(T * 23.f) * Decay * 0.7f, FMath::Sin(T * 17.f) * Decay * 0.5f);
		}
	}

	// Minigun: the faster the barrels turn, the harder it shakes.
	FVector Jitter = FVector::ZeroVector;
	FRotator JitterRotation = FRotator::ZeroRotator;
	if (Weapon && Data && Data->SpinUpTime > 0.f)
	{
		const float Spin = Weapon->GetSpinAlpha();
		Jitter = FVector(FMath::FRandRange(-0.25f, 0.25f), FMath::FRandRange(-0.25f, 0.25f), FMath::FRandRange(-0.25f, 0.25f)) * Spin;
		JitterRotation = FRotator(0.f, 0.f, FMath::Sin(Now * 55.f) * 1.5f * Spin);
	}

	// Bow: drawing pulls the arms toward you; full draw trembles.
	FVector Draw = FVector::ZeroVector;
	FRotator DrawRotation = FRotator::ZeroRotator;
	if (Weapon && Data && Data->bChargeToFire)
	{
		const float Charge = Weapon->GetCharge();
		Draw = FVector(-9.f * Charge, -2.f * Charge, 1.f * Charge) + (Charge >= 0.99f ? FVector(0.f, 0.f, FMath::Sin(Now * 40.f) * 0.3f) : FVector::ZeroVector);
		DrawRotation = FRotator(2.f * Charge, 0.f, -5.f * Charge);
	}

	// Near a wall the gun is pulled back and lowered (never through the wall).
	float WallTarget = 0.f;
	if (Weapon)
	{
		FHitResult WallHit;
		FCollisionQueryParams WallParams(SCENE_QUERY_STAT(HitmenArmsWall), false, this);
		const FVector Eye = FirstPersonCamera->GetComponentLocation();
		if (GetWorld()->SweepSingleByChannel(WallHit, Eye, Eye + Control.Vector() * ArmsWallCheckDistance, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(6.f), WallParams))
		{
			WallTarget = 1.f - WallHit.Distance / ArmsWallCheckDistance;
		}
	}
	WallPullAlpha = FMath::FInterpTo(WallPullAlpha, WallTarget, DeltaSeconds, 12.f);
	const FVector WallOffset = FVector(-16.f, 3.f, -9.f) * WallPullAlpha;
	const FRotator WallRotation = FRotator(-24.f, 6.f, 12.f) * WallPullAlpha;

	FVector ActionOffset;
	FRotator ActionRotation;
	EvaluateFirstPersonAction(ActionOffset, ActionRotation);

	// Compose in camera space (X forward, Y right, Z up); rotations turn around the hands (ArmsPivot).
	const FVector Location = CurrentArmsOffset + Bob + SprintShift + KickOffset + EquipOffset + ActionOffset + WallOffset + Jitter + Draw
		+ FVector(ArmsMoveState.X, 0.f, 0.f);
	const FRotator Rotation(
		ArmsSway.Pitch + SprintTilt.Pitch + KickRotation.X + EquipRotation.Pitch + ActionRotation.Pitch + WallRotation.Pitch + Wobble.Pitch + DrawRotation.Pitch,
		ArmsSway.Yaw + SprintTilt.Yaw + KickRotation.Y + EquipRotation.Yaw + ActionRotation.Yaw + WallRotation.Yaw + Wobble.Yaw,
		ArmsSway.Roll + SprintTilt.Roll + KickRotation.Z + EquipRotation.Roll + ActionRotation.Roll + WallRotation.Roll + Wobble.Roll
			+ JitterRotation.Roll + DrawRotation.Roll + ArmsMoveState.Y);
	const FQuat Turned = Rotation.Quaternion();
	const FVector Final = ArmsPivot + Turned.RotateVector(Location - ArmsPivot);
	// The mannequin faces +Y: turn it to the view first, then apply the camera-space rotation.
	FirstPersonMesh->SetRelativeLocationAndRotation(Final, Turned * FRotator(0.f, ArmsYawOffset, 0.f).Quaternion());
}

void AHitmenPlayerCharacter::UpdateDeathCamera(float DeltaSeconds)
{
	const FVector Focus = GetMesh()->GetBoneLocation(TEXT("pelvis"));
	DeathCameraYaw += DeathCameraOrbitSpeed * DeltaSeconds;
	const FVector Offset = FRotator(0.f, DeathCameraYaw, 0.f).Vector() * -DeathCameraDistance + FVector(0.f, 0.f, DeathCameraHeight);
	FVector Desired = Focus + Offset;

	// Never through walls: pull in toward the body.
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(HitmenDeathCamera), false, this);
	if (GetWorld()->SweepSingleByChannel(Hit, Focus + FVector(0.f, 0.f, 40.f), Desired, FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(12.f), Params))
	{
		Desired = Hit.Location;
	}
	const FVector Location = FMath::VInterpTo(FirstPersonCamera->GetComponentLocation(), Desired, DeltaSeconds, DeathCameraInterpSpeed);
	const FRotator LookAt = (Focus - Location).Rotation();
	FirstPersonCamera->SetWorldLocationAndRotation(Location, FMath::RInterpTo(FirstPersonCamera->GetComponentRotation(), LookAt, DeltaSeconds, DeathCameraInterpSpeed * 2.f));
}

// ---------------------------------------------------------------------------------------------
// Loadout / state
// ---------------------------------------------------------------------------------------------

void AHitmenPlayerCharacter::ApplyLoadout(const FHitmenLoadout& Loadout)
{
	if (!HasAuthority())
	{
		return;
	}
	if (Loadout.Weapon)
	{
		InventoryComponent->GiveWeapon(Loadout.Weapon);
	}
	if (Loadout.MoveAbility)
	{
		AbilityComponent->SetAbility(Loadout.MoveAbility);
	}
	if (Loadout.ManipulationAbility)
	{
		AbilityComponent->SetAbility(Loadout.ManipulationAbility);
	}
}

void AHitmenPlayerCharacter::ApplyCosmetics(const FHitmenCosmeticLoadout& Cosmetics)
{
	CosmeticComponent->SetCosmetics(Cosmetics);
}

float AHitmenPlayerCharacter::GetMovementSpeedMultiplier() const
{
	return Super::GetMovementSpeedMultiplier();
}

float AHitmenPlayerCharacter::GetCarrySpeedMultiplier(bool bSprinting) const
{
	return BodyCarryComponent ? BodyCarryComponent->GetSpeedMultiplier(bSprinting) : 1.f;
}

bool AHitmenPlayerCharacter::CanSprintNow() const
{
	return !BodyCarryComponent || BodyCarryComponent->CanSprint();
}

int32 AHitmenPlayerCharacter::GetHitmenTeamId_Implementation() const
{
	// Charmed players fight for the charmer.
	if (StatusEffectComponent->HasStatus(EHitmenStatusEffect::Charmed))
	{
		return UHitmenTeamLibrary::GetTeamId(StatusEffectComponent->GetStatusInstigator(EHitmenStatusEffect::Charmed));
	}
	if (const AHitmenPlayerState* PS = GetPlayerState<AHitmenPlayerState>())
	{
		return IHitmenTeamMember::Execute_GetHitmenTeamId(PS);
	}
	return HitmenTeams::Neutral;
}

USceneComponent* AHitmenPlayerCharacter::GetWeaponAttachComponent() const
{
	// Outside view: in the body's hand, as everyone else sees it.
	return IsLocallyControlled() && !bOutsideView && FirstPersonMesh->GetSkeletalMeshAsset() ? FirstPersonMesh.Get() : GetMesh();
}

void AHitmenPlayerCharacter::SetOutsideView(bool bOn)
{
	if (!IsLocallyControlled() || bOutsideView == bOn)
	{
		return;
	}
	bOutsideView = bOn;
	// The held weapon moves first (to the body's hand, or back to the arms), so hiding the arms never hides it.
	AHitmenWeaponBase* Held = InventoryComponent->GetActiveWeapon();
	if (Held)
	{
		Held->RefreshAttachment();
	}
	if (bOn)
	{
		CancelEmote();
		FirstPersonCamera->ClearAdditiveOffset();
		FirstPersonCamera->bUsePawnControlRotation = false;
		FirstPersonCamera->SetFieldOfView(BaseFOV);
		FirstPersonMesh->SetVisibility(false, true);
		bArmsVisible = false;
		SetBodyVisibleToOwner(true);
		if (Held && Held->GetRootComponent())
		{
			// It may have been hidden with the arms it hung on.
			Held->GetRootComponent()->SetVisibility(true, true);
		}
	}
	SetActorTickEnabled(true);
}

bool AHitmenPlayerCharacter::UpdateOutsideCamera(float DeltaSeconds)
{
	const float Step = DeltaSeconds / FMath::Max(OutsideViewBlendTime, 0.01f);
	OutsideViewAlpha = FMath::Clamp(OutsideViewAlpha + (bOutsideView ? Step : -Step), 0.f, 1.f);
	if (!bOutsideView && OutsideViewAlpha <= 0.f)
	{
		// Back in the head: first person again.
		FirstPersonCamera->bUsePawnControlRotation = true;
		FirstPersonCamera->SetRelativeLocationAndRotation(FVector(0.f, 0.f, CurrentEyeHeight), FRotator::ZeroRotator);
		SetBodyVisibleToOwner(false);
		bArmsInitialised = false;
		return false;
	}
	const FRotator View = GetControlRotation();
	const FRotator Yaw(0.f, View.Yaw, 0.f);
	const FVector Pivot = GetActorLocation() + Yaw.RotateVector(FVector(0.f, OutsideViewOffset.Y, OutsideViewOffset.Z));
	FVector Camera = Pivot - View.Vector() * OutsideViewDistance;
	// Never through walls: pull in toward you.
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(HitmenOutsideView), false, this);
	if (GetWorld()->SweepSingleByChannel(Hit, Pivot, Camera, FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(12.f), Params))
	{
		Camera = Hit.Location;
	}
	const FVector Eye = GetCapsuleComponent()->GetComponentLocation() + FVector(0.f, 0.f, CurrentEyeHeight);
	const float Alpha = FMath::SmoothStep(0.f, 1.f, OutsideViewAlpha);
	FirstPersonCamera->SetWorldLocationAndRotation(FMath::Lerp(Eye, Camera, Alpha), View);
	return true;
}

bool AHitmenPlayerCharacter::GetOutsideViewAim(FVector& OutLocation, FVector& OutDirection) const
{
	if (!bOutsideView || !IsLocallyControlled())
	{
		return false;
	}
	// What the crosshair covers (from the camera), shot at from the eye.
	const FVector Camera = FirstPersonCamera->GetComponentLocation();
	const FVector Forward = GetControlRotation().Vector();
	const float AimRange = 100000.f;
	FVector Target = Camera + Forward * AimRange;
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(HitmenOutsideAim), false, this);
	if (GetWorld()->LineTraceSingleByChannel(Hit, Camera, Target, ECC_Visibility, Params))
	{
		Target = Hit.ImpactPoint;
	}
	OutLocation = GetPawnViewLocation();
	OutDirection = (Target - OutLocation).GetSafeNormal();
	if (OutDirection.IsNearlyZero())
	{
		OutDirection = Forward;
	}
	return true;
}

bool AHitmenPlayerCharacter::CanAct() const
{
	// A takedown holds the attacker in place until the strike is over.
	return !IsDead() && !StatusEffectComponent->IsIncapacitated() && !(MeleeComponent && MeleeComponent->IsPerformingTakedown());
}

// ---------------------------------------------------------------------------------------------
// Input
// ---------------------------------------------------------------------------------------------

void AHitmenPlayerCharacter::Input_Move(const FVector2D& Axis)
{
	// Trapped: every new move key pressed counts toward breaking free (mash ZQSD).
	if (StatusEffectComponent->HasStatus(EHitmenStatusEffect::Trapped))
	{
		const FIntPoint Keys(FMath::RoundToInt(Axis.X), FMath::RoundToInt(Axis.Y));
		if (Keys != LastMoveKeys && Keys != FIntPoint::ZeroValue)
		{
			Server_TrapMash();
		}
		LastMoveKeys = Keys;
		return;
	}
	LastMoveKeys = FIntPoint::ZeroValue;
	// Walking off ends an emote.
	if (!Axis.IsNearlyZero())
	{
		CancelEmote();
	}
	// Under the canopy the same keys steer the drop.
	if (!CanAct() || !StatusEffectComponent->CanMove())
	{
		return;
	}
	AddMovementInput(GetActorForwardVector(), Axis.Y);
	AddMovementInput(GetActorRightVector(), Axis.X);
}

void AHitmenPlayerCharacter::Input_Look(const FVector2D& Axis)
{
	if (IsDead())
	{
		return;
	}
	if (bEmoteView)
	{
		// Emoting: the mouse turns the orbit around you, your facing stays.
		// Same feel as looking around (the engine's legacy look scale, 2.5).
		EmoteOrbit.Yaw += Axis.X * EmoteCameraLookScale;
		EmoteOrbit.Pitch = FMath::Clamp(EmoteOrbit.Pitch + Axis.Y * EmoteCameraLookScale, -70.f, 60.f);
		return;
	}
	// Zooming keeps the same feel: sensitivity follows the field of view (tangent ratio).
	float Scale = 1.f;
	const float CurrentFOV = FirstPersonCamera->FieldOfView;
	if (CurrentFOV < BaseFOV - 0.5f)
	{
		Scale = FMath::Tan(FMath::DegreesToRadians(CurrentFOV * 0.5f)) / FMath::Tan(FMath::DegreesToRadians(BaseFOV * 0.5f));
	}
	if (bIsAiming)
	{
		if (const UHitmenUserSettings* Settings = UHitmenUserSettings::GetHitmenUserSettings())
		{
			Scale *= Settings->AimSensitivityMultiplier;
		}
	}
	AddControllerYawInput(Axis.X * Scale);
	AddControllerPitchInput(-Axis.Y * Scale);
}

void AHitmenPlayerCharacter::Input_JumpPressed()
{
	CancelEmote();
	bJumpInputHeld = true;
	JumpInputPressTime = GetWorld()->GetTimeSeconds();
	if (CanAct() && !bParachuting)
	{
		Jump();
	}
	UpdateJetpackFromSpace();
}

void AHitmenPlayerCharacter::Input_JumpReleased()
{
	bJumpInputHeld = false;
	StopJumping();
	UpdateJetpackFromSpace();
}

bool AHitmenPlayerCharacter::HasMoveAbility(TSubclassOf<UHitmenAbility> AbilityClass) const
{
	const UHitmenAbility* Ability = AbilityComponent ? AbilityComponent->GetAbility(EHitmenAbilitySlot::Move) : nullptr;
	return Ability && AbilityClass && Ability->IsA(AbilityClass);
}

void AHitmenPlayerCharacter::UpdateJetpackFromSpace()
{
	// Space held in the air (a moment after the jump, so a jump stays a jump) thrusts; ledge grabs come first.
	const UHitmenCharacterMovementComponent* Movement = GetHitmenMovement();
	const bool bAirborne = Movement && Movement->IsFalling();
	const bool bBusy = Movement && (Movement->IsMantling() || Movement->IsHanging() || Movement->IsClimbing());
	const bool bWant = bJumpInputHeld && CanAct() && !bParachuting && bAirborne && !bBusy
		&& GetWorld()->GetTimeSeconds() - JumpInputPressTime >= JetpackSpaceHoldDelay
		&& HasMoveAbility(UHitmenAbility_Jetpack::StaticClass());
	if (bWant && !bJetpackFromSpace)
	{
		bJetpackFromSpace = true;
		AbilityComponent->PressSlot(EHitmenAbilitySlot::Move);
	}
	else if (!bJumpInputHeld && bJetpackFromSpace)
	{
		bJetpackFromSpace = false;
		AbilityComponent->ReleaseSlot(EHitmenAbilitySlot::Move);
	}
}

void AHitmenPlayerCharacter::Input_SprintTapped()
{
	// A tap of Shift dashes (E still works).
	CancelEmote();
	if (CanAct() && HasMoveAbility(UHitmenAbility_Dash::StaticClass()))
	{
		AbilityComponent->PressSlot(EHitmenAbilitySlot::Move);
		AbilityComponent->ReleaseSlot(EHitmenAbilitySlot::Move);
	}
}

void AHitmenPlayerCharacter::Input_CrouchChanged(bool bWantsCrouch)
{
	bWantsCrouchInput = bWantsCrouch;
	if (!bWantsCrouch)
	{
		// Released while popped up from cover: stays up after the aim.
		bPoppedUpFromCover = false;
	}
	if (bWantsCrouch)
	{
		Crouch();
	}
	else
	{
		UnCrouch();
	}
}

void AHitmenPlayerCharacter::Input_SprintChanged(bool bWantsSprint)
{
	bWantsSprintInput = bWantsSprint;
	if (UHitmenCharacterMovementComponent* Movement = GetHitmenMovement())
	{
		Movement->SetSprinting(bWantsSprint);
	}
}

void AHitmenPlayerCharacter::Input_FirePressed()
{
	CancelEmote();
	// A body in the arms: no weapon, no punch (put it down first).
	if (!CanAct() || BodyCarryComponent->IsCarrying())
	{
		return;
	}
	if (InventoryComponent->GetActiveWeapon())
	{
		InventoryComponent->StartFire();
	}
	else
	{
		MeleeComponent->Punch();
	}
}

void AHitmenPlayerCharacter::Input_FireReleased()
{
	InventoryComponent->StopFire();
}

void AHitmenPlayerCharacter::Input_AimChanged(bool bWantsAim)
{
	if (bWantsAim)
	{
		CancelEmote();
	}
	const bool bNewAim = bWantsAim && CanAct();
	if (bIsAiming != bNewAim)
	{
		bIsAiming = bNewAim;
		Server_SetAiming(bNewAim);
		Juice_OnAimChanged(bNewAim);
	}
	// Cover: aiming stands you up over it, letting go ducks you back down (crouch still held).
	if (bNewAim && bIsCrouched && CoverComponent->ShouldPopUpToAim())
	{
		bPoppedUpFromCover = true;
		UnCrouch();
	}
	else if (!bNewAim && bPoppedUpFromCover)
	{
		bPoppedUpFromCover = false;
		if (bWantsCrouchInput)
		{
			Crouch();
		}
	}
}

void AHitmenPlayerCharacter::Server_SetAiming_Implementation(bool bAim)
{
	bIsAiming = bAim;
}

void AHitmenPlayerCharacter::Server_SetClimbRelative_Implementation(bool bRelative)
{
	if (UHitmenCharacterMovementComponent* Movement = GetHitmenMovement())
	{
		Movement->SetClimbRelativeToCamera(bRelative);
	}
}

void AHitmenPlayerCharacter::Input_Interact()
{
	CancelEmote();
	if (!CanAct())
	{
		return;
	}
	// Zipline: the ride starts here at once (client prediction); the server starts the same ride.
	if (AHitmenZipline* Zipline = Cast<AHitmenZipline>(InteractionComponent->GetFocusedActor()))
	{
		if (UHitmenCharacterMovementComponent* Movement = GetHitmenMovement(); Movement && !HasAuthority())
		{
			const float RideDirection = Zipline->GetRideDirectionFrom(GetActorLocation());
			if (!FMath::IsNearlyZero(RideDirection))
			{
				Movement->StartZiplineRide(Zipline, RideDirection);
			}
		}
	}
	// F: stealth kill > interactable > drop body > throw the held weapon (while aiming).
	if (!InteractionComponent->TryInteract() && CanThrowHeldWeapon())
	{
		InventoryComponent->ThrowActive();
	}
}

bool AHitmenPlayerCharacter::CanThrowHeldWeapon() const
{
	return InventoryComponent && InventoryComponent->GetActiveWeapon() && (!bThrowRequiresAim || bIsAiming);
}

void AHitmenPlayerCharacter::Input_MoveAbilityPressed()
{
	CancelEmote();
	if (CanAct()) { AbilityComponent->PressSlot(EHitmenAbilitySlot::Move); }
}

void AHitmenPlayerCharacter::Input_MoveAbilityReleased()
{
	AbilityComponent->ReleaseSlot(EHitmenAbilitySlot::Move);
}

void AHitmenPlayerCharacter::Input_ManipulationAbilityPressed()
{
	CancelEmote();
	if (CanAct()) { AbilityComponent->PressSlot(EHitmenAbilitySlot::Manipulation); }
}

void AHitmenPlayerCharacter::Input_ManipulationAbilityReleased()
{
	AbilityComponent->ReleaseSlot(EHitmenAbilitySlot::Manipulation);
}

void AHitmenPlayerCharacter::Input_SwitchSlot(float Direction)
{
	CancelEmote();
	// Carrying: the wheel puts the body down (the other weapon then comes to hand).
	if (CanAct() && BodyCarryComponent->IsCarrying())
	{
		BodyCarryComponent->RequestDrop();
		return;
	}
	if (CanAct()) { InventoryComponent->CycleSlot(Direction); }
}

void AHitmenPlayerCharacter::Input_SightroomChanged(bool bActive)
{
	SightroomComponent->SetSightroomActive(bActive && !IsDead());
}

void AHitmenPlayerCharacter::Input_Emote(int32 EmoteIndex)
{
	// Only on your feet with free hands: not climbing, hanging, falling, riding or carrying a body.
	const UHitmenCharacterMovementComponent* Movement = GetHitmenMovement();
	const bool bBusy = (Movement && (Movement->IsClimbing() || Movement->IsHanging() || Movement->IsMantling() || Movement->IsFalling()
		|| Movement->MovementMode == MOVE_Custom)) || BodyCarryComponent->IsCarrying() || bParachuting;
	if (CanAct() && !bBusy) { EmoteComponent->PlayEmote(EmoteIndex); }
}

bool AHitmenPlayerCharacter::Input_IsEmoting() const
{
	return EmoteComponent && EmoteComponent->IsEmoting();
}

void AHitmenPlayerCharacter::Input_StopEmote()
{
	CancelEmote();
}

void AHitmenPlayerCharacter::CancelEmote()
{
	if (EmoteComponent && EmoteComponent->IsEmoting())
	{
		EmoteComponent->StopEmote();
	}
}

void AHitmenPlayerCharacter::HandleEmoteChanged(int32 EmoteIndex)
{
	if (!IsLocallyControlled() || bDeathCameraActive)
	{
		return;
	}
	const bool bWasEmoteView = bEmoteView;
	bEmoteView = EmoteIndex != INDEX_NONE;
	if (bEmoteView && !bWasEmoteView)
	{
		if (EmoteViewAlpha <= 0.f)
		{
			// The orbit starts in front of you, a little above, looking at you.
			EmoteOrbit = FRotator(EmoteCameraStartPitch, GetActorRotation().Yaw + EmoteCameraStartYaw, 0.f);
		}
		Input_AimChanged(false);
		FirstPersonCamera->ClearAdditiveOffset();
		FirstPersonCamera->bUsePawnControlRotation = false;
		FirstPersonCamera->SetFieldOfView(BaseFOV);
		FirstPersonMesh->SetVisibility(false, true);
		bArmsVisible = false;
		SetBodyVisibleToOwner(true);
		if (UHitmenUIEventSubsystem* UI = UHitmenUIEventSubsystem::GetFromPawn(this))
		{
			UI->SetTraversalHint(FText::GetEmpty());
		}
	}
	SetActorTickEnabled(true);
}

bool AHitmenPlayerCharacter::UpdateEmoteCamera(float DeltaSeconds)
{
	const float Step = DeltaSeconds / FMath::Max(EmoteCameraBlendTime, 0.01f);
	EmoteViewAlpha = FMath::Clamp(EmoteViewAlpha + (bEmoteView ? Step : -Step), 0.f, 1.f);
	if (!bEmoteView && EmoteViewAlpha <= 0.f)
	{
		// Back in the head: first person again (the arms come back with the next arms update).
		FirstPersonCamera->bUsePawnControlRotation = true;
		FirstPersonCamera->SetRelativeLocationAndRotation(FVector(0.f, 0.f, CurrentEyeHeight), FRotator::ZeroRotator);
		SetBodyVisibleToOwner(false);
		bArmsInitialised = false;
		return false;
	}
	const FVector Pivot = GetActorLocation() + FVector(0.f, 0.f, EmoteCameraPivotHeight);
	FVector Orbit = Pivot - EmoteOrbit.Vector() * EmoteCameraDistance;
	// Never through walls: pull in toward you.
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(HitmenEmoteCamera), false, this);
	if (GetWorld()->SweepSingleByChannel(Hit, Pivot, Orbit, FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(12.f), Params))
	{
		Orbit = Hit.Location;
	}
	const FVector Eye = GetCapsuleComponent()->GetComponentLocation() + FVector(0.f, 0.f, CurrentEyeHeight);
	const float Alpha = FMath::SmoothStep(0.f, 1.f, EmoteViewAlpha);
	const FQuat Rotation = FQuat::Slerp(GetControlRotation().Quaternion(), EmoteOrbit.Quaternion(), Alpha);
	FirstPersonCamera->SetWorldLocationAndRotation(FMath::Lerp(Eye, Orbit, Alpha), Rotation);
	return true;
}

void AHitmenPlayerCharacter::SetBodyVisibleToOwner(bool bVisible)
{
	// The body (and its cosmetics) is a first-person "world space representation", which the engine always hides
	// from its owner: a normal mesh while the owner should see it.
	GetMesh()->FirstPersonPrimitiveType = bVisible ? EFirstPersonPrimitiveType::None : EFirstPersonPrimitiveType::WorldSpaceRepresentation;
	GetMesh()->SetOwnerNoSee(!bVisible);
	GetMesh()->MarkRenderStateDirty();
	if (CosmeticComponent)
	{
		for (UPrimitiveComponent* Cosmetic : CosmeticComponent->GetCosmeticPrimitives())
		{
			Cosmetic->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::None;
			Cosmetic->SetOwnerNoSee(!bVisible);
			Cosmetic->MarkRenderStateDirty();
		}
	}
}

bool AHitmenPlayerCharacter::Input_IsCrouchWanted() const
{
	return bWantsCrouchInput;
}

bool AHitmenPlayerCharacter::Input_IsSprintWanted() const
{
	return bWantsSprintInput;
}

// ---------------------------------------------------------------------------------------------
// Status reactions
// ---------------------------------------------------------------------------------------------

void AHitmenPlayerCharacter::HandleStatusAdded(EHitmenStatusEffect Status, AActor* StatusInstigator)
{
	Super::HandleStatusAdded(Status, StatusInstigator);
	if (Status == EHitmenStatusEffect::Charmed && HasAuthority())
	{
		BeginCharm(StatusInstigator);
	}
	if (Status == EHitmenStatusEffect::Invisible)
	{
		ApplyInvisibilityVisuals(true);
	}
	if (Status == EHitmenStatusEffect::Stunned || Status == EHitmenStatusEffect::Asleep)
	{
		InventoryComponent->StopFire();
	}
}

void AHitmenPlayerCharacter::HandleStatusRemoved(EHitmenStatusEffect Status, AActor* StatusInstigator)
{
	Super::HandleStatusRemoved(Status, StatusInstigator);
	if (Status == EHitmenStatusEffect::Charmed && HasAuthority())
	{
		EndCharm();
	}
	if (Status == EHitmenStatusEffect::Invisible)
	{
		ApplyInvisibilityVisuals(false);
	}
}

void AHitmenPlayerCharacter::ApplyInvisibilityVisuals(bool bInvisible)
{
	// Default look: hidden for everyone but the owner; juice can replace with a shader.
	if (IsLocallyControlled())
	{
		return;
	}
	GetMesh()->SetVisibility(!bInvisible, true);
}

void AHitmenPlayerCharacter::BeginCharm(AActor* Charmer)
{
	if (!CharmedControllerClass || CharmedPreviousController || IsDead())
	{
		return;
	}
	CharmedPreviousController = GetController();
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AAIController* AI = GetWorld()->SpawnActor<AAIController>(CharmedControllerClass, GetActorTransform(), Params);
	if (!AI)
	{
		CharmedPreviousController = nullptr;
		return;
	}
	if (APlayerController* PC = Cast<APlayerController>(CharmedPreviousController))
	{
		PC->UnPossess();
		PC->SetViewTarget(this);
	}
	AI->Possess(this);
}

void AHitmenPlayerCharacter::EndCharm()
{
	AController* Previous = CharmedPreviousController;
	CharmedPreviousController = nullptr;
	if (!Previous)
	{
		return;
	}
	if (AAIController* AI = Cast<AAIController>(GetController()))
	{
		AI->UnPossess();
		AI->Destroy();
	}
	if (!IsDead())
	{
		Previous->Possess(this);
	}
}

void AHitmenPlayerCharacter::OnDamaged(float Damage, AActor* InstigatorActor, bool bHeadshot)
{
	Super::OnDamaged(Damage, InstigatorActor, bHeadshot);
	// A hit ends an emote.
	EmoteComponent->ServerStopEmote();
}

void AHitmenPlayerCharacter::HandleDeath(AActor* Killer, AActor* DamageCauser, bool bHeadshot)
{
	if (HasAuthority() && CharmedPreviousController)
	{
		EndCharm();
	}
	SightroomComponent->SetSightroomActive(false);
	InventoryComponent->StopFire();
	if (HasAuthority())
	{
		EmoteComponent->ServerStopEmote();
	}
	Super::HandleDeath(Killer, DamageCauser, bHeadshot);

	// The local view leaves the head and watches the body fall.
	if (IsLocallyControlled() && !bDeathCameraActive)
	{
		bDeathCameraActive = true;
		bEmoteView = false;
		EmoteViewAlpha = 0.f;
		DeathCameraYaw = GetControlRotation().Yaw;
		FirstPersonMesh->SetVisibility(false, true);
		// The death camera shows you falling.
		SetBodyVisibleToOwner(true);
		FirstPersonCamera->ClearAdditiveOffset();
		FirstPersonCamera->bUsePawnControlRotation = false;
		FirstPersonCamera->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
		SetActorTickEnabled(true);
		Juice_OnDeathCamera();
	}
}

// ---------------------------------------------------------------------------------------------
// Voice
// ---------------------------------------------------------------------------------------------

void AHitmenPlayerCharacter::SetupProximityVoice()
{
	const AHitmenGameState* GS = GetWorld()->GetGameState<AHitmenGameState>();
	APlayerState* PS = GetPlayerState();
	if (!GS || !GS->GetLobbySettings().bProximityChat || !PS || IsLocallyControlled() || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	// One talker per player state: a respawned body replaces the old one (a talker left attached
	// to a destroyed body crashed when that player spoke).
	ReleaseProximityVoice();
	UVOIPStatics::ResetPlayerVoiceTalker(PS);
	VoiceTalker = UVOIPTalker::CreateTalkerForPlayer(PS);
	if (VoiceTalker)
	{
		VoiceTalker->Settings.ComponentToAttachTo = GetRootComponent();
		// Proximity: the body's own falloff, else the project's (Project Settings -> Hitmen -> Watchers -> VoiceAttenuation).
		VoiceTalker->Settings.AttenuationSettings = VoiceAttenuation ? VoiceAttenuation.Get() : UHitmenGameSettings::Get()->VoiceAttenuation.LoadSynchronous();
	}
}

void AHitmenPlayerCharacter::ReleaseProximityVoice()
{
	if (VoiceTalker)
	{
		VoiceTalker->Settings.ComponentToAttachTo = nullptr;
		VoiceTalker->DestroyComponent();
		VoiceTalker = nullptr;
	}
}
