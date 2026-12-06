// LearningToCodePlayerController.cpp

#include "Player/LearningToCodePlayerController.h"
#include "Engine/Engine.h"   // GEngine (the engine object, for on-screen debug text)

void ALearningToCodePlayerController::BeginPlay()
{
	Super::BeginPlay();

	// We may have arrived from the main menu, which runs "GameAndUI" input
	// with a visible mouse cursor. The game needs the plain game-only mode:
	// it hides the cursor AND re-captures the mouse, so the Turn/LookUp
	// (MouseX/MouseY) axes start producing deltas again.
	if (IsLocalPlayerController())
	{
		bShowMouseCursor = false;

		FInputModeGameOnly GameOnlyMode;
		SetInputMode(GameOnlyMode);
	}
}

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
