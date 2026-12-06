// ConversationTypes.h
// The data model for the Mass Effect style dialogue system.
// (Named ConversationTypes, not DialogueTypes, because the engine already
// owns a Sound/DialogueTypes.h and UE header names must be unique.)
//
// A conversation lives in a DataTable (DT_Dialogue) whose rows use the
// FDialogueNode struct below. Each row is ONE beat of the conversation:
// the NPC says `Text`, and the player picks from `Choices`. Each choice
// points at the NextNode row to show next (NAME_None = end conversation).
//
// Authoring: open DT_Dialogue in the editor and add rows — no C++ needed.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "ConversationTypes.generated.h"

// The "attitude" of a player reply. Drives the reply bar color AND the
// reputation: Friendly replies (+1 friendly), Rude replies (+1 rude).
// NPCs greet you differently once either side builds up (see ANPC's
// DialogueStartNodeFriendly / DialogueStartNodeRude).
UENUM(BlueprintType)
enum class EDialogueTone : uint8
{
	Neutral  UMETA(DisplayName = "Neutral"),
	Friendly UMETA(DisplayName = "Friendly"),
	Rude     UMETA(DisplayName = "Rude")
};

// One player reply shown as a segment on the dialogue wheel.
USTRUCT(BlueprintType)
struct FDialogueChoice
{
	GENERATED_BODY()

	// The words on the wheel segment (keep it short — it has to fit!).
	// MultiLine = the editor gives you a nice tall text box.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue", meta = (MultiLine = true))
	FText ChoiceText;

	// Which row of the conversation table to show next.
	// NAME_None ends the conversation.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	FName NextNode;

	// Colors the segment (and hints the NPC's reaction later on).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	EDialogueTone Tone = EDialogueTone::Neutral;
};

// One row of the conversation DataTable: the NPC's line + the replies.
// A node with NO choices automatically gets a single "End Conversation"
// segment, so every conversation is guaranteed to be exitable.
USTRUCT(BlueprintType)
struct FDialogueNode : public FTableRowBase
{
	GENERATED_BODY()

	// Who is speaking (shown above the subtitle panel).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	FText SpeakerName;

	// What the NPC says at this beat.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue", meta = (MultiLine = true))
	FText Text;

	// The player's options on the wheel.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	TArray<FDialogueChoice> Choices;
};
