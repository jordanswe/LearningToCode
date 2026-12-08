// LearningToCodePlayerController.h
// One PlayerController exists per human player: on the server AND on that
// player's own client. That makes it the perfect place for "show this on
// MY screen" Client RPCs — the server calls the function, Unreal ships it
// over the network to exactly one player.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Dialogue/ConversationTypes.h" // EDialogueTone (ReportDialogueTone)
#include "LearningToCodePlayerController.generated.h"

class UDataTable;
class UDialogueWidget;

UCLASS()
class LEARNINGTOCODE_API ALearningToCodePlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ALearningToCodePlayerController();

	virtual void BeginPlay() override;

	// A "Client" RPC: the function body ALWAYS runs on the client machine.
	// When the server calls it, Unreal serializes the arguments and sends
	// them to the client that owns this controller. "Reliable" = the
	// network layer guarantees it arrives (a lost packet is resent).
	//
	// NOTE: UE 5.8 removed the old ClientReceiveString/ClientPrintString
	// helpers from APlayerController, so we roll our own.
	UFUNCTION(Client, Reliable)
	void ClientShowMessage(const FText& Message, float Duration);

	// ----- Dialogue (Mass Effect style wheel) -----

	// Client RPC: after the server validates an interaction with an NPC
	// that has a Conversation, it tells THIS player's client to open the
	// dialogue wheel. Only the interacting player ever sees it.
	// SpeakingNPC is the actor being talked to — the camera director frames
	// its shots around it.
	UFUNCTION(Client, Reliable)
	void ClientOpenDialogue(UDataTable* ConversationTable, FName StartNode, AActor* SpeakingNPC);

	// Open the wheel locally. Used by the RPC above AND by the
	// StartDialogue exec command below.
	void OpenDialogue(UDataTable* ConversationTable, FName StartNode, AActor* SpeakingNPC);

	// Close the wheel and restore game input. The widget calls this when
	// the player picks an ending.
	UFUNCTION(BlueprintCallable)
	void CloseDialogue();

	// ----- Cinematic camera shots (per dialogue row, see EDialogueShot) -----

	// Cut to this beat's camera: an exact CameraLocation/CameraLookAt
	// pasted from the editor if the row has one, otherwise the framed
	// preset from the Shot enum. Cuts are INSTANT (0.0s blend) — eased
	// blends looked like a drone on rails; real film edits are hard cuts.
	void ApplyDialogueShot(const FDialogueNode& Node, const AActor* SpeakingNPC);

	// Hand the camera back to the pawn (dialogue closed / Player Camera shot).
	void RestoreGameCamera();

	// Stage the player: snap the pawn to an exact spot AND rotation for a
	// beat (server-authoritative so everyone sees it). The first snap of a
	// conversation remembers where the player stood; CloseDialogue puts
	// them back there.
	void StagePlayerAt(const FVector& Location, const FRotator& Rotation);

	// Stage the NPC the same way (it is server-owned, so the move goes
	// through a Server RPC). Also restored on CloseDialogue.
	void StageNPCAt(AActor* NPC, const FVector& Location, const FRotator& Rotation);

	// Hide every OTHER player's cube while the conversation runs, so
	// wandering teammates don't block the shot. Local cosmetic only —
	// the others can still see you.
	void HideOtherPlayers();
	void UnhideOtherPlayers();

	// Swap the player's and the NPC's bodies for this beat's models and
	// start their talking animations (see FDialogueNode's Model fields).
	// Local cosmetic; CloseDialogue puts both cubes back.
	void ApplyDialogueAppearance(const FDialogueNode& Node, AActor* SpeakingNPC);

	// True while a conversation is open. The pawn checks this to freeze
	// movement and look input, Mass Effect style.
	bool IsDialogueOpen() const { return ActiveDialogueWidget != nullptr; }

	// Console command (type it in the ~ console, or pass
	// -ExecCmds="StartDialogue" on the command line — PlayTest.bat style
	// testing): opens a conversation with the nearest NPC that has one.
	UFUNCTION(Exec)
	void StartDialogue();

	// Console command: switch the display language at runtime, e.g.
	// "SetLanguage fr". Needs the translations compiled first
	// (-run=CompileTranslations). All FText re-resolves immediately;
	// an open conversation refreshes in the new language.
	UFUNCTION(Exec)
	void SetLanguage(const FString& CultureCode);

	// TEMP: exec — proves the quest flag write path (server RPC + save
	// file + replication) without needing to walk a whole conversation.
	UFUNCTION(Exec)
	void TestQuestFlag();

	// The dialogue widget calls this when the player picks a reply whose
	// row carries a ReputationChange number (+N nice / -N rude). We
	// forward to the PlayerState's Server RPC, so the server (not the
	// client!) decides the reputation numbers.
	void ReportReputationChange(int32 Delta);

private:
	// The wheel's widget class: WBP_DialogueWheel if it exists,
	// otherwise the pure-C++ UDialogueWidget fallback.
	UPROPERTY()
	TSubclassOf<UDialogueWidget> DialogueWidgetClass;

	// The conversation currently on screen (null = none).
	UPROPERTY()
	TObjectPtr<UDialogueWidget> ActiveDialogueWidget;

	// The reputation HUD for the local player (null on remote players).
	UPROPERTY()
	TObjectPtr<class UReputationHudWidget> ActiveReputationHud;

	// The virtual camera we spawn for dialogue shots (created on first
	// use, hidden when the conversation ends).
	UPROPERTY()
	TObjectPtr<class ACameraActor> DialogueCameraActor;

	// Server RPC: moves OUR pawn to an exact spot + rotation (player staging).
	UFUNCTION(Server, Reliable)
	void ServerSnapPawnTo(const FVector& Location, const FRotator& Rotation);

	// Server RPC: moves the staged NPC (the NPC is server-owned, so a
	// client can't just move it itself).
	UFUNCTION(Server, Reliable)
	void ServerStageActor(AActor* ActorToMove, const FTransform& NewTransform);

	// Where the player stood when staging first moved them (restored on
	// CloseDialogue).
	FVector DialogueReturnLocation = FVector::ZeroVector;
	FRotator DialogueReturnRotation = FRotator::ZeroRotator;
	bool bHasDialogueReturnLocation = false;

	// The NPC staging moved (if any) + its original transform, for restore.
	TWeakObjectPtr<AActor> StagedNPC;
	FTransform StagedNPCOriginalTransform;

	// Other players hidden for the shot (restored on CloseDialogue).
	UPROPERTY()
	TArray<TObjectPtr<AActor>> HiddenForDialogueActors;

	// Who we're talking to (for restoring their cube on CloseDialogue).
	TWeakObjectPtr<AActor> ActiveDialogueNPC;
};
