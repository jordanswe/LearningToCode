// MainMenuGameMode.cpp

#include "Game/MainMenuGameMode.h"
#include "Player/MenuPlayerController.h"
#include "GameFramework/SpectatorPawn.h"

AMainMenuGameMode::AMainMenuGameMode()
{
	// No gameplay pawn — a spectator camera is enough to look around the
	// map while the menu is up.
	DefaultPawnClass = ASpectatorPawn::StaticClass();
	PlayerControllerClass = AMenuPlayerController::StaticClass();
}
