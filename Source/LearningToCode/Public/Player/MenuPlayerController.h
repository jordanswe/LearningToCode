// MenuPlayerController.h
// PlayerController for the main menu map: shows the menu widget and the
// mouse cursor. The menu itself (WBP_MainMenu) is editable; this class just
// puts it on screen.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "MenuPlayerController.generated.h"

class UUserWidget;

UCLASS()
class AMenuPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AMenuPlayerController();

	// The menu UI. Defaults to the EDITABLE Widget Blueprint asset
	// (Content Browser → UI → WBP_MainMenu), falling back to the pure-C++
	// widget class if that asset is missing.
	UPROPERTY(EditDefaultsOnly, Category = "Menu")
	TSubclassOf<UUserWidget> MenuWidgetClass;

	virtual void BeginPlay() override;

private:
	UPROPERTY()
	TObjectPtr<UUserWidget> MenuWidget;
};
