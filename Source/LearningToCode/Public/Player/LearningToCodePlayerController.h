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
	UFUNCTION(Client, Reliable)
	void ClientOpenDialogue(UDataTable* ConversationTable, FName StartNode);

	// Open the wheel locally. Used by the RPC above AND by the
	// StartDialogue exec command below.
	void OpenDialogue(UDataTable* ConversationTable, FName StartNode);

	// Close the wheel and restore game input. The widget calls this when
	// the player picks an ending.
	UFUNCTION(BlueprintCallable)
	void CloseDialogue();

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

	// The dialogue widget calls this when the player picks a Friendly or
	// Rude reply. We forward to the PlayerState's Server RPC, so the
	// server (not the client!) decides the reputation numbers.
	void ReportDialogueTone(EDialogueTone Tone);

private:
	// The wheel's widget class: WBP_DialogueWheel if it exists,
	// otherwise the pure-C++ UDialogueWidget fallback.
	UPROPERTY()
	TSubclassOf<UDialogueWidget> DialogueWidgetClass;

	// The conversation currently on screen (null = none).
	UPROPERTY()
	TObjectPtr<UDialogueWidget> ActiveDialogueWidget;
};
