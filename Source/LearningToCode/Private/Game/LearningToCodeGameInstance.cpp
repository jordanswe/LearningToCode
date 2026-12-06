// LearningToCodeGameInstance.cpp

#include "Game/LearningToCodeGameInstance.h"

#include "Online.h"                                // IOnlineSubsystem umbrella
#include "Containers/Ticker.h"                     // FTSTicker (defer level loads)
#include "Interfaces/OnlineSessionInterface.h"     // IOnlineSession
#include "OnlineSessionSettings.h"                 // FOnlineSessionSettings / FOnlineSessionSearch
#include "Kismet/GameplayStatics.h"                // OpenLevel

const FName ULearningToCodeGameInstance::SessionName(TEXT("LearningToCode"));

// Small helper: grab the session interface from whichever online subsystem
// is active. With the default (NULL) subsystem this gives plain LAN play.
static IOnlineSessionPtr GetSessionInterface()
{
	IOnlineSubsystem* Online = IOnlineSubsystem::Get();
	return Online ? Online->GetSessionInterface() : IOnlineSessionPtr();
}

//=====================================================================================
// HOST
//=====================================================================================

void ULearningToCodeGameInstance::HostGame()
{
	IOnlineSessionPtr Sessions = GetSessionInterface();
	if (!Sessions.IsValid())
	{
		SetStatus(TEXT("No online subsystem available"), false);
		return;
	}

	SetStatus(TEXT("Hosting..."), true);

	FOnlineSessionSettings Settings;
	Settings.NumPublicConnections = 4;        // room for 4 players
	Settings.bShouldAdvertise = true;         // discoverable by LAN search
	Settings.bIsLANMatch = true;              // local network, no accounts
	Settings.bUsesPresence = false;
	Settings.bAllowJoinInProgress = true;     // join while the game runs

	CreateSessionHandle = Sessions->AddOnCreateSessionCompleteDelegate_Handle(
		FOnCreateSessionCompleteDelegate::CreateLambda(
			[this](FName /*InSessionName*/, bool bWasSuccessful)
			{
				OnCreateSessionComplete(bWasSuccessful);
			}));

	Sessions->CreateSession(0 /*first local user*/, SessionName, Settings);
}

void ULearningToCodeGameInstance::OnCreateSessionComplete(bool bWasSuccessful)
{
	if (IOnlineSessionPtr Sessions = GetSessionInterface())
	{
		Sessions->ClearOnCreateSessionCompleteDelegate_Handle(CreateSessionHandle);
	}
	CreateSessionHandle.Reset();

	if (!bWasSuccessful)
	{
		SetStatus(TEXT("Could not create the session"), false);
		return;
	}

	// IMPORTANT: LAN session creation completes SYNCHRONOUSLY — we are still
	// inside the button's mouse-up event here. Loading a level right now
	// would destroy the menu's Slate widgets mid-click (crash), so defer the
	// load to the next engine tick, when the click has fully finished.
	//
	// The "listen" option turns this into a listen server. TestMap then runs
	// LearningToCodeGameMode (the project default), which spawns the cubes.
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda(
		[this](float) -> bool
		{
			UGameplayStatics::OpenLevel(this, TEXT("TestMap"), true, TEXT("listen"));
			return false; // run once
		}));
}

//=====================================================================================
// JOIN
//=====================================================================================

void ULearningToCodeGameInstance::JoinGame()
{
	IOnlineSessionPtr Sessions = GetSessionInterface();
	if (!Sessions.IsValid())
	{
		SetStatus(TEXT("No online subsystem available"), false);
		return;
	}

	SetStatus(TEXT("Searching the LAN..."), true);

	SessionSearch = MakeShared<FOnlineSessionSearch>();
	SessionSearch->bIsLanQuery = true;    // broadcast on the local network
	SessionSearch->MaxSearchResults = 20;

	FindSessionsHandle = Sessions->AddOnFindSessionsCompleteDelegate_Handle(
		FOnFindSessionsCompleteDelegate::CreateLambda(
			[this](bool bWasSuccessful)
			{
				OnFindSessionsComplete(bWasSuccessful);
			}));

	Sessions->FindSessions(0, SessionSearch.ToSharedRef());
}

void ULearningToCodeGameInstance::OnFindSessionsComplete(bool bWasSuccessful)
{
	IOnlineSessionPtr Sessions = GetSessionInterface();
	if (Sessions.IsValid())
	{
		Sessions->ClearOnFindSessionsCompleteDelegate_Handle(FindSessionsHandle);
	}
	FindSessionsHandle.Reset();

	if (!bWasSuccessful || !SessionSearch.IsValid() || SessionSearch->SearchResults.Num() == 0)
	{
		SetStatus(TEXT("No sessions found on the LAN"), false);
		return;
	}

	// Join the first session we found (usually the only one).
	JoinSessionHandle = Sessions->AddOnJoinSessionCompleteDelegate_Handle(
		FOnJoinSessionCompleteDelegate::CreateLambda(
			[this](FName InSessionName, EOnJoinSessionCompleteResult::Type Result)
			{
				OnJoinSessionComplete(InSessionName, Result == EOnJoinSessionCompleteResult::Success);
			}));

	Sessions->JoinSession(0, SessionName, SessionSearch->SearchResults[0]);
}

void ULearningToCodeGameInstance::OnJoinSessionComplete(FName InSessionName, bool bWasSuccessful)
{
	IOnlineSessionPtr Sessions = GetSessionInterface();
	if (Sessions.IsValid())
	{
		Sessions->ClearOnJoinSessionCompleteDelegate_Handle(JoinSessionHandle);
	}
	JoinSessionHandle.Reset();

	// Ask the session for the host's "ip:port" so we can connect to it.
	FString ConnectInfo;
	if (!bWasSuccessful || !Sessions.IsValid() ||
		!Sessions->GetResolvedConnectString(InSessionName, ConnectInfo, NAME_GamePort))
	{
		SetStatus(TEXT("Could not join the session"), false);
		return;
	}

	// Travel to the host — the server decides which map we load.
	// (Deferred for the same reason as HostGame: don't change the world
	// while Slate is still processing the button click.)
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda(
		[this, ConnectInfo](float) -> bool
		{
			if (APlayerController* PC = GetFirstLocalPlayerController())
			{
				PC->ClientTravel(ConnectInfo, TRAVEL_Absolute);
			}
			return false; // run once
		}));
}

//=====================================================================================

void ULearningToCodeGameInstance::SetStatus(const FString& Text, bool bBusy)
{
	OnMenuStatus.Broadcast(Text, bBusy);
}
