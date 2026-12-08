// LearningToCodeGameMode.h
// The GameMode is the rulebook for a level: which pawn the player spawns
// as, what controller they get, win/lose rules, etc.
// It exists ONLY on the server, which is also the machine that decides
// where every player spawns.
//
// This GameMode does three things:
//   1. Spawns players as our cube PlayerCharacter.
//   2. Guarantees everyone actually gets a pawn: it searches for the first
//      SAFE spawn spot instead of giving up when a spot is blocked.
//   3. Owns the reputation ledger: loads it from disk at startup, hands
//      each player their saved numbers on login, and writes every
//      dialogue tone choice back to disk.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Dialogue/ConversationTypes.h"
#include "LearningToCodeGameMode.generated.h"

class ALearningToCodePlayerState;
class UReputationSaveGame;

UCLASS()
class LEARNINGTOCODE_API ALearningToCodeGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	// Constructor: swap in our cube character as the pawn the player controls.
	ALearningToCodeGameMode();

	// The engine calls this every time a player needs a pawn (on join, or
	// after a respawn). The engine's default version gives up if the spawn
	// spot is blocked by something already standing there — that's the bug
	// where 2 of the 4 players got no cube. Ours searches for the first
	// SAFE spot and, failing that, spawns anyway so everyone ALWAYS gets a
	// pawn.
	virtual void RestartPlayer(AController* NewPlayer) override;

	// The engine calls this to actually create the pawn actor. Ours forces
	// "AlwaysSpawn" collision handling: if literally every candidate spot
	// is occupied, the cube spawns anyway (a harmless overlap) instead of
	// the player being left with no body at all.
	// (BlueprintNativeEvent functions are customized by overriding the
	//  function name with the _Implementation suffix.)
	virtual APawn* SpawnDefaultPawnAtTransform_Implementation(AController* NewPlayer, const FTransform& SpawnTransform) override;

	// ---------------------------------------------------------------------
	// Reputation: the server remembers how every player has behaved.
	// ---------------------------------------------------------------------

	// Load the reputation ledger from disk before anyone joins.
	// (InitGame, NOT BeginPlay: the engine logs players in during
	//  StartPlay, which happens BEFORE BeginPlay — loading any later and
	//  the first PostLogin would find a null ledger and crash.)
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;

	// A player just connected: hand them back their saved reputation.
	virtual void PostLogin(APlayerController* NewPlayer) override;

	// The PlayerState's Server RPC lands here: the dialogue row's
	// ReputationChange number (+N nice / -N rude) bumps the right counter,
	// the new numbers go back onto the PlayerState (they replicate), and
	// the ledger is written to disk.
	void RecordReputationChange(ALearningToCodePlayerState* Player, int32 Delta);

	// Server-only: a dialogue node taught the player a quest fact. Stored
	// once (duplicates ignored), replicated via the PlayerState, and
	// written to the save file immediately — quests survive restarts.
	void RecordQuestFlag(ALearningToCodePlayerState* Player, FName Flag);

private:
	// The in-memory copy of the ledger (server only).
	UPROPERTY()
	TObjectPtr<UReputationSaveGame> ReputationSave;

	// Write the ledger to disk. Tiny file, so saving on every change is
	// cheap — and means closing the game mid-session never loses points.
	void SaveReputationToDisk();

	// Slot name for UGameplayStatics' save system.
	static constexpr const TCHAR* ReputationSlotName = TEXT("ReputationLedger");
};
