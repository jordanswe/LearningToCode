// CreateMainMenuContentCommandlet.h
// A one-shot editor tool that creates the two assets the main menu needs:
//
//   1. /Game/UI/WBP_MainMenu      — editable Widget Blueprint (parented to
//      UMainMenuWidget) with a centered title, Host/Join buttons and a
//      status line. Names match the C++ BindWidgetOptional members.
//   2. /Game/MainMenu             — a copy of TestMap whose World Settings
//      override the GameMode to AMainMenuGameMode (no cubes, menu UI only).
//
// Run from a terminal (idempotent — skips anything that already exists):
//   "D:\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" ^
//     "D:\Unreal Projects\LearningToCode\LearningToCode.uproject" ^
//     -run=CreateMainMenuContent -unattended -nosplash

#pragma once

#if WITH_EDITOR

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "CreateMainMenuContentCommandlet.generated.h"

UCLASS()
class UCreateMainMenuContentCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	virtual int32 Main(const FString& Params) override;
};

#endif // WITH_EDITOR
