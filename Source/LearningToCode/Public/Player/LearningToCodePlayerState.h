// LearningToCodePlayerState.h
// One PlayerState exists per human player on EVERY machine and replicates —
// the perfect home for "who are you and how have you been behaving".
//
// Reputation lives here: FriendlyPoints / RudePoints go up when the
// player picks a tone in a dialogue. The server owns the numbers (the
// ServerReportDialogueTone RPC is the only way in); clients just read
// them. The GameMode persists them to disk and re-applies them when the
// player joins again.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "Dialogue/ConversationTypes.h"
#include "LearningToCodePlayerState.generated.h"

UCLASS()
class LEARNINGTOCODE_API ALearningToCodePlayerState : public APlayerState
{
	GENERATED_BODY()

public:
	// How many Friendly / Rude dialogue replies this player has picked.
	// Replicated: the greeting logic runs on the server, but clients can
	// also show these numbers later (a reputation HUD, for example).
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Reputation")
	int32 FriendlyPoints = 0;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Reputation")
	int32 RudePoints = 0;

	// One number to rule them all: positive = known as kind, negative =
	// known as rude. NPCs compare this against their greeting thresholds.
	int32 ReputationScore() const { return FriendlyPoints - RudePoints; }

	// The ONLY way reputation changes: the widget tells the local
	// controller, the controller calls this, and the body runs on the
	// server — so no client can hand itself a saint's record.
	// Delta comes straight from the dialogue row's ReputationChange
	// number: positive = nice (+N friendly), negative = rude (+N rude).
	UFUNCTION(Server, Reliable)
	void ServerReportReputationChange(int32 Delta);

	// Server-only: the GameMode pushes saved numbers in when the player
	// logs in (and keeps the pair in sync after every change).
	void SetReputationFromSave(int32 InFriendly, int32 InRude);

	// -------------------------------------------------------------------
	// Quest flags — simple TRUE facts the conversations teach the world
	// ("HeardMerchantName", "CubeDealMade"). A dialogue node with
	// bSetsFlag records one; choices gate on them. The server owns the
	// list (ServerAddQuestFlag is the only way in); it replicates to
	// clients so the wheel can filter, and the GameMode persists it to
	// the save file so quests survive a restart.
	// -------------------------------------------------------------------
	UPROPERTY(ReplicatedUsing = OnRep_QuestFlags, BlueprintReadOnly, Category = "Quest")
	TArray<FName> QuestFlags;

	// Does this player know this fact? (False for NAME_None.)
	bool HasQuestFlag(FName Flag) const
	{
		return !Flag.IsNone() && QuestFlags.Contains(Flag);
	}

	// The only way a flag gets set: client asks, server records + saves.
	UFUNCTION(Server, Reliable)
	void ServerAddQuestFlag(FName Flag);

	// Server-only: the GameMode restores saved flags at login.
	void SetQuestFlagsFromSave(const TArray<FName>& InFlags);

	// Fires on clients when the replicated list changes. Nothing
	// subscribes yet (the wheel re-reads on every ShowNode), but the
	// hook is here for HUDs that want to react live.
	UFUNCTION()
	void OnRep_QuestFlags();
};
