// LearningToCodePlayerController.h
// One PlayerController exists per human player: on the server AND on that
// player's own client. That makes it the perfect place for "show this on
// MY screen" Client RPCs — the server calls the function, Unreal ships it
// over the network to exactly one player.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "LearningToCodePlayerController.generated.h"

UCLASS()
class LEARNINGTOCODE_API ALearningToCodePlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;

	// A "Client" RPC: the function body ALWAYS runs on the client machine.
	// When the server calls it, Unreal serializes the arguments and sends
	// them to the client that owns this controller. "Reliable" = the
	// network layer guarantees it arrives (a lost packet is resent).
	//
	// NOTE: UE 5.8 removed the old ClientReceiveString/ClientPrintString
	// helpers from APlayerController, so we roll our own.
	UFUNCTION(Client, Reliable)
	void ClientShowMessage(const FText& Message, float Duration);
};
