// LearningToCodeGameMode.h
// The GameMode is the rulebook for a level: which pawn the player spawns
// as, what controller they get, win/lose rules, etc.
// It exists ONLY on the server, which is also the machine that decides
// where every player spawns.
//
// This GameMode does two things:
//   1. Spawns players as our cube PlayerCharacter.
//   2. Guarantees everyone actually gets a pawn: it searches for the first
//      SAFE spawn spot instead of giving up when a spot is blocked.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "LearningToCodeGameMode.generated.h"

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
};
