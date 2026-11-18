// Hitmen — Goobyr: the Goobyr gun's critter. Fired one per shot, it lands, runs to the nearest enemy of whoever fired
// it, hops up to it, leaps on and clings to its body biting until shaken off, shot, or its time is up.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Core/HitmenTeamLibrary.h"
#include "Interaction/HitmenInteractable.h"
#include "HitmenGoobyr.generated.h"

class UStaticMeshComponent;
class UNiagaraSystem;

UENUM(BlueprintType)
enum class EHitmenGoobyrState : uint8
{
	/** Fired: flying on its lob. */
	Flying,
	/** On the ground, running to its prey (or waiting for one). */
	Seeking,
	/** Jumping at its prey. */
	Leaping,
	/** Hanging on its prey's body, biting. */
	Clinging,
	/** Shaken off: dazed for a moment before it hunts again. */
	Stunned,
	/** Gone (time up or killed): the puff plays, the body hides, the actor goes right after. */
	Vanishing
};

/** Where a clinging Goobyr hangs (replicated: every machine attaches it to the same bone). */
USTRUCT()
struct FHitmenGoobyrCling
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<AActor> Target;

	UPROPERTY()
	FName Bone;

	UPROPERTY()
	FVector_NetQuantize10 RelativeLocation = FVector::ZeroVector;

	UPROPERTY()
	FRotator RelativeRotation = FRotator::ZeroRotator;
};

UCLASS(Blueprintable)
class HITMEN_API AHitmenGoobyr : public ACharacter, public IHitmenTeamMember, public IHitmenInteractable
{
	GENERATED_BODY()

public:
	AHitmenGoobyr(const FObjectInitializer& ObjectInitializer);

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Landed(const FHitResult& Hit) override;
	virtual void NotifyHit(UPrimitiveComponent* MyComp, AActor* Other, UPrimitiveComponent* OtherComp, bool bSelfMoved,
		FVector HitLocation, FVector HitNormal, FVector NormalImpulse, const FHitResult& Hit) override;
	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server, right after spawning: whose side it fights for (the shooter) and the lob it flies on. */
	void Launch(AActor* InMaster, const FVector& Velocity);

	/** Its master's side: it bites their enemies, and guards may shoot it. */
	virtual int32 GetHitmenTeamId_Implementation() const override;

	UFUNCTION(BlueprintPure, Category="Hitmen|Goobyr")
	EHitmenGoobyrState GetGoobyrState() const { return State; }

	/** The body it clings to (null when not clinging). */
	UFUNCTION(BlueprintPure, Category="Hitmen|Goobyr")
	AActor* GetClingTarget() const { return State == EHitmenGoobyrState::Clinging ? Cling.Target.Get() : nullptr; }

	/** The first Goobyr clinging to this actor, if any. */
	static AHitmenGoobyr* FindClingingTo(const AActor* Victim);

	/** Server: thrown off its prey (it falls, dazed, then hunts again). */
	void ShakeOff(const FVector& AwayFrom);

	// IHitmenInteractable: F tears a clinging Goobyr off you (or off a teammate).
	virtual bool CanInteract_Implementation(AActor* Interactor) const override;
	virtual FText GetInteractionText_Implementation(AActor* Interactor) const override;
	virtual void Interact_Implementation(AActor* Interactor) override;

protected:
	// ---- Model (basic shapes; swap the meshes / materials in the Blueprint) ----
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Hitmen|Components")
	TObjectPtr<UStaticMeshComponent> Body;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Hitmen|Components")
	TObjectPtr<UStaticMeshComponent> Head;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Hitmen|Components")
	TObjectPtr<UStaticMeshComponent> EarLeft;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Hitmen|Components")
	TObjectPtr<UStaticMeshComponent> EarRight;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Hitmen|Components")
	TObjectPtr<UStaticMeshComponent> Tail;

	UPROPERTY(EditDefaultsOnly, Category="Hitmen|Goobyr|Look")
	FLinearColor FurColor = FLinearColor(0.78f, 0.52f, 0.28f);

	UPROPERTY(EditDefaultsOnly, Category="Hitmen|Goobyr|Look")
	FLinearColor BellyColor = FLinearColor(0.95f, 0.88f, 0.78f);

	// ---- Hunting ----
	/** Looks for enemies of its master this far. */
	UPROPERTY(EditDefaultsOnly, Category="Hitmen|Goobyr", meta=(ClampMin="0", Units="cm"))
	float SeekRadius = 2000.f;

	UPROPERTY(EditDefaultsOnly, Category="Hitmen|Goobyr", meta=(ClampMin="0", Units="cm/s"))
	float RunSpeed = 620.f;

	/** How often it thinks (picks its prey, moves, bites). */
	UPROPERTY(EditDefaultsOnly, Category="Hitmen|Goobyr", meta=(ClampMin="0.05", Units="s"))
	float ThinkInterval = 0.2f;

	/** It jumps at its prey from this close (and with a clear line). */
	UPROPERTY(EditDefaultsOnly, Category="Hitmen|Goobyr|Leap", meta=(ClampMin="0", Units="cm"))
	float LeapRange = 260.f;

	/** Arc of the leap (0 = straight, 1 = very high). */
	UPROPERTY(EditDefaultsOnly, Category="Hitmen|Goobyr|Leap", meta=(ClampMin="0.05", ClampMax="0.95"))
	float LeapArc = 0.35f;

	/** A leap that has not landed on its prey by then is over (it runs again). */
	UPROPERTY(EditDefaultsOnly, Category="Hitmen|Goobyr|Leap", meta=(ClampMin="0.1", Units="s"))
	float LeapTimeout = 1.2f;

	/** Climbing: with its prey higher than this and no path up, it hops toward it. */
	UPROPERTY(EditDefaultsOnly, Category="Hitmen|Goobyr|Climb", meta=(ClampMin="0", Units="cm"))
	float HopMinHeight = 60.f;

	/** It hops up to its prey only from this close (horizontally). */
	UPROPERTY(EditDefaultsOnly, Category="Hitmen|Goobyr|Climb", meta=(ClampMin="0", Units="cm"))
	float HopRange = 500.f;

	/** Arc of a hop. */
	UPROPERTY(EditDefaultsOnly, Category="Hitmen|Goobyr|Climb", meta=(ClampMin="0.05", ClampMax="0.95"))
	float HopArc = 0.6f;

	UPROPERTY(EditDefaultsOnly, Category="Hitmen|Goobyr|Climb", meta=(ClampMin="0", Units="s"))
	float HopCooldown = 0.9f;

	// ---- Clinging ----
	/** Bones it can hang on (the nearest existing one is picked). */
	UPROPERTY(EditDefaultsOnly, Category="Hitmen|Goobyr|Cling")
	TArray<FName> ClingBones = { TEXT("spine_03"), TEXT("head"), TEXT("upperarm_l"), TEXT("upperarm_r"), TEXT("thigh_l"), TEXT("thigh_r") };

	/** How far out of the bone it hangs (on the skin). */
	UPROPERTY(EditDefaultsOnly, Category="Hitmen|Goobyr|Cling", meta=(ClampMin="0", Units="cm"))
	float ClingSurfaceOffset = 14.f;

	UPROPERTY(EditDefaultsOnly, Category="Hitmen|Goobyr|Cling", meta=(ClampMin="0"))
	float BiteDamage = 12.f;

	UPROPERTY(EditDefaultsOnly, Category="Hitmen|Goobyr|Cling", meta=(ClampMin="0.05", Units="s"))
	float BiteInterval = 0.6f;

	/** A guard shakes it off after this long (random between X and Y). Players tear it off with F. */
	UPROPERTY(EditDefaultsOnly, Category="Hitmen|Goobyr|Cling")
	FVector2D NPCShakeOffTime = FVector2D(1.8f, 3.2f);

	/** Thrown off: this fast away from the body (and up). */
	UPROPERTY(EditDefaultsOnly, Category="Hitmen|Goobyr|Cling", meta=(ClampMin="0", Units="cm/s"))
	float ShakeOffSpeed = 450.f;

	/** Dazed this long after being shaken off. */
	UPROPERTY(EditDefaultsOnly, Category="Hitmen|Goobyr|Cling", meta=(ClampMin="0", Units="s"))
	float StunTime = 1.f;

	// ---- Life ----
	UPROPERTY(EditDefaultsOnly, Category="Hitmen|Goobyr", meta=(ClampMin="1"))
	float Health = 10.f;

	/** Seconds before it goes for good. */
	UPROPERTY(EditDefaultsOnly, Category="Hitmen|Goobyr", meta=(ClampMin="1", Units="s"))
	float Lifetime = 15.f;

	/** The puff when it goes (only then: nothing while it lives). */
	UPROPERTY(EditDefaultsOnly, Category="Hitmen|Goobyr|Juice")
	TObjectPtr<UNiagaraSystem> PuffFX;

	UPROPERTY(EditDefaultsOnly, Category="Hitmen|Goobyr|Juice", meta=(ClampMin="0"))
	float PuffScale = 0.35f;

	/** Random wait between two squeaks. */
	UPROPERTY(EditDefaultsOnly, Category="Hitmen|Goobyr|Juice")
	FVector2D SqueakInterval = FVector2D(0.8f, 2.2f);

	// ---- Juice (cosmetic, every machine) ----
	UFUNCTION(BlueprintImplementableEvent, Category="Hitmen|Juice")
	void Juice_OnLaunched();

	UFUNCTION(BlueprintImplementableEvent, Category="Hitmen|Juice")
	void Juice_OnLanded();

	UFUNCTION(BlueprintImplementableEvent, Category="Hitmen|Juice")
	void Juice_OnLeap();

	UFUNCTION(BlueprintImplementableEvent, Category="Hitmen|Juice")
	void Juice_OnLatched(AActor* Victim);

	UFUNCTION(BlueprintImplementableEvent, Category="Hitmen|Juice")
	void Juice_OnBite(FVector Location);

	UFUNCTION(BlueprintImplementableEvent, Category="Hitmen|Juice")
	void Juice_OnShakenOff();

	UFUNCTION(BlueprintImplementableEvent, Category="Hitmen|Juice")
	void Juice_OnVanished(FVector Location);

private:
	UPROPERTY(Replicated)
	TObjectPtr<AActor> Master;

	UPROPERTY(ReplicatedUsing=OnRep_State)
	EHitmenGoobyrState State = EHitmenGoobyrState::Flying;

	UPROPERTY(ReplicatedUsing=OnRep_Cling)
	FHitmenGoobyrCling Cling;

	UFUNCTION()
	void OnRep_State(EHitmenGoobyrState OldState);

	UFUNCTION()
	void OnRep_Cling();

	TWeakObjectPtr<AActor> Prey;
	float NextBite = 0.f;
	float NextHop = 0.f;
	float DamageTaken = 0.f;
	FTimerHandle ThinkTimer;
	FTimerHandle LeapTimer;
	FTimerHandle StateTimer;
	FTimerHandle SqueakTimer;

	void SetState(EHitmenGoobyrState NewState);
	/** Every machine: the cosmetic side of a state change (juice, visibility, movement mode). */
	void ApplyState(EHitmenGoobyrState OldState);
	/** Every machine: hang on (or let go of) the replicated cling spot. */
	void ApplyCling();

	void Think();
	void CheckLeap();
	bool IsValidPrey(const AActor* Candidate) const;
	AActor* FindPrey() const;
	bool LeapAt(AActor* Target);
	bool HopToward(const AActor* Target);
	void Latch(AActor* Target);
	void Detach();
	void Bite(AActor* Target);
	void ScheduleSqueak();
	void Squeak();
	void Vanish();
	void PlayPuff(const FVector& Location) const;
	void SetCollisionForCling(bool bClinging);

	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_Bite(FVector_NetQuantize Location);
};
