// LearningToCodeGameMode.cpp

#include "Game/LearningToCodeGameMode.h"
#include "Game/ReputationSaveGame.h"
#include "Player/LearningToCodePlayerController.h"
#include "Player/LearningToCodePlayerState.h"
#include "Player/PlayerCharacter.h"

#include "Kismet/GameplayStatics.h"      // LoadGameFromSlot / SaveGameToSlot / CreateSaveGameObject
#include "Components/CapsuleComponent.h"   // reading the pawn's capsule size
#include "EngineUtils.h"                   // TActorIterator: loop over actors in a world
#include "GameFramework/Character.h"
#include "GameFramework/PlayerStart.h"
#include "WorldCollision.h"                // FCollisionShape for the "is this spot free?" test

ALearningToCodeGameMode::ALearningToCodeGameMode()
{
	// DefaultPawnClass is the class the engine instantiates for each player
	// that joins. StaticClass() is how you pass a UClass* for a C++ class.
	// Result: press Play -> a cube appears -> WASD + mouse control it.
	DefaultPawnClass = APlayerCharacter::StaticClass();

	// Use our PlayerController instead of the plain engine one, so the
	// NPC's ClientShowMessage RPC exists for every player.
	PlayerControllerClass = ALearningToCodePlayerController::StaticClass();

	// Our PlayerState carries the replicated reputation numbers.
	PlayerStateClass = ALearningToCodePlayerState::StaticClass();
}

// ---------------------------------------------------------------------------
// Reputation persistence
// ---------------------------------------------------------------------------

void ALearningToCodeGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);

	// Try to read yesterday's ledger; if this is the first run ever,
	// start an empty one.
	ReputationSave = Cast<UReputationSaveGame>(
		UGameplayStatics::LoadGameFromSlot(ReputationSlotName, 0));

	if (ReputationSave == nullptr)
	{
		ReputationSave = Cast<UReputationSaveGame>(
			UGameplayStatics::CreateSaveGameObject(UReputationSaveGame::StaticClass()));

		UE_LOG(LogTemp, Display, TEXT("Reputation: no save file yet — starting a fresh ledger."));
	}
	else
	{
		UE_LOG(LogTemp, Display, TEXT("Reputation: loaded ledger for %d player(s)."),
			ReputationSave->Entries.Num());
	}
}

void ALearningToCodeGameMode::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);

	// Hand the returning player their reputation back. PlayerStates are
	// created fresh every session, so this is where the saved numbers get
	// pushed in (they then replicate to everyone automatically).
	if (ALearningToCodePlayerState* Player = NewPlayer->GetPlayerState<ALearningToCodePlayerState>())
	{
		if (ReputationSave)
		{
			if (const FReputationEntry* Entry = ReputationSave->FindEntry(Player->GetPlayerName()))
			{
				Player->SetReputationFromSave(Entry->FriendlyPoints, Entry->RudePoints);
				Player->SetQuestFlagsFromSave(Entry->QuestFlags);

				UE_LOG(LogTemp, Display, TEXT("Reputation: '%s' returns — %d friendly / %d rude / %d quest flags."),
					*Player->GetPlayerName(), Entry->FriendlyPoints, Entry->RudePoints,
					Entry->QuestFlags.Num());
			}
		}
	}
}

void ALearningToCodeGameMode::RecordReputationChange(ALearningToCodePlayerState* Player, int32 Delta)
{
	if (Player == nullptr || ReputationSave == nullptr || Delta == 0)
	{
		return; // neutral replies are free
	}

	FReputationEntry& Entry = ReputationSave->FindOrAddEntry(Player->GetPlayerName());

	if (Delta > 0)
	{
		Entry.FriendlyPoints += Delta;
	}
	else // Rude
	{
		Entry.RudePoints += -Delta;
	}

	// Keep the live PlayerState in sync (replicates to all clients).
	Player->SetReputationFromSave(Entry.FriendlyPoints, Entry.RudePoints);

	UE_LOG(LogTemp, Display, TEXT("Reputation: '%s' picked %+d — now %d friendly / %d rude."),
		*Player->GetPlayerName(), Delta, Entry.FriendlyPoints, Entry.RudePoints);

	SaveReputationToDisk();
}

void ALearningToCodeGameMode::RecordQuestFlag(ALearningToCodePlayerState* Player, FName Flag)
{
	if (Player == nullptr || ReputationSave == nullptr || Flag.IsNone())
	{
		return; // empty flag = nothing to remember
	}

	FReputationEntry& Entry = ReputationSave->FindOrAddEntry(Player->GetPlayerName());

	if (Entry.QuestFlags.Contains(Flag))
	{
		return; // already known — no re-save, no log spam
	}

	Entry.QuestFlags.Add(Flag);
	Player->SetQuestFlagsFromSave(Entry.QuestFlags); // replicates to clients

	UE_LOG(LogTemp, Display, TEXT("Quest: '%s' learned flag '%s' (%d known)."),
		*Player->GetPlayerName(), *Flag.ToString(), Entry.QuestFlags.Num());

	SaveReputationToDisk();
}

void ALearningToCodeGameMode::SaveReputationToDisk()
{
	if (ReputationSave == nullptr)
	{
		return;
	}

	// User index 0: the game runs single-user per machine; in a packaged
	// build the engine maps this to the signed-in user automatically.
	if (!UGameplayStatics::SaveGameToSlot(ReputationSave, ReputationSlotName, 0))
	{
		UE_LOG(LogTemp, Warning, TEXT("Reputation: failed to write the save file."));
	}
}

void ALearningToCodeGameMode::RestartPlayer(AController* NewPlayer)
{
	if (NewPlayer == nullptr || NewPlayer->IsPendingKillPending())
	{
		return;
	}

	UWorld* World = GetWorld();

	// ------------------------------------------------------------------
	// 1. Measure the pawn's capsule so the safety test below matches it.
	//    (ACharacter always has a capsule; we read the size off the
	//     class default object instead of hardcoding it.)
	// ------------------------------------------------------------------
	float CapsuleRadius = 50.f;
	float CapsuleHalfHeight = 50.f;
	if (const UClass* PawnClass = GetDefaultPawnClassForController(NewPlayer))
	{
		if (const ACharacter* PawnCDO = Cast<ACharacter>(PawnClass->GetDefaultObject()))
		{
			// (5.8 renamed this: "Unscaled" = the size as authored, which is
			// what a class default object has — no actor scaling applied.)
			PawnCDO->GetCapsuleComponent()->GetUnscaledCapsuleSize(CapsuleRadius, CapsuleHalfHeight);
		}
	}

	// ------------------------------------------------------------------
	// 2. Build a list of candidate spawn spots, best first.
	// ------------------------------------------------------------------
	TArray<FTransform> SpawnSpots;

	// a) Every PlayerStart actor placed in the level.
	for (TActorIterator<APlayerStart> It(World); It; ++It)
	{
		// Lift the spot up by half a capsule plus a little slack, so the
		// pawn starts just ABOVE the floor and falls the last few cm onto
		// it. Spawning flush with the ground counts as "overlapping the
		// floor", which is part of why spawns were failing before.
		const FVector SafeLocation = It->GetActorLocation() + FVector(0.f, 0.f, CapsuleHalfHeight + 25.f);
		SpawnSpots.Add(FTransform(It->GetActorRotation(), SafeLocation));
	}

	// b) Fallback grid around the world origin. This guarantees there is
	//    ALWAYS somewhere to try, even in a map with zero PlayerStarts.
	//    Spots are 200cm apart — wider than two 100cm cubes — so two
	//    candidates can never overlap each other.
	static const FVector GridOffsets[] = {
		FVector(0.f, 0.f, 0.f),
		FVector(200.f, 0.f, 0.f),      FVector(-200.f, 0.f, 0.f),
		FVector(0.f, 200.f, 0.f),      FVector(0.f, -200.f, 0.f),
		FVector(200.f, 200.f, 0.f),    FVector(-200.f, 200.f, 0.f),
		FVector(200.f, -200.f, 0.f),   FVector(-200.f, -200.f, 0.f),
		FVector(400.f, 0.f, 0.f),      FVector(-400.f, 0.f, 0.f),
		FVector(0.f, 400.f, 0.f),      FVector(0.f, -400.f, 0.f),
		FVector(400.f, 400.f, 0.f),    FVector(-400.f, 400.f, 0.f),
		FVector(400.f, -400.f, 0.f),   FVector(-400.f, -400.f, 0.f),
	};
	for (const FVector& Offset : GridOffsets)
	{
		const FVector SafeLocation = Offset + FVector(0.f, 0.f, CapsuleHalfHeight + 25.f);
		SpawnSpots.Add(FTransform(FRotator::ZeroRotator, SafeLocation));
	}

	// ------------------------------------------------------------------
	// 3. Ask physics: "would the pawn's capsule fit here without touching
	//    the floor, a wall, or another player's cube?" Take the first
	//    spot that passes. Players join one after another, so each new
	//    player sees the previous cubes as obstacles and slides down the
	//    list to the next free spot.
	// ------------------------------------------------------------------
	const FCollisionShape PawnShape = FCollisionShape::MakeCapsule(CapsuleRadius, CapsuleHalfHeight);

	for (const FTransform& Spot : SpawnSpots)
	{
		const bool bIsBlocked = World->OverlapBlockingTestByChannel(
			Spot.GetLocation(),
			FQuat::Identity,
			ECollisionChannel::ECC_Pawn,
			PawnShape);

		if (!bIsBlocked)
		{
			// Safe spot found — let the engine finish the job (spawn the
			// pawn, possess it, hand over the camera, update PlayerState).
			RestartPlayerAtTransform(NewPlayer, Spot);
			return;
		}
	}

	// ------------------------------------------------------------------
	// 4. Every single spot was blocked (crowded lobby!). Use the first
	//    candidate anyway: the override below forces AlwaysSpawn, so the
	//    player still gets a cube — worst case two cubes overlap for a
	//    moment instead of a player floating in the void with no body.
	// ------------------------------------------------------------------
	RestartPlayerAtTransform(NewPlayer, SpawnSpots[0]);
}

APawn* ALearningToCodeGameMode::SpawnDefaultPawnAtTransform_Implementation(AController* NewPlayer, const FTransform& SpawnTransform)
{
	UClass* PawnClass = GetDefaultPawnClassForController(NewPlayer);
	if (PawnClass == nullptr || NewPlayer == nullptr)
	{
		return nullptr;
	}

	FActorSpawnParameters SpawnInfo;
	SpawnInfo.Instigator = GetInstigator();
	SpawnInfo.ObjectFlags |= RF_Transient; // player pawns are never saved into the map

	// THE "always spawn" guarantee. The engine's default collision handling
	// can REFUSE to create the pawn when the spot overlaps something — that
	// silent refusal is exactly why two players had no cube. AlwaysSpawn
	// means the actor is created no matter what.
	SpawnInfo.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	APawn* ResultPawn = GetWorld()->SpawnActor<APawn>(PawnClass, SpawnTransform, SpawnInfo);
	if (ResultPawn == nullptr)
	{
		UE_LOG(LogTemp, Warning, TEXT("LearningToCodeGameMode: could not spawn pawn at %s"),
			*SpawnTransform.GetLocation().ToString());
	}
	return ResultPawn;
}
