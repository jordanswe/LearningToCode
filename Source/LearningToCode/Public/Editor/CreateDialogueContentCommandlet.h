// CreateDialogueContentCommandlet.h
// Headless (C++) creation of the dialogue system's content:
//
//   1. /Game/Dialogue/DT_CubeMerchant — a DataTable of FDialogueNode rows:
//      a small sample conversation (greeting + Paragon/Renegade branches).
//      One table per NPC: duplicate the asset for a new character and drop
//      it on that NPC's Conversation property. Every string is stored as a
//      keyed FText (namespace "LearningToCode.Dialogue.CubeMerchant") so
//      translations pin to keys, not to the English wording.
//   2. /Game/UI/WBP_DialogueWheel  — the editable dialogue wheel widget,
//      parented to our C++ UDialogueWidget.
//   3. Assigns DT_CubeMerchant to every ANPC placed in TestMap, so pressing
//      E on the NPC opens the conversation.
//
// Run with:
//   "D:\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" ^
//     "D:\Unreal Projects\LearningToCode\LearningToCode.uproject" ^
//     -run=CreateDialogueContent -unattended -nosplash -stdout
//
// Idempotent: existing assets are kept, not overwritten.

#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "CreateDialogueContentCommandlet.generated.h"

UCLASS()
class UCreateDialogueContentCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	virtual int32 Main(const FString& Params) override;
};
