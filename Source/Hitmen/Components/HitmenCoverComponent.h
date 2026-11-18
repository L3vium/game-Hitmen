// Hitmen — player cover: crouched behind low cover you are hidden and out of the line of fire; aiming pops you over it

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HitmenCoverComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnHitmenCoverChanged, bool, bInCover);

/**
 * Knows when its (locally controlled) character crouches behind low cover: a wall of about cover height within reach
 * that is open just above. Runs on a timer only while crouched (no Tick). Hiding itself is geometry: a crouched body
 * fits under the cover metric, so sight and shots are stopped by the cover. While in cover, aiming stands the
 * character up to shoot over it (bAimPopsOverCover); letting go of the aim ducks back if crouch is still held.
 */
UCLASS(ClassGroup=(Hitmen), meta=(BlueprintSpawnableComponent))
class HITMEN_API UHitmenCoverComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHitmenCoverComponent();

	/** The owner crouched or stood up (called by the character). */
	void SetCrouched(bool bCrouched);

	/** Crouched behind low cover right now (local player). */
	UFUNCTION(BlueprintPure, Category="Hitmen|Cover")
	bool IsInLowCover() const { return bInCover; }

	/** Aiming from cover stands the character up (it ducks back when the aim is let go). */
	bool ShouldPopUpToAim() const { return bAimPopsOverCover && bInCover; }

	UPROPERTY(BlueprintAssignable, Category="Hitmen|Cover")
	FOnHitmenCoverChanged OnCoverChanged;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(EditDefaultsOnly, Category="Hitmen|Cover", meta=(ClampMin="0.05", Units="s"))
	float CheckInterval = 0.15f;

	/** Cover counts when its face is this close to the body (cm out from the capsule). */
	UPROPERTY(EditDefaultsOnly, Category="Hitmen|Cover", meta=(ClampMin="10", Units="cm"))
	float ProbeDistance = 80.f;

	/** Above the feet: blocked here (the cover is in front of the crouched body)... */
	UPROPERTY(EditDefaultsOnly, Category="Hitmen|Cover", meta=(ClampMin="0", Units="cm"))
	float LowProbeHeight = 90.f;

	/** ...and open here (it is low cover, not a wall). */
	UPROPERTY(EditDefaultsOnly, Category="Hitmen|Cover", meta=(ClampMin="0", Units="cm"))
	float HighProbeHeight = 160.f;

	/** Directions probed around the body (8 = every 45 degrees). */
	UPROPERTY(EditDefaultsOnly, Category="Hitmen|Cover", meta=(ClampMin="1", ClampMax="16"))
	int32 ProbeDirections = 8;

	UPROPERTY(EditDefaultsOnly, Category="Hitmen|Cover")
	bool bAimPopsOverCover = true;

	UFUNCTION(BlueprintImplementableEvent, Category="Hitmen|Juice")
	void Juice_OnEnteredCover();

	UFUNCTION(BlueprintImplementableEvent, Category="Hitmen|Juice")
	void Juice_OnLeftCover();

private:
	void Check();
	void SetInCover(bool bNewInCover);

	bool bInCover = false;
	FTimerHandle CheckTimer;
};
