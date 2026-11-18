// Hitmen — game events: gameplay broadcasts what happens, the game mode listens (gameplay never calls a game mode)

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "HitmenGameEventSubsystem.generated.h"

class AHitmenCharacterBase;
class AHitmenRetrievalPoint;
class UHitmenMatchRules;

/**
 * The seam between gameplay and the rules of the game. Characters, carriers, retrieval points and vehicles broadcast
 * their events here; the game mode binds them when the game starts (AHitmenGameModeBase::BindGameEvents) and sets the
 * damage policy. Rules are read here too: the game mode's on the server, the game state's replicated copy on clients.
 * The events fire on the server only.
 */
UCLASS()
class HITMEN_API UHitmenGameEventSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UHitmenGameEventSubsystem* Get(const UObject* WorldContext);

	DECLARE_MULTICAST_DELEGATE_FourParams(FOnCharacterKilled, AHitmenCharacterBase* /*Victim*/, AController* /*Killer*/, AActor* /*DamageCauser*/, bool /*bHeadshot*/);
	DECLARE_MULTICAST_DELEGATE_TwoParams(FOnVIPDelivered, APawn* /*Carrier*/, AHitmenRetrievalPoint* /*Point*/);
	DECLARE_MULTICAST_DELEGATE_OneParam(FOnVIPCarrierChanged, APawn* /*NewCarrier: null when dropped*/);
	DECLARE_DELEGATE_RetVal_TwoParams(bool, FDamagePolicy, const AActor* /*DamageInstigator*/, const AActor* /*Victim*/);

	/** A character died. */
	FOnCharacterKilled OnCharacterKilled;

	/** A player carrying the VIP body reached an active retrieval point. */
	FOnVIPDelivered OnVIPDelivered;

	/** The VIP body was picked up or dropped. */
	FOnVIPCarrierChanged OnVIPCarrierChanged;

	/** Friendly fire and the like (set by the game mode; everything can be damaged without one). */
	FDamagePolicy DamagePolicy;

	/** Whether this instigator may damage this victim (the game mode's policy). */
	static bool CanDamage(const UObject* WorldContext, const AActor* DamageInstigator, const AActor* Victim);

	/** The rules in play: the game mode's on the server, the game state's copy on clients, else the code defaults. */
	static const UHitmenMatchRules& GetRules(const UObject* WorldContext);
};
