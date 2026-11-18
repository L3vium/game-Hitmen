// Hitmen — game events: gameplay broadcasts what happens, the game mode listens

#include "Framework/HitmenGameEventSubsystem.h"
#include "Framework/HitmenGameModeBase.h"
#include "Framework/HitmenGameState.h"
#include "Data/HitmenMatchRules.h"
#include "Engine/World.h"

UHitmenGameEventSubsystem* UHitmenGameEventSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UHitmenGameEventSubsystem>() : nullptr;
}

bool UHitmenGameEventSubsystem::CanDamage(const UObject* WorldContext, const AActor* DamageInstigator, const AActor* Victim)
{
	const UHitmenGameEventSubsystem* Events = Get(WorldContext);
	return !Events || !Events->DamagePolicy.IsBound() || Events->DamagePolicy.Execute(DamageInstigator, Victim);
}

const UHitmenMatchRules& UHitmenGameEventSubsystem::GetRules(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	// The server's rules come from its game mode (the map's override or the project's); clients read the game state.
	if (const AHitmenGameModeBase* GM = World ? World->GetAuthGameMode<AHitmenGameModeBase>() : nullptr)
	{
		if (const UHitmenMatchRules* Rules = GM->GetRules())
		{
			return *Rules;
		}
	}
	if (const AHitmenGameState* GS = World ? World->GetGameState<AHitmenGameState>() : nullptr)
	{
		if (const UHitmenMatchRules* Rules = GS->GetMatchRules())
		{
			return *Rules;
		}
	}
	return *GetDefault<UHitmenMatchRules>();
}
