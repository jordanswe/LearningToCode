// LearningToCodeGameInstance.h
// The game instance survives level changes, so it's the right home for the
// "host / join" session logic the main menu triggers. It uses the plain
// online subsystem (LAN sessions — no Epic account needed).
//
// Set as the project's GameInstanceClass in Config/DefaultEngine.ini.

#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "LearningToCodeGameInstance.generated.h"

class FOnlineSessionSearch;

// Simple status channel: the menu widget listens to this and shows the text.
// It keeps the UI completely decoupled from the session plumbing.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnMenuStatusChanged, const FString&, Status, bool, bBusy);

UCLASS()
class ULearningToCodeGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
	// Broadcast whenever the menu should update its status line.
	// bBusy = true means an operation is in flight (disable the buttons).
	UPROPERTY(BlueprintAssignable, Category = "Menu")
	FOnMenuStatusChanged OnMenuStatus;

	// Create a LAN session and open TestMap as a listen server.
	UFUNCTION(BlueprintCallable, Category = "Menu")
	void HostGame();

	// Scan the LAN for sessions and join the first one found.
	UFUNCTION(BlueprintCallable, Category = "Menu")
	void JoinGame();

private:
	// Our single session name (the host creates it; joiners reuse it locally).
	static const FName SessionName;

	// Holds the results of the LAN search while we join.
	TSharedPtr<FOnlineSessionSearch> SessionSearch;

	// Delegate handles so each callback can unbind itself when it fires.
	FDelegateHandle CreateSessionHandle;
	FDelegateHandle FindSessionsHandle;
	FDelegateHandle JoinSessionHandle;

	void OnCreateSessionComplete(bool bWasSuccessful);
	void OnFindSessionsComplete(bool bWasSuccessful);
	void OnJoinSessionComplete(FName InSessionName, bool bWasSuccessful);

	void SetStatus(const FString& Text, bool bBusy);
};
