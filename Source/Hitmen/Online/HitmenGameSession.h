// Hitmen — game session: the server's side of the online room (players register in it, its size caps logins, it
// advertises the match phase)

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameSession.h"
#include "Core/HitmenTypes.h"
#include "HitmenGameSession.generated.h"

/**
 * Every Hitmen game mode uses it (GameSessionClass). Players register with the room UHitmenSessionSubsystem created
 * (presence, the room's player count), logins stop once the room is full (its NumPublicConnections), and the match
 * phase (lobby, playing, ended) is written into the room's settings so the room browser can show it (PhaseKey).
 */
UCLASS()
class HITMEN_API AHitmenGameSession : public AGameSession
{
	GENERATED_BODY()

public:
	/** Room setting holding the match phase ("Lobby", "Playing", ...). */
	static const FName PhaseKey;

	virtual void RegisterPlayer(APlayerController* NewPlayer, const FUniqueNetIdRepl& UniqueId, bool bWasFromInvite) override;
	virtual void UnregisterPlayer(const APlayerController* ExitingPlayer) override;
	virtual bool AtCapacity(bool bSpectator) override;

	/** Server: the room follows the match phase (bound to the game state by the game mode). */
	UFUNCTION()
	void HandleMatchPhaseChanged(EHitmenMatchPhase Phase);
};
