// Hitmen — base game mode: default classes, rules access, damage policy

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Core/HitmenTypes.h"
#include "HitmenGameModeBase.generated.h"

class UHitmenMatchRules;
class AHitmenCharacterBase;
class AHitmenPlayerState;
class UHitmenGameEventSubsystem;

UCLASS(Abstract)
class HITMEN_API AHitmenGameModeBase : public AGameModeBase
{
	GENERATED_BODY()

public:
	AHitmenGameModeBase();

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual void InitGameState() override;
	virtual void StartPlay() override;

	/** Rules for the current map (map override or project default). */
	UFUNCTION(BlueprintPure, Category="Hitmen|Rules")
	UHitmenMatchRules* GetRules() const;

	/** Cheats / debug grants: the cheat panel (F1-F9, revive), the pause menu's debug tools (any weapon, ability,
	 *  keycard), the debug console commands. From CheatAccess (and bAllowCheatsInShipping). */
	UFUNCTION(BlueprintPure, Category="Hitmen|Debug")
	virtual bool AllowsDebugCommands() const;

	/** Where this game mode allows cheats: Never, DevelopmentBuilds (default: Development / editor builds, never
	 *  Shipping), Always (Shipping too: the gym). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hitmen|Debug")
	EHitmenCheatAccess CheatAccess = EHitmenCheatAccess::DevelopmentBuilds;

	/** Friendly-fire policy. Self damage from explosions is allowed. */
	UFUNCTION(BlueprintPure, Category="Hitmen|Damage")
	virtual bool CanDamage(const AActor* DamageInstigator, const AActor* Victim) const;

	/** A character died (server; bound to UHitmenGameEventSubsystem::OnCharacterKilled). */
	virtual void OnCharacterKilled(AHitmenCharacterBase* Victim, AController* Killer, AActor* DamageCauser, bool bHeadshot);

	/** Gives a joining player a name if the client has not sent one yet. */
	void EnsurePlayerName(AHitmenPlayerState* PlayerState) const;

protected:
	/** Listens to the game events gameplay broadcasts (kills; the match adds the VIP's) and sets the damage policy. */
	virtual void BindGameEvents(UHitmenGameEventSubsystem& Events);

	/** Rules asset used when neither the map nor the project settings provide one. */
	UPROPERTY(EditDefaultsOnly, Category="Hitmen|Rules")
	TObjectPtr<UHitmenMatchRules> RulesOverride;

	UPROPERTY(Transient)
	mutable TObjectPtr<UHitmenMatchRules> CachedRules;

	/** Juice hook: a character died (server). */
	UFUNCTION(BlueprintImplementableEvent, Category="Hitmen|Juice")
	void Juice_OnCharacterKilled(AHitmenCharacterBase* Victim, AController* Killer, bool bHeadshot);
};
