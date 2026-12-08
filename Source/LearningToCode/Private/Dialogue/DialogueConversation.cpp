// DialogueConversation.cpp

#include "Dialogue/DialogueConversation.h"

#include "Engine/DataTable.h"
#include "GameFramework/Controller.h"
#include "Player/LearningToCodePlayerState.h"

FName UDialogueConversation::PickStartNodeForPlayer(const AController* PlayerController) const
{
	// Default greeting unless reputation says otherwise.
	FName Chosen = StartNode;

	// Reputation lives on the PlayerState. On the server that copy is
	// authoritative; on clients it's the replicated mirror — both give the
	// same answer, which is what we want for a cosmetic choice.
	if (ConversationTable != nullptr && PlayerController != nullptr)
	{
		if (const ALearningToCodePlayerState* Player = PlayerController->GetPlayerState<ALearningToCodePlayerState>())
		{
			const int32 Score = Player->ReputationScore();

			if (Score >= FriendlyGreetingScoreThreshold &&
				!StartNodeFriendly.IsNone() &&
				ConversationTable->FindRow<FTableRowBase>(StartNodeFriendly, TEXT("PickStart"), false) != nullptr)
			{
				Chosen = StartNodeFriendly;
			}
			else if (Score <= RudeGreetingScoreThreshold &&
				!StartNodeRude.IsNone() &&
				ConversationTable->FindRow<FTableRowBase>(StartNodeRude, TEXT("PickStart"), false) != nullptr)
			{
				Chosen = StartNodeRude;
			}
		}
	}

	return Chosen;
}
