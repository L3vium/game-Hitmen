// Hitmen — replicated match state: teams, lobby settings, VIP, retrieval points, sonar, result

#pragma once

#include "CoreMinimal.h"
#include "World/Destruction/HitmenDestructionTypes.h"
#include "GameFramework/GameStateBase.h"
#include "Core/HitmenTypes.h"
#include "HitmenGameState.generated.h"

class AHitmenPlayerState;
class AHitmenCharacterBase;
class UHitmenMatchRules;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnHitmenGameStateEvent);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnHitmenMatchPhaseChanged, EHitmenMatchPhase, NewPhase);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnHitmenSonarPingEvent, const FHitmenSonarPing&, Ping);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnHitmenMatchResultEvent, const FHitmenMatchResult&, Result);

UCLASS()
class HITMEN_API AHitmenGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void AddPlayerState(APlayerState* PlayerState) override;
	virtual void RemovePlayerState(APlayerState* PlayerState) override;

	// ---- Events (bind in BeginPlay / NativeConstruct) ----
	/** Teams, players or lobby settings changed. */
	UPROPERTY(BlueprintAssignable, Category="Hitmen|Events")
	FOnHitmenGameStateEvent OnLobbyChanged;

	UPROPERTY(BlueprintAssignable, Category="Hitmen|Events")
	FOnHitmenMatchPhaseChanged OnMatchPhaseChanged;

	/** The VIP's body is being extracted at a retrieval point (the end cinematic starts). */
	UPROPERTY(BlueprintAssignable, Category="Hitmen|Match")
	FOnHitmenGameStateEvent OnExtractionStarted;

	/** VIP picked, killed, picked up, dropped or delivered. */
	UPROPERTY(BlueprintAssignable, Category="Hitmen|Events")
	FOnHitmenGameStateEvent OnVIPStateChanged;

	UPROPERTY(BlueprintAssignable, Category="Hitmen|Events")
	FOnHitmenGameStateEvent OnRetrievalPointsChanged;

	UPROPERTY(BlueprintAssignable, Category="Hitmen|Events")
	FOnHitmenSonarPingEvent OnSonarPing;

	UPROPERTY(BlueprintAssignable, Category="Hitmen|Events")
	FOnHitmenMatchResultEvent OnMatchEnded;

	// ---- Teams ----
	UFUNCTION(BlueprintPure, Category="Hitmen|Teams")
	const TArray<FHitmenTeam>& GetTeams() const { return Teams; }

	const FHitmenTeam* FindTeam(int32 TeamId) const;

	UFUNCTION(BlueprintPure, Category="Hitmen|Teams")
	TArray<AHitmenPlayerState*> GetPlayersInTeam(int32 TeamId) const;

	UFUNCTION(BlueprintPure, Category="Hitmen|Teams")
	TArray<AHitmenPlayerState*> GetPlayersWithoutTeam() const;

	UFUNCTION(BlueprintPure, Category="Hitmen|Teams")
	TArray<AHitmenPlayerState*> GetHitmenPlayers() const;

	/** Server only. Returns the new team id. */
	int32 CreateTeam(const FLinearColor& Color);
	void RemoveTeam(int32 TeamId);
	void SetTeamRole(int32 TeamId, EHitmenTeamRole NewRole);
	void SetTeams(const TArray<FHitmenTeam>& InTeams);

	// ---- Lobby ----
	UFUNCTION(BlueprintPure, Category="Hitmen|Lobby")
	const FHitmenLobbySettings& GetLobbySettings() const { return LobbySettings; }

	void SetLobbySettings(const FHitmenLobbySettings& InSettings);

	/** Join code of the room (shown on Create Room so the host can share it). */
	UFUNCTION(BlueprintPure, Category="Hitmen|Lobby")
	const FString& GetRoomCode() const { return RoomCode; }

	void SetRoomCode(const FString& InCode) { RoomCode = InCode; NotifyLobbyChanged(); }

	// ---- Match ----
	UFUNCTION(BlueprintPure, Category="Hitmen|Match")
	EHitmenMatchPhase GetMatchPhase() const { return MatchPhase; }

	void SetMatchPhase(EHitmenMatchPhase NewPhase);

	/** Server: starts (Seconds > 0) or clears a countdown shown by the UI (launch, intro). */
	void SetPhaseCountdown(float Seconds);

	/** Seconds left on the current countdown (0 = none). */
	UFUNCTION(BlueprintPure, Category="Hitmen|Match")
	float GetPhaseCountdownRemaining() const;

	UFUNCTION(BlueprintPure, Category="Hitmen|Match")
	AHitmenCharacterBase* GetVIP() const { return VIP; }

	UFUNCTION(BlueprintPure, Category="Hitmen|Match")
	bool IsVIPDead() const { return bVIPDead; }

	UFUNCTION(BlueprintPure, Category="Hitmen|Match")
	APawn* GetVIPCarrier() const { return VIPCarrier; }

	UFUNCTION(BlueprintPure, Category="Hitmen|Match")
	const TArray<AActor*>& GetActiveRetrievalPoints() const { return ActiveRetrievalPoints; }

	UFUNCTION(BlueprintPure, Category="Hitmen|Match")
	const FHitmenSonarPing& GetLastSonarPing() const { return SonarPing; }

	UFUNCTION(BlueprintPure, Category="Hitmen|Match")
	const FHitmenMatchResult& GetMatchResult() const { return MatchResult; }

	void SetVIP(AHitmenCharacterBase* InVIP);
	void SetVIPDead(bool bDead);
	void SetVIPCarrier(APawn* Carrier);
	void SetActiveRetrievalPoints(const TArray<AActor*>& Points);
	void SetSonarPing(const FHitmenSonarPing& Ping);
	void SetExtractionPoint(AActor* Point);

	UFUNCTION(BlueprintPure, Category="Hitmen|Match")
	AActor* GetExtractionPoint() const { return ExtractionPoint; }
	void SetMatchResult(const FHitmenMatchResult& Result);

	/** Debug grants allowed (gym, development builds) — mirrored for the client UI. */
	UFUNCTION(BlueprintPure, Category="Hitmen|Debug")
	bool AreDebugCommandsAllowed() const { return bDebugCommandsAllowed; }

	void SetDebugCommandsAllowed(bool bAllowed) { bDebugCommandsAllowed = bAllowed; }

	/** The rules in play, replicated so clients read the real ones (UHitmenGameEventSubsystem::GetRules). */
	const UHitmenMatchRules* GetMatchRules() const { return MatchRules; }
	void SetMatchRules(UHitmenMatchRules* Rules) { MatchRules = Rules; }

	/** Broadcast OnLobbyChanged locally (and to the UI event hub). */
	void NotifyLobbyChanged();

protected:
	UPROPERTY(ReplicatedUsing=OnRep_Lobby)
	TArray<FHitmenTeam> Teams;

	UPROPERTY(ReplicatedUsing=OnRep_Lobby)
	FHitmenLobbySettings LobbySettings;

	UPROPERTY(ReplicatedUsing=OnRep_Lobby)
	FString RoomCode;

	UPROPERTY(ReplicatedUsing=OnRep_MatchPhase)
	EHitmenMatchPhase MatchPhase = EHitmenMatchPhase::Lobby;

	UPROPERTY(ReplicatedUsing=OnRep_VIP)
	TObjectPtr<AHitmenCharacterBase> VIP;

	UPROPERTY(ReplicatedUsing=OnRep_VIP)
	bool bVIPDead = false;

	UPROPERTY(ReplicatedUsing=OnRep_VIP)
	TObjectPtr<APawn> VIPCarrier;

	UPROPERTY(ReplicatedUsing=OnRep_RetrievalPoints)
	TArray<TObjectPtr<AActor>> ActiveRetrievalPointsRep;

	/** Raw mirror of ActiveRetrievalPointsRep for BlueprintPure const-ref access. */
	UPROPERTY(Transient)
	TArray<AActor*> ActiveRetrievalPoints;

	UPROPERTY(ReplicatedUsing=OnRep_Sonar)
	FHitmenSonarPing SonarPing;

	UPROPERTY(ReplicatedUsing=OnRep_Extraction)
	TObjectPtr<AActor> ExtractionPoint;

	UPROPERTY(ReplicatedUsing=OnRep_MatchResult)
	FHitmenMatchResult MatchResult;

	UPROPERTY(Replicated)
	bool bDebugCommandsAllowed = false;

	UPROPERTY(Replicated)
	TObjectPtr<UHitmenMatchRules> MatchRules;

	/** Server world time when the countdown ends (0 = none). */
	UPROPERTY(Replicated)
	float PhaseCountdownEnd = 0.f;

	int32 NextTeamId = 0;

	UFUNCTION() void OnRep_Lobby();

	UPROPERTY(ReplicatedUsing=OnRep_Craters)
	TArray<FHitmenCrater> Craters;

	UFUNCTION() void OnRep_Craters();

	/** Craters already dug on this machine. */
	int32 AppliedCraters = 0;
	UFUNCTION() void OnRep_MatchPhase();

public:
	/** Every machine (BP_GameState): the match phase changed (lobby, intro, playing, ended...). */
	UFUNCTION(BlueprintImplementableEvent, Category="Hitmen|Juice")
	void Juice_OnMatchPhaseChanged(EHitmenMatchPhase NewPhase);

	/** Every machine (BP_GameState): someone died (kill feed sounds, stings). */
	UFUNCTION(BlueprintImplementableEvent, Category="Hitmen|Juice")
	void Juice_OnCharacterKilled(AHitmenCharacterBase* Victim, AActor* Killer, bool bHeadshot);

	/** Server: a crater is dug (replicated: every machine digs it, late joiners too). Refused past MaxCraters. */
	void AddCrater(const FHitmenCrater& Crater);

	const TArray<FHitmenCrater>& GetCraters() const { return Craters; }

	/** Server: Juice_OnCharacterKilled on every machine. */
	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_CharacterKilled(AHitmenCharacterBase* Victim, AActor* Killer, bool bHeadshot);

protected:
	UFUNCTION() void OnRep_VIP();
	UFUNCTION() void OnRep_RetrievalPoints();
	UFUNCTION() void OnRep_Sonar();
	UFUNCTION() void OnRep_Extraction();
	UFUNCTION() void OnRep_MatchResult();

	void ForEachLocalUI(TFunctionRef<void(class UHitmenUIEventSubsystem&)> Fn) const;
};
