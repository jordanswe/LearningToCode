// LearningToCodePlayerState.cpp

#include "Player/LearningToCodePlayerState.h"

#include "Game/LearningToCodeGameMode.h"
#include "Net/UnrealNetwork.h"

void ALearningToCodePlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ALearningToCodePlayerState, FriendlyPoints);
	DOREPLIFETIME(ALearningToCodePlayerState, RudePoints);
	DOREPLIFETIME(ALearningToCodePlayerState, QuestFlags);
}

void ALearningToCodePlayerState::ServerReportReputationChange_Implementation(int32 Delta)
{
	// Runs on the server. Hand the bookkeeping to the GameMode, which
	// also persists it to disk.
	if (ALearningToCodeGameMode* GameMode = GetWorld()->GetAuthGameMode<ALearningToCodeGameMode>())
	{
		GameMode->RecordReputationChange(this, Delta);
	}
}

void ALearningToCodePlayerState::SetReputationFromSave(int32 InFriendly, int32 InRude)
{
	FriendlyPoints = InFriendly;
	RudePoints = InRude;
}

void ALearningToCodePlayerState::ServerAddQuestFlag_Implementation(FName Flag)
{
	// Runs on the server. Hand the bookkeeping (and the disk write) to
	// the GameMode, same as reputation.
	if (ALearningToCodeGameMode* GameMode = GetWorld()->GetAuthGameMode<ALearningToCodeGameMode>())
	{
		GameMode->RecordQuestFlag(this, Flag);
	}
}

void ALearningToCodePlayerState::SetQuestFlagsFromSave(const TArray<FName>& InFlags)
{
	QuestFlags = InFlags;
}

void ALearningToCodePlayerState::OnRep_QuestFlags()
{
	// Clients land here when the server updates the list. The dialogue
	// wheel re-reads flags on every ShowNode, so there is nothing to do
	// yet — this is the hook for a future quest HUD.
}
