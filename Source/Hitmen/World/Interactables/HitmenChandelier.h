// Hitmen — chandelier: shoot its rope and it falls on whoever stands under it

#pragma once

#include "CoreMinimal.h"
#include "Interaction/HitmenInteractableBase.h"
#include "Core/HitmenInterfaces.h"
#include "HitmenChandelier.generated.h"

class UCapsuleComponent;
class UPointLightComponent;
class UNiagaraSystem;
class USoundBase;

/**
 * A chandelier hanging from the ceiling on a rope (the actor sits at the ceiling hook). Shoot the rope (its hitbox is
 * wider than the rope, RopeHitRadius) or set off a blast near it and it falls: everyone under it when it lands
 * (CrushRadius) takes CrushDamage from whoever cut it, and the crash is heard (CrashNoiseRadius). The cut and the fall
 * replay the same way on every machine from a replicated start time; late joiners find it on the floor.
 * Meshes, light and juice are set in the BP child (BP_Chandelier): Mesh is the chandelier (its pivot where the rope
 * ties on), Rope a 100 cm tall mesh stretched to RopeLength.
 */
UCLASS(Blueprintable)
class HITMEN_API AHitmenChandelier : public AHitmenInteractableBase, public IHitmenExplosionReceiver
{
	GENERATED_BODY()

public:
	AHitmenChandelier();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual float TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;
	virtual void ReceiveExplosion_Implementation(const FVector& Origin, float Radius, AActor* InstigatorActor) override;
	virtual bool CanInteract_Implementation(AActor* Interactor) const override { return false; }

	/** Server: cuts the rope (credited to InstigatorController). */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Hitmen|Chandelier")
	void CutRope(AController* InstigatorController);

	UFUNCTION(BlueprintPure, Category="Hitmen|Chandelier")
	bool IsFallen() const { return bCut; }

protected:
	/** Where the chandelier hangs (RopeLength under the hook); Mesh and Light follow it down. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Hitmen|Components")
	TObjectPtr<USceneComponent> Hanger;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Hitmen|Components")
	TObjectPtr<UStaticMeshComponent> Rope;

	/** What bullets hit: the rope, made wider so it can be aimed at. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Hitmen|Components")
	TObjectPtr<UCapsuleComponent> RopeHitbox;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Hitmen|Components")
	TObjectPtr<UPointLightComponent> Light;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hitmen|Chandelier", meta=(ClampMin="20", Units="cm"))
	float RopeLength = 120.f;

	/** Radius of the rope's hitbox (bullets, arrows). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hitmen|Chandelier", meta=(ClampMin="1", Units="cm"))
	float RopeHitRadius = 9.f;

	/** Damage a hit on the rope must deal to cut it (0: any hit). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hitmen|Chandelier", meta=(ClampMin="0"))
	float RopeHealth = 0.f;

	/** A blast this close to the rope cuts it too. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hitmen|Chandelier")
	bool bCutByExplosions = true;

	/** Everyone within this radius of where it lands (and up to CrushHeight above the floor) is hit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hitmen|Chandelier", meta=(ClampMin="0", Units="cm"))
	float CrushRadius = 110.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hitmen|Chandelier", meta=(ClampMin="0", Units="cm"))
	float CrushHeight = 200.f;

	/** Lethal by default. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hitmen|Chandelier", meta=(ClampMin="0"))
	float CrushDamage = 500.f;

	/** Gravity while it falls (cm/s2). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hitmen|Chandelier", meta=(ClampMin="100"))
	float FallGravity = 980.f;

	/** The snap is heard close by, the crash far (guards come to look). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hitmen|Chandelier", meta=(ClampMin="0", Units="cm"))
	float SnapNoiseRadius = 700.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hitmen|Chandelier", meta=(ClampMin="0", Units="cm"))
	float CrashNoiseRadius = 2500.f;

	/** Its light goes out when it hits the floor. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hitmen|Chandelier")
	bool bLightOutOnCrash = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hitmen|Chandelier|Juice")
	TObjectPtr<USoundBase> SnapSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hitmen|Chandelier|Juice")
	TObjectPtr<USoundBase> CrashSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hitmen|Chandelier|Juice")
	TObjectPtr<UNiagaraSystem> SnapEffect;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hitmen|Chandelier|Juice")
	TObjectPtr<UNiagaraSystem> CrashEffect;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hitmen|Chandelier|Juice", meta=(ClampMin="0"))
	float CrashEffectScale = 1.f;

	/** Camera shake for players near the crash. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hitmen|Chandelier|Juice", meta=(ClampMin="0"))
	float CrashShake = 1.2f;

	/** Juice: the rope snapped (every machine). */
	UFUNCTION(BlueprintImplementableEvent, Category="Hitmen|Juice")
	void Juice_OnRopeCut();

	/** Juice: it hit the floor (every machine; not replayed for late joiners). */
	UFUNCTION(BlueprintImplementableEvent, Category="Hitmen|Juice")
	void Juice_OnCrashed();

private:
	/** Replicated fall: cut, when (server time) and how far it drops. */
	UPROPERTY(ReplicatedUsing=OnRep_Cut)
	bool bCut = false;

	UPROPERTY(Replicated)
	float CutTime = 0.f;

	UPROPERTY(Replicated)
	float FallDistance = 0.f;

	UPROPERTY(Transient)
	TObjectPtr<AController> CutBy;

	float RopeDamage = 0.f;
	bool bLanded = false;
	bool bJuiceCut = false;

	UFUNCTION()
	void OnRep_Cut();

	/** Lays the rope, its hitbox and the hanger out for RopeLength. */
	void LayOut();
	float GetServerTime() const;
	/** Every machine: starts the local fall (juice unless it happened long ago). */
	void BeginFall();
	void Land(bool bWithJuice);
	/** Server: hits everyone under it. */
	void Crush();
};
