// MenuPlayerController.cpp

#include "Player/MenuPlayerController.h"
#include "Blueprint/UserWidget.h"
#include "UI/MainMenuWidget.h"
#include "UObject/ConstructorHelpers.h"

AMenuPlayerController::AMenuPlayerController()
{
	// The menu is clicked with the mouse.
	bShowMouseCursor = true;

	// Default menu widget: the editable WBP_MainMenu asset, with a C++
	// fallback so a brand-new project still shows a working menu.
	static ConstructorHelpers::FObjectFinder<UClass> MenuBP(TEXT("WidgetBlueprint'/Game/UI/WBP_MainMenu.WBP_MainMenu_C'"));
	MenuWidgetClass = MenuBP.Succeeded() ? static_cast<UClass*>(MenuBP.Object) : UMainMenuWidget::StaticClass();
}

void AMenuPlayerController::BeginPlay()
{
	Super::BeginPlay();

	// Only the local player gets the menu UI (widgets are local anyway,
	// but this keeps it explicit).
	if (!IsLocalPlayerController())
	{
		return;
	}

	if (MenuWidgetClass)
	{
		MenuWidget = CreateWidget<UUserWidget>(this, MenuWidgetClass);
		if (MenuWidget)
		{
			MenuWidget->AddToViewport(10);
		}
	}

	// Mouse clicks the menu; the spectator camera still works underneath.
	FInputModeGameAndUI Mode;
	Mode.SetHideCursorDuringCapture(false);
	SetInputMode(Mode);
}
