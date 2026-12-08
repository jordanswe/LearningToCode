// MainMenuWidget.h
// The main menu UI. Its designer tree lives in WBP_MainMenu (double-click
// to restyle); this C++ class wires the buttons to the GameInstance's
// host/join logic and shows session status.
//
// The designer widgets must be NAMED exactly like the members below —
// BindWidgetOptional binds them by name.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "MainMenuWidget.generated.h"

class UButton;
class UTextBlock;

UCLASS(Blueprintable)
class UMainMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	// Designer widgets (names must match WBP_MainMenu).
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> HostButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> JoinButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> StatusText;

	virtual void NativeOnInitialized() override;

protected:
	UFUNCTION() void HandleHostClicked();
	UFUNCTION() void HandleJoinClicked();

	// Called by the GameInstance whenever the status line should change.
	UFUNCTION() void HandleMenuStatus(const FString& Status, bool bBusy);

private:
	// Builds a working tree when no WBP exists (brand-new project).
	void BuildFallbackTree();
};
