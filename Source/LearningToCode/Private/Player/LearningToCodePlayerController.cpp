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

	// Hand the camera back to the pawn.
	RestoreGameCamera();

	// If staging moved the player around for the shots, put them back
	// exactly where they walked up to the NPC (spot AND rotation).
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

	// Teammates come back on screen.
	UnhideOtherPlayers();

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

void ALearningToCodePlayerController::RestoreGameCamera()
{
	if (DialogueCameraActor == nullptr)
	{
		return; // never left the pawn — nothing to hand back
	}

	SetViewTargetWithBlend(GetPawn(), 0.4f, EViewTargetBlendFunction::VTBlend_EaseInOut, 0.2f);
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
