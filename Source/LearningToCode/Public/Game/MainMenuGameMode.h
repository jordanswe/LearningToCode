// MainMenuGameMode.h
// GameMode for the MainMenu map: no gameplay, no cubes — just a spectator
// camera and the menu UI. Set as this map's GameMode Override in its World
// Settings (the CreateMainMenuContent commandlet does that for you).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "MainMenuGameMode.generated.h"

UCLASS()
class AMainMenuGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AMainMenuGameMode();
};
