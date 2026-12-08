// DialogueConversation.h
// ONE data asset per NPC — the single file you add to an NPC that controls
// its whole conversation:
//
//   * which DataTable holds the lines (rows = beats: text, camera shot,
//     exact camera/player locations, voice lines, reputation numbers)
//   * which row to open with, per how much the player is liked or
//     disliked (friendly / rude greeting rows)
//   * how famous for kindness / rudeness a player must be before those
//     greetings kick in
//
// Making a new character's dialogue: duplicate DA_CubeMerchant, point it
// at (a duplicated) conversation table, edit the rows, drop the asset on
// the NPC's Dialogue property. No C++.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "DialogueConversation.generated.h"

class UDataTable;

UCLASS(BlueprintType)
class LEARNINGTOCODE_API UDialogueConversation : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	// The conversation itself: rows of FDialogueNode (see ConversationTypes.h).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Conversation", meta = (RowType = "/Script/LearningToCode.DialogueNode"))
	TObjectPtr<UDataTable> ConversationTable;

	// Default opening row.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Conversation")
	FName StartNode = TEXT("Start");

	// Reputation-based greetings: rows used instead of StartNode once the
	// player's score (friendly - rude) reaches the thresholds below.
	// Leave None and the greeting never changes.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Conversation")
	FName StartNodeFriendly;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Conversation")
	FName StartNodeRude;

	// How famous for kindness / rudeness a player must be before this NPC
	// greets them differently.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Conversation")
	int32 FriendlyGreetingScoreThreshold = 2;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Conversation")
	int32 RudeGreetingScoreThreshold = -2;

	// Which opening row should THIS player see, given their reputation?
	// (PlayerController is only used to reach their PlayerState.)
	FName PickStartNodeForPlayer(const AController* PlayerController) const;
};
