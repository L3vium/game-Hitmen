// Hitmen — base game mode

#include "Framework/HitmenGameModeBase.h"
#include "Framework/HitmenGameEventSubsystem.h"
#include "Online/HitmenGameSession.h"
#include "Framework/HitmenGameState.h"
#include "Framework/HitmenPlayerState.h"
#include "Framework/HitmenPlayerController.h"
#include "Framework/HitmenHUD.h"
#include "Core/HitmenGameSettings.h"
#include "Core/HitmenTeamLibrary.h"
#include "Data/HitmenMatchRules.h"
#include "Data/HitmenMapDefinition.h"
#include "Data/HitmenCatalog.h"
#include "Spectator/HitmenSpectatorPawn.h"

AHitmenGameModeBase::AHitmenGameModeBase()
{
	GameStateClass = AHitmenGameState::StaticClass();
	PlayerStateClass = AHitmenPlayerState::StaticClass();
	PlayerControllerClass = AHitmenPlayerController::StaticClass();
	HUDClass = AHitmenHUD::StaticClass();
	SpectatorClass = AHitmenSpectatorPawn::StaticClass();
	GameSessionClass = AHitmenGameSession::StaticClass();
	bUseSeamlessTravel = true;
}

void AHitmenGameModeBase::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	if (UHitmenGameEventSubsystem* Events = UHitmenGameEventSubsystem::Get(this))
	{
		BindGameEvents(*Events);
	}
}

void AHitmenGameModeBase::BindGameEvents(UHitmenGameEventSubsystem& Events)
{
	Events.DamagePolicy.BindUObject(this, &AHitmenGameModeBase::CanDamage);
	Events.OnCharacterKilled.AddUObject(this, &AHitmenGameModeBase::OnCharacterKilled);
}

void AHitmenGameModeBase::StartPlay()
{
	Super::StartPlay();
	// Clients read the rules from the game state (the map is known by now).
	if (AHitmenGameState* GS = GetGameState<AHitmenGameState>())
	{
		GS->SetMatchRules(GetRules());
		// The online room follows the match phase.
		if (AHitmenGameSession* Session = Cast<AHitmenGameSession>(GameSession))
		{
			GS->OnMatchPhaseChanged.AddUniqueDynamic(Session, &AHitmenGameSession::HandleMatchPhaseChanged);
			Session->HandleMatchPhaseChanged(GS->GetMatchPhase());
		}
	}
}

void AHitmenGameModeBase::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);
	EnsurePlayerName(NewPlayer ? NewPlayer->GetPlayerState<AHitmenPlayerState>() : nullptr);
}

void AHitmenGameModeBase::InitGameState()
{
	Super::InitGameState();
	if (AHitmenGameState* GS = GetGameState<AHitmenGameState>())
	{
		GS->SetDebugCommandsAllowed(AllowsDebugCommands());
	}
}

UHitmenMatchRules* AHitmenGameModeBase::GetRules() const
{
	if (CachedRules)
	{
		return CachedRules;
	}
	if (RulesOverride)
	{
		CachedRules = RulesOverride;
		return CachedRules;
	}
	const UHitmenGameSettings* Settings = UHitmenGameSettings::Get();
	if (const AHitmenGameState* GS = GetGameState<AHitmenGameState>())
	{
		if (const UHitmenMapDefinition* Map = Settings->LoadMap(GS->GetLobbySettings().MapIndex))
		{
			if (Map->RulesOverride)
			{
				CachedRules = Map->RulesOverride;
				return CachedRules;
			}
		}
	}
	CachedRules = Settings->LoadDefaultRules();
	if (!CachedRules)
	{
		// Never return null: fall back to code defaults.
		CachedRules = NewObject<UHitmenMatchRules>(const_cast<AHitmenGameModeBase*>(this));
	}
	return CachedRules;
}

bool AHitmenGameModeBase::AllowsDebugCommands() const
{
	switch (CheatAccess)
	{
	case EHitmenCheatAccess::Always:
		return true;
	case EHitmenCheatAccess::DevelopmentBuilds:
#if UE_BUILD_SHIPPING
		return UHitmenGameSettings::Get()->bAllowCheatsInShipping;
#else
		return true;
#endif
	default:
		return false;
	}
}

bool AHitmenGameModeBase::CanDamage(const AActor* DamageInstigator, const AActor* Victim) const
{
	if (!Victim)
	{
		return false;
	}
	if (!DamageInstigator || DamageInstigator == Victim)
	{
		return true;
	}
	return UHitmenTeamLibrary::AreHostile(DamageInstigator, Victim);
}

void AHitmenGameModeBase::OnCharacterKilled(AHitmenCharacterBase* Victim, AController* Killer, AActor* DamageCauser, bool bHeadshot)
{
	if (Killer)
	{
		if (AHitmenPlayerState* KillerPS = Killer->GetPlayerState<AHitmenPlayerState>())
		{
			KillerPS->AddKill();
		}
	}
	Juice_OnCharacterKilled(Victim, Killer, bHeadshot);
	// The game mode only exists on the server: the juice everyone sees and hears goes through the game state.
	if (AHitmenGameState* GS = GetGameState<AHitmenGameState>())
	{
		GS->Multicast_CharacterKilled(Victim, Killer ? Killer->GetPawn() : DamageCauser, bHeadshot);
	}
}

void AHitmenGameModeBase::EnsurePlayerName(AHitmenPlayerState* PlayerState) const
{
	if (!PlayerState || !PlayerState->GetPlayerName().IsEmpty())
	{
		return;
	}
	const UHitmenCatalog* Catalog = UHitmenGameSettings::Get()->LoadCatalog();
	PlayerState->SetPlayerName(Catalog ? Catalog->MakeRandomName() : FString::Printf(TEXT("Agent %d"), PlayerState->GetPlayerId()));
}
