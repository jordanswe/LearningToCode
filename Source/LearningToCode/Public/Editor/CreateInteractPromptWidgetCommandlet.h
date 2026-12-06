// CreateInteractPromptWidgetCommandlet.h
// A one-shot editor tool that creates the EDITABLE Widget Blueprint asset
// "/Game/UI/WBP_InteractPrompt" — parented to our C++ UInteractPromptWidget,
// with a centered TextBlock named "PromptTextBlock" in its designer tree.
//
// Run from a terminal (or re-run any time; it skips if the asset exists):
//   "D:\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" ^
//     "D:\Unreal Projects\LearningToCode\LearningToCode.uproject" ^
//     -run=CreateInteractPromptWidget -Map=/Engine/Maps/Entry -unattended -nosplash

#pragma once

#if WITH_EDITOR

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "CreateInteractPromptWidgetCommandlet.generated.h"

UCLASS()
class UCreateInteractPromptWidgetCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	virtual int32 Main(const FString& Params) override;
};

#endif // WITH_EDITOR
