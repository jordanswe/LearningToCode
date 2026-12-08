// ReputationSaveGame.h
// The on-disk reputation ledger, written by the server (GameMode).
// One file holds every player the server has ever met, keyed by player
// name — so closing the game and coming back tomorrow, the Cube Merchant
// still remembers how you treated him.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "ReputationSaveGame.generated.h"

USTRUCT(BlueprintType)
struct FReputationEntry
{
	GENERATED_BODY()

	// The key this reputation is stored under (the player's name).
	UPROPERTY(BlueprintReadWrite, Category = "Reputation")
	FString PlayerName;

	UPROPERTY(BlueprintReadWrite, Category = "Reputation")
	int32 FriendlyPoints = 0;

	UPROPERTY(BlueprintReadWrite, Category = "Reputation")
	int32 RudePoints = 0;

	// Quest facts this player has learned ("HeardMerchantName", ...).
	// Saved alongside reputation so conversations resume where they
	// left off — the merchant remembers your deal tomorrow.
	UPROPERTY(BlueprintReadWrite, Category = "Quest")
	TArray<FName> QuestFlags;
};

UCLASS()
class LEARNINGTOCODE_API UReputationSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintReadWrite, Category = "Reputation")
	TArray<FReputationEntry> Entries;

	// Find-or-create the row for a player.
	FReputationEntry& FindOrAddEntry(const FString& PlayerName);
	const FReputationEntry* FindEntry(const FString& PlayerName) const;
};
