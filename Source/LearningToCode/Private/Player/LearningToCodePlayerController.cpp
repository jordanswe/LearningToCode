// LearningToCodePlayerController.cpp

#include "Player/LearningToCodePlayerController.h"
#include "Engine/Engine.h"   // GEngine (the engine object, for on-screen debug text)

// Every RPC function is implemented with the _Implementation suffix;
// UnrealBuildTool generates the network-sending wrapper around it.
void ALearningToCodePlayerController::ClientShowMessage_Implementation(const FText& Message, float Duration)
{
	// This body now runs ON THE CLIENT that owns this controller.
	// AddOnScreenDebugMessage: key -1 = always a brand-new line,
	// Duration = seconds it stays on screen, then it fades.
	// (5.8 takes FColor — the 8-bit integer color — not FLinearColor.)
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, Duration, FColor::White, Message.ToString());
	}
}
