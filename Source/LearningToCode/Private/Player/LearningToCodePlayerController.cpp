// LearningToCodePlayerController.cpp

#include "Player/LearningToCodePlayerController.h"

#include "Blueprint/UserWidget.h"
#include "Camera/CameraActor.h"     // ACameraActor (dialogue shot camera)
#include "Containers/Ticker.h"        // FTSTicker (retry logic for StartDialogue)
#include "Dialogue/DialogueConversation.h" // the per-NPC conversation asset
#include "Dialogue/DialogueWidget.h"
#include "Engine/DataTable.h"
#include "Engine/Engine.h"           // GEngine (the engine object, for on-screen debug text)
#include "EngineUtils.h"             // TActorIterator
#include "Internationalization/TextLocalizationManager.h" // EnableGameLocalizationPreview (SetLanguage)
#include "NPC/NPC.h"
#include "Player/PlayerCharacter.h" // SetDialogueAppearance on the pawn
#include "Player/LearningToCodePlayerState.h"
#include "TextToSpeechEngineSubsystem.h"
#include "UI/ReputationHudWidget.h"
#include "UObject/ConstructorHelpers.h"

ALearningToCodePlayerController::ALearningToCodePlayerController()
{
	// Prefer the widget BLUEPRINT asset (editable in the editor); fall
	// back to the C++ class if the asset hasn't been created yet.
	// (Same pattern as MenuPlayerController and the NPC's prompt widget.)
	static ConstructorHelpers::FObjectFinder<UClass> WheelBP(
		TEXT("WidgetBlueprint'/Game/UI/WBP_DialogueWheel.WBP_DialogueWheel_C'"));

	DialogueWidgetClass = WheelBP.Succeeded()
		? static_cast<UClass*>(WheelBP.Object)
		: UDialogueWidget::StaticClass();
}

void ALearningToCodePlayerController::BeginPlay()
{
	Super::BeginPlay();

	// We may have arrived from the main menu, which runs "GameAndUI" input
	// with a visible mouse cursor. The game needs the plain game-only mode:
	// it hides the cursor AND re-captures the mouse, so the Turn/LookUp
	// (MouseX/MouseY) axes start producing deltas again.
	if (IsLocalPlayerController())
	{
		bShowMouseCursor = false;

		FInputModeGameOnly GameOnlyMode;
		SetInputMode(GameOnlyMode);

		// Reputation HUD: pure C++ widget, no asset, no input focus — it
		// just reads the replicated PlayerState every tick. ZOrder 10
		// keeps it under the dialogue wheel (20).
		UReputationHudWidget* Hud = CreateWidget<UReputationHudWidget>(this, UReputationHudWidget::StaticClass());
		if (Hud)
		{
			Hud->OwningController = this;
			Hud->AddToViewport(10);
			ActiveReputationHud = Hud;
		}
	}

	// ---- TEMP auto-test: -autotest ----
	// Replays the bug report headlessly, including REAL WALKING:
	//  3s  teleport far outside the sphere
	//  4-7s walk toward the NPC every tick (like holding W)
	//  8s  press E (first approach)
	//  9s  report; 10s close; 11s press E again (post-dialogue); 12s report
	if (IsLocalPlayerController() && FParse::Param(FCommandLine::Get(), TEXT("autotest")))
	{
		// NOTE: each timer needs its OWN handle — reusing one handle variable
		// makes every SetTimer call replace the previous timer.
		FTimerHandle AutoTestTimer, AutoTestTimer2, AutoTestTimer3, AutoTestTimer4,
			AutoTestTimer5, AutoTestTimer6, AutoTestTimer7, AutoTestTimer0;

		// t=2s: the pawn SPAWNED inside the sphere — is the state seeded?
		GetWorldTimerManager().SetTimer(AutoTestTimer0,
			[Weak = TWeakObjectPtr<ALearningToCodePlayerController>(this)]()
			{
				ALearningToCodePlayerController* PC = Weak.Get();
				if (PC == nullptr)
				{
					return;
				}
				APlayerCharacter* Pawn = PC->GetPawn<APlayerCharacter>();
				ANPC* Npc = nullptr;
				for (TActorIterator<ANPC> It(PC->GetWorld()); It; ++It)
				{
					Npc = *It;
					break;
				}
				UE_LOG(LogTemp, Display,
					TEXT("AutoTest: [spawn-inside] server-overlap=%s | client-target=%s"),
					(Npc && Pawn && Npc->IsPawnOverlapping(Pawn)) ? TEXT("YES") : TEXT("NO"),
					(Pawn && Pawn->HasInteractTarget()) ? TEXT("SET") : TEXT("NULL"));
			}, 2.f, false);

		// t=3s: teleport the pawn 700cm +X of the NPC, facing it.
		GetWorldTimerManager().SetTimer(AutoTestTimer,
			[Weak = TWeakObjectPtr<ALearningToCodePlayerController>(this)]()
			{
				if (ALearningToCodePlayerController* PC = Weak.Get())
				{
					for (TActorIterator<ANPC> It(PC->GetWorld()); It; ++It)
					{
						// 320cm out: the overlap bubble reaches 300cm, so
						// even a slow start from the teleport crosses it.
						const FVector Start = It->GetActorLocation() + FVector(320.f, 0.f, 0.f);
						PC->ServerSnapPawnTo(Start, FRotator(0.f, 180.f, 0.f));
						UE_LOG(LogTemp, Display, TEXT("AutoTest: pawn teleported to %s (outside sphere)"),
							*Start.ToString());
						break;
					}
				}
			}, 3.f, false);

		// t=4s..7s: walk toward the NPC (simulates holding W).
		GetWorldTimerManager().SetTimer(AutoTestTimer2,
			[Weak = TWeakObjectPtr<ALearningToCodePlayerController>(this)]()
			{
				if (ALearningToCodePlayerController* PC = Weak.Get())
				{
					if (APawn* Pawn = PC->GetPawn())
					{
						for (TActorIterator<ANPC> It(PC->GetWorld()); It; ++It)
						{
							const FVector Dir = (It->GetActorLocation() - Pawn->GetActorLocation()).GetSafeNormal2D();
							Pawn->AddMovementInput(Dir, 1.f);
							break;
						}
					}
				}
			}, 0.02f, true);
		// stop walking after 3 seconds (capture the handle BY VALUE — the
		// local variable is gone by the time this fires)
		GetWorldTimerManager().SetTimer(AutoTestTimer3,
			[Weak = TWeakObjectPtr<ALearningToCodePlayerController>(this), WalkTimer = AutoTestTimer2]()
			{
				if (ALearningToCodePlayerController* PC = Weak.Get())
				{
					FTimerHandle HandleToClear = WalkTimer;
					PC->GetWorldTimerManager().ClearTimer(HandleToClear);
				}
			}, 9.f, false);

		// t=10s: first-approach E press.
		GetWorldTimerManager().SetTimer(AutoTestTimer4,
			[Weak = TWeakObjectPtr<ALearningToCodePlayerController>(this)]()
			{
				ALearningToCodePlayerController* PC = Weak.Get();
				if (PC == nullptr)
				{
					return;
				}
				APlayerCharacter* Pawn = PC->GetPawn<APlayerCharacter>();
				ANPC* Npc = nullptr;
				for (TActorIterator<ANPC> It(PC->GetWorld()); It; ++It)
				{
					Npc = *It;
					break;
				}

				UE_LOG(LogTemp, Display,
					TEXT("AutoTest: [walk-in] pawn at %s | server-overlap=%s | client-target=%s"),
					Pawn ? *Pawn->GetActorLocation().ToString() : TEXT("NULL"),
					(Npc && Pawn && Npc->IsPawnOverlapping(Pawn)) ? TEXT("YES") : TEXT("NO"),
					(Pawn && Pawn->HasInteractTarget()) ? TEXT("SET") : TEXT("NULL"));

				if (Pawn)
				{
					UE_LOG(LogTemp, Display, TEXT("AutoTest: pressing E (first approach)"));
					Pawn->Interact();
				}
			}, 10.f, false);

		GetWorldTimerManager().SetTimer(AutoTestTimer5,
			[Weak = TWeakObjectPtr<ALearningToCodePlayerController>(this)]()
			{
				if (ALearningToCodePlayerController* PC = Weak.Get())
				{
					UE_LOG(LogTemp, Display, TEXT("AutoTest: after first E, dialogue open = %s — closing"),
						PC->IsDialogueOpen() ? TEXT("YES") : TEXT("NO"));
					if (PC->IsDialogueOpen())
					{
						PC->CloseDialogue();
					}
				}
			}, 11.f, false);

		GetWorldTimerManager().SetTimer(AutoTestTimer6,
			[Weak = TWeakObjectPtr<ALearningToCodePlayerController>(this)]()
			{
				ALearningToCodePlayerController* PC = Weak.Get();
				if (PC == nullptr)
				{
					return;
				}
				APlayerCharacter* Pawn = PC->GetPawn<APlayerCharacter>();
				ANPC* Npc = nullptr;
				for (TActorIterator<ANPC> It(PC->GetWorld()); It; ++It)
				{
					Npc = *It;
					break;
				}

				UE_LOG(LogTemp, Display,
					TEXT("AutoTest: [post-dialogue] pawn at %s | server-overlap=%s | client-target=%s"),
					Pawn ? *Pawn->GetActorLocation().ToString() : TEXT("NULL"),
					(Npc && Pawn && Npc->IsPawnOverlapping(Pawn)) ? TEXT("YES") : TEXT("NO"),
					(Pawn && Pawn->HasInteractTarget()) ? TEXT("SET") : TEXT("NULL"));

				if (Pawn)
				{
					UE_LOG(LogTemp, Display, TEXT("AutoTest: pressing E (post-dialogue)"));
					Pawn->Interact();
				}
			}, 13.f, false);

		GetWorldTimerManager().SetTimer(AutoTestTimer7,
			[Weak = TWeakObjectPtr<ALearningToCodePlayerController>(this)]()
			{
				if (ALearningToCodePlayerController* PC = Weak.Get())
				{
					UE_LOG(LogTemp, Display, TEXT("AutoTest: after post-dialogue E, dialogue open = %s"),
						PC->IsDialogueOpen() ? TEXT("YES") : TEXT("NO"));
				}
			}, 14.f, false);
	}
}

// Every RPC function is implemented with the _Implementation suffix;
// UnrealBuildTool generates the network-sending wrapper around it.
void ALearningToCodePlayerController::ClientShowMessage_Implementation(const FText& Message, float Duration)
{
	// This body now runs ON THE CLIENT that owns this controller.
	// AddOnScreenDebugMessage: key -1 = always a brand-new line,
	// Duration = seconds it stays on screen, then it fades.
	// (5.8 takes FColor — the 8-bit integer color — not FLinearColor.)
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, Duration, FColor::White, Message.ToString());
	}
}

// ---------------------------------------------------------------------
// Dialogue
// ---------------------------------------------------------------------

void ALearningToCodePlayerController::ClientOpenDialogue_Implementation(
	UDataTable* ConversationTable, FName StartNode, AActor* SpeakingNPC)
{
	// Runs on the interacting player's client.
	OpenDialogue(ConversationTable, StartNode, SpeakingNPC);
}

void ALearningToCodePlayerController::OpenDialogue(
	UDataTable* ConversationTable, FName StartNode, AActor* SpeakingNPC)
{
	// UI is local-only; and never stack two conversations.
	if (!IsLocalPlayerController() || IsDialogueOpen() || ConversationTable == nullptr)
	{
		return;
	}

	UUserWidget* Created = CreateWidget<UUserWidget>(this, DialogueWidgetClass);
	UDialogueWidget* Wheel = Cast<UDialogueWidget>(Created);
	if (Wheel == nullptr)
	{
		return;
	}

	Wheel->OwningController = this;
	Wheel->StartDialogue(ConversationTable, StartNode, SpeakingNPC);
	Wheel->AddToViewport(20);
	ActiveDialogueWidget = Wheel;
	ActiveDialogueNPC = SpeakingNPC;

	// Keep wandering teammates out of the shot (local cosmetic choice).
	HideOtherPlayers();

	// The wheel is clicked with the mouse: show the cursor and let Slate
	// have the clicks. HideCursorDuringCapture(false) keeps the cursor
	// visible even while the window isn't focused (dev-friendly).
	FInputModeGameAndUI Mode;
	Mode.SetWidgetToFocus(Wheel->TakeWidget());
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	Mode.SetHideCursorDuringCapture(false);
	SetInputMode(Mode);
	bShowMouseCursor = true;

	UE_LOG(LogTemp, Display, TEXT("Dialogue: conversation opened at node '%s'."), *StartNode.ToString());
}

void ALearningToCodePlayerController::CloseDialogue()
{
	if (!IsDialogueOpen())
	{
		return;
	}

	ActiveDialogueWidget->RemoveFromParent();
	ActiveDialogueWidget = nullptr;

	// Walk away mid-sentence: cut the voice off too.
	if (UTextToSpeechEngineSubsystem* Tts =
		GEngine ? GEngine->GetEngineSubsystem<UTextToSpeechEngineSubsystem>() : nullptr)
	{
		Tts->StopSpeakingOnChannel(TEXT("Dialogue"));
	}

	// If staging moved the player around for the shots, put them back
	// exactly where they walked up to the NPC (spot AND rotation) —
	// BEFORE the camera hands back, so the cut lands on the final
	// framing instead of chasing a teleporting pawn.
	if (bHasDialogueReturnLocation)
	{
		ServerSnapPawnTo(DialogueReturnLocation, DialogueReturnRotation);
		bHasDialogueReturnLocation = false;
	}

	// Same for the NPC: back to its post after the scene wraps.
	if (StagedNPC.IsValid())
	{
		ServerStageActor(StagedNPC.Get(), StagedNPCOriginalTransform);
		StagedNPC = nullptr;
	}

	// Hand the camera back to the pawn with an INSTANT cut — the same
	// film language as the dialogue shots. The old 0.4s eased glide read
	// like a drone flying back to its rig: real edits just cut.
	RestoreGameCamera();

	// Teammates come back on screen.
	UnhideOtherPlayers();

	// And both actors get their plain cubes back.
	if (APlayerCharacter* MyCube = GetPawn<APlayerCharacter>())
	{
		MyCube->ClearDialogueAppearance();
	}
	if (ANPC* Npc = Cast<ANPC>(ActiveDialogueNPC.Get()))
	{
		Npc->ClearDialogueAppearance();
	}
	ActiveDialogueNPC = nullptr;

	// Back to pure game input: cursor hidden, mouse re-captured, so the
	// camera responds to the mouse again immediately.
	bShowMouseCursor = false;
	FInputModeGameOnly GameOnlyMode;
	SetInputMode(GameOnlyMode);

	UE_LOG(LogTemp, Display, TEXT("Dialogue: conversation ended."));
}

void ALearningToCodePlayerController::ApplyDialogueShot(const FDialogueNode& Node, const AActor* SpeakingNPC)
{
	// Exact placement wins: the row carries a camera position AND rotation
	// copied straight from the editor, so the shot is EXACTLY where it was
	// set up and pointed.
	bool bUseExact = Node.bUseCameraLocation;

	FVector CameraPosition;
	FRotator CameraRotation;

	if (bUseExact)
	{
		CameraPosition = Node.CameraLocation;
		CameraRotation = Node.CameraRotation;
	}
	else
	{
		// Preset shots: computed LIVE from where the two actors stand, so
		// one table row frames the scene no matter where the conversation
		// starts.
		if (Node.Shot == EDialogueShot::Default || SpeakingNPC == nullptr || GetPawn() == nullptr)
		{
			RestoreGameCamera();
			return;
		}

		const FVector NpcLocation = SpeakingNPC->GetActorLocation();
		const FVector PlayerLocation = GetPawn()->GetActorLocation();

		FVector ToNpc = NpcLocation - PlayerLocation;
		ToNpc.Z = 0.f;
		if (ToNpc.IsNearlyZero())
		{
			ToNpc = FVector::ForwardVector; // talking face-to-face at the same spot
		}
		ToNpc.Normalize();

		FVector LookAt = NpcLocation + FVector(0.f, 0.f, 100.f); // the merchant's "eyes"

		switch (Node.Shot)
		{
		case EDialogueShot::CloseUp:
			CameraPosition = NpcLocation - ToNpc * 160.f + FVector(0.f, 0.f, 60.f);
			break;

		case EDialogueShot::OverShoulder:
			CameraPosition = PlayerLocation - ToNpc * 120.f + FVector(0.f, 0.f, 80.f);
			break;

		case EDialogueShot::Wide:
			CameraPosition = (NpcLocation + PlayerLocation) * 0.5f - ToNpc * 350.f + FVector(0.f, 0.f, 260.f);
			LookAt = (NpcLocation + PlayerLocation) * 0.5f + FVector(0.f, 0.f, 50.f);
			break;

		default:
			RestoreGameCamera();
			return;
		}

		CameraRotation = (LookAt - CameraPosition).Rotation();
	}

	// One camera actor for the whole conversation, moved between shots.
	if (DialogueCameraActor == nullptr)
	{
		FActorSpawnParameters SpawnInfo;
		SpawnInfo.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		DialogueCameraActor = GetWorld()->SpawnActor<ACameraActor>(
			ACameraActor::StaticClass(), FTransform::Identity, SpawnInfo);
	}

	if (DialogueCameraActor == nullptr)
	{
		return;
	}

	DialogueCameraActor->SetActorLocationAndRotation(CameraPosition, CameraRotation);

	// INSTANT cut (blend time 0). An eased 0.4s glide read like a drone
	// shot; conversations cut like film — hard jump from beat to beat.
	SetViewTargetWithBlend(DialogueCameraActor, 0.f);

	// Debug-friendly: print the EXACT numbers the row carried, so a bad
	// paste shows up immediately in the log.
	UE_LOG(LogTemp, Display, TEXT("Dialogue: camera cut — %s location %s rotation %s."),
		bUseExact ? TEXT("EXACT") : TEXT("preset"),
		*CameraPosition.ToString(), *CameraRotation.ToString());
}

void ALearningToCodePlayerController::StagePlayerAt(const FVector& Location, const FRotator& Rotation)
{
	if (APawn* MyPawn = GetPawn())
	{
		if (!bHasDialogueReturnLocation)
		{
			DialogueReturnLocation = MyPawn->GetActorLocation();
			DialogueReturnRotation = MyPawn->GetActorRotation();
			bHasDialogueReturnLocation = true;
		}
	}

	// The move happens on the server so every player sees the cube snap
	// into position (and it can't be faked by a client).
	ServerSnapPawnTo(Location, Rotation);
}

void ALearningToCodePlayerController::ServerSnapPawnTo_Implementation(const FVector& Location, const FRotator& Rotation)
{
	if (APawn* MyPawn = GetPawn())
	{
		// Teleport = no physics sweep, no pushing through the floor.
		MyPawn->TeleportTo(Location, Rotation, false, false);
	}
}

void ALearningToCodePlayerController::StageNPCAt(AActor* NPC, const FVector& Location, const FRotator& Rotation)
{
	if (NPC == nullptr)
	{
		return;
	}

	if (!StagedNPC.IsValid())
	{
		StagedNPC = NPC;
		StagedNPCOriginalTransform = NPC->GetActorTransform();
	}

	// The NPC belongs to the server — ask it nicely over an RPC.
	ServerStageActor(NPC, FTransform(Rotation, Location));
}

void ALearningToCodePlayerController::ServerStageActor_Implementation(AActor* ActorToMove, const FTransform& NewTransform)
{
	// Trust but verify: only move actors that are really in this world.
	if (ActorToMove != nullptr && ActorToMove->GetWorld() == GetWorld())
	{
		ActorToMove->SetActorTransform(NewTransform, false, nullptr, ETeleportType::TeleportPhysics);
	}
}

void ALearningToCodePlayerController::HideOtherPlayers()
{
	if (HiddenForDialogueActors.Num() > 0)
	{
		return; // already hidden for this conversation
	}

	// Every player has a (replicated) PlayerController on this machine too,
	// so iterate those — works on the server AND on clients.
	for (APlayerController* OtherPC : TActorRange<APlayerController>(GetWorld()))
	{
		if (OtherPC == nullptr || OtherPC == this)
		{
			continue;
		}

		if (APawn* OtherPawn = OtherPC->GetPawn())
		{
			OtherPawn->SetActorHiddenInGame(true);
			HiddenForDialogueActors.Add(OtherPawn);
		}
	}

	if (HiddenForDialogueActors.Num() > 0)
	{
		UE_LOG(LogTemp, Display, TEXT("Dialogue: hid %d other player(s) for the shot."),
			HiddenForDialogueActors.Num());
	}
}

void ALearningToCodePlayerController::UnhideOtherPlayers()
{
	for (AActor* Actor : HiddenForDialogueActors)
	{
		if (Actor != nullptr)
		{
			Actor->SetActorHiddenInGame(false);
		}
	}
	HiddenForDialogueActors.Reset();
}

void ALearningToCodePlayerController::ApplyDialogueAppearance(const FDialogueNode& Node, AActor* SpeakingNPC)
{
	// The player's body for this beat.
	if (APlayerCharacter* MyCube = GetPawn<APlayerCharacter>())
	{
		MyCube->SetDialogueAppearance(Node.PlayerModel, Node.PlayerAnimation, Node.PlayerModelTint);
	}

	// The NPC's body for this beat.
	if (ANPC* Npc = Cast<ANPC>(SpeakingNPC))
	{
		Npc->SetDialogueAppearance(Node.NPCModel, Node.NPCAnimation, Node.NPCModelTint);
	}
}

void ALearningToCodePlayerController::RestoreGameCamera()
{
	if (DialogueCameraActor == nullptr)
	{
		return; // never left the pawn — nothing to hand back
	}

	// INSTANT cut back (blend time 0) — an eased glide back to the chase
	// camera looked like a robot arm returning to home position.
	SetViewTargetWithBlend(GetPawn(), 0.f);
	// The camera actor stays hidden in the world for the next conversation.
}

void ALearningToCodePlayerController::ReportReputationChange(int32 Delta)
{
	// Forward to the PlayerState's Server RPC. GetPlayerState<T> finds
	// ours because the GameMode registered it as PlayerStateClass.
	if (ALearningToCodePlayerState* RepState = GetPlayerState<ALearningToCodePlayerState>())
	{
		RepState->ServerReportReputationChange(Delta);
	}
}

void ALearningToCodePlayerController::SetLanguage(const FString& CultureCode)
{
	if (!IsLocalPlayerController())
	{
		return;
	}

	// 5.8's runtime language switch: reloads the locres for that culture
	// and re-resolves every FText display string. (If no .locres exists
	// for the culture, everything simply falls back to the source text.)
	FTextLocalizationManager::Get().EnableGameLocalizationPreview(CultureCode);
	UE_LOG(LogTemp, Display, TEXT("Dialogue: language switched to '%s'."), *CultureCode);

	// Text already on screen was resolved in the OLD language — nudge
	// an open conversation to re-display itself in the new one.
	if (IsDialogueOpen())
	{
		ActiveDialogueWidget->ReloadCurrentNode();
	}
}

// TEMP: proves the whole quest flag pipeline with one console command.
void ALearningToCodePlayerController::TestQuestFlag()
{
	if (!IsLocalPlayerController())
	{
		return;
	}

	if (ALearningToCodePlayerState* State = GetPlayerState<ALearningToCodePlayerState>())
	{
		UE_LOG(LogTemp, Display, TEXT("Quest: TestQuestFlag — asking the server to learn 'AutoTestFlag'."));
		State->ServerAddQuestFlag(TEXT("AutoTestFlag"));
	}
}

void ALearningToCodePlayerController::StartDialogue()
{
	// Exec command — runs locally on whoever typed it.
	if (!IsLocalPlayerController())
	{
		return;
	}

	UWorld* World = GetWorld();
	if (World == nullptr)
	{
		return;
	}

	// Nearest NPC that actually has a conversation.
	ANPC* BestNPC = nullptr;
	float BestDistSq = TNumericLimits<float>::Max();
	const APawn* MyPawn = GetPawn();

	for (TActorIterator<ANPC> It(World); It; ++It)
	{
		ANPC* NPC = *It;
		if (!NPC->Dialogue || !NPC->Dialogue->ConversationTable)
		{
			continue;
		}

		const float DistSq = MyPawn
			? FVector::DistSquared(NPC->GetActorLocation(), MyPawn->GetActorLocation())
			: 0.f; // no pawn yet: just take the first one we find
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			BestNPC = NPC;
		}
	}

	if (BestNPC)
	{
		// Same reputation-aware greeting choice as the E-key path
		// (which does it server-side in ServerInteract).
		OpenDialogue(BestNPC->Dialogue->ConversationTable,
			BestNPC->Dialogue->PickStartNodeForPlayer(this), BestNPC);
		return;
	}

	// No NPC yet — the -ExecCmds="StartDialogue" test path can fire before
	// the map's actors exist. Retry once a second, give up after 30 tries.
	UE_LOG(LogTemp, Display, TEXT("Dialogue: no conversing NPC found yet — retrying."));

	TWeakObjectPtr<ALearningToCodePlayerController> WeakThis(this);
	TSharedPtr<int32> Retries = MakeShared<int32>();

	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda(
		[WeakThis, Retries](float) -> bool
		{
			++(*Retries);
			ALearningToCodePlayerController* PC = WeakThis.Get();

			if (*Retries > 30 || PC == nullptr || PC->IsDialogueOpen())
			{
				return false; // stop retrying
			}

			if (UWorld* W = PC->GetWorld())
			{
				for (TActorIterator<ANPC> It(W); It; ++It)
				{
					if ((*It)->Dialogue && (*It)->Dialogue->ConversationTable)
					{
						PC->OpenDialogue((*It)->Dialogue->ConversationTable,
							(*It)->Dialogue->PickStartNodeForPlayer(PC), *It);
						return false; // done
					}
				}
			}

			return true; // keep retrying
		}));
}
