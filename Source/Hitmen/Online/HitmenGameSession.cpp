// Hitmen — game session: the server's side of the online room

#include "Online/HitmenGameSession.h"
#include "Hitmen.h"
#include "OnlineSubsystemUtils.h"
#include "Interfaces/OnlineSessionInterface.h"
#include "OnlineSessionSettings.h"
#include "GameFramework/PlayerController.h"

const FName AHitmenGameSession::PhaseKey(TEXT("HITMEN_PHASE"));

void AHitmenGameSession::RegisterPlayer(APlayerController* NewPlayer, const FUniqueNetIdRepl& UniqueId, bool bWasFromInvite)
{
	Super::RegisterPlayer(NewPlayer, UniqueId, bWasFromInvite);
	UE_LOG(LogHitmen, Log, TEXT("Session %s: %s joined."), *SessionName.ToString(), *GetNameSafe(NewPlayer));
}

void AHitmenGameSession::UnregisterPlayer(const APlayerController* ExitingPlayer)
{
	Super::UnregisterPlayer(ExitingPlayer);
	UE_LOG(LogHitmen, Log, TEXT("Session %s: %s left."), *SessionName.ToString(), *GetNameSafe(ExitingPlayer));
}

bool AHitmenGameSession::AtCapacity(bool bSpectator)
{
	// The room's size (set when it was created) caps the logins; without a room, the engine's MaxPlayers.
	const IOnlineSessionPtr Sessions = Online::GetSessionInterface(GetWorld());
	if (const FNamedOnlineSession* Room = Sessions.IsValid() ? Sessions->GetNamedSession(SessionName) : nullptr)
	{
		MaxPlayers = FMath::Max(1, Room->SessionSettings.NumPublicConnections);
	}
	return Super::AtCapacity(bSpectator);
}

void AHitmenGameSession::HandleMatchPhaseChanged(EHitmenMatchPhase Phase)
{
	const IOnlineSessionPtr Sessions = Online::GetSessionInterface(GetWorld());
	FNamedOnlineSession* Room = Sessions.IsValid() ? Sessions->GetNamedSession(SessionName) : nullptr;
	if (!Room)
	{
		return;
	}
	const UEnum* PhaseEnum = StaticEnum<EHitmenMatchPhase>();
	const FString PhaseName = PhaseEnum ? PhaseEnum->GetNameStringByValue(static_cast<int64>(Phase)) : FString();
	FString Current;
	if (Room->SessionSettings.Get(PhaseKey, Current) && Current == PhaseName)
	{
		return;
	}
	FOnlineSessionSettings Settings = Room->SessionSettings;
	Settings.Set(PhaseKey, PhaseName, EOnlineDataAdvertisementType::ViaOnlineServiceAndPing);
	Sessions->UpdateSession(SessionName, Settings, true);
	UE_LOG(LogHitmen, Log, TEXT("Session %s: phase %s."), *SessionName.ToString(), *PhaseName);
}
