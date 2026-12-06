// LearningToCodePlayerState.cpp

#include "Player/LearningToCodePlayerState.h"

#include "Game/LearningToCodeGameMode.h"
#include "Net/UnrealNetwork.h"

void ALearningToCodePlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ALearningToCodePlayerState, FriendlyPoints);
	DOREPLIFETIME(ALearningToCodePlayerState, RudePoints);
}

void ALearningToCodePlayerState::ServerReportDialogueTone_Implementation(EDialogueTone Tone)
{
	// Runs on the server. Hand the bookkeeping to the GameMode, which
	// also persists it to disk.
	if (ALearningToCodeGameMode* GameMode = GetWorld()->GetAuthGameMode<ALearningToCodeGameMode>())
	{
		GameMode->RecordReputationChange(this, Tone);
	}
}

void ALearningToCodePlayerState::SetReputationFromSave(int32 InFriendly, int32 InRude)
{
	FriendlyPoints = InFriendly;
	RudePoints = InRude;
}
