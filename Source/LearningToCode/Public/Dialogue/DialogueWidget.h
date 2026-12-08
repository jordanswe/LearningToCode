// DialogueWidget.h
// The Mass Effect style dialogue UI:
//
//   - bottom panel : who is speaking + what they just said
//   - reply bars   : player choices stacked ABOVE the panel (ME 1's
//                    conversation wheel reimagined as a list), colored
//                    by tone: Friendly blue / Rude red / Neutral gray
//
// The reply bars are NOT authored in the widget blueprint — they are
// spawned from C++ at runtime (BuildWheel), one bar per choice, so any
// node with any number of choices lays itself out automatically.
//
// Keyboard: while the wheel is up, keys 1-9 pick the matching reply bar
// (gamepad-style play), and Escape ends the conversation.
//
// Multiplayer note: the conversation is LOCAL UI (like the interact
// prompt). Only the local player sees it; choices do not affect other
// players (yet).

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "Dialogue/ConversationTypes.h"
#include "DialogueWidget.generated.h"

class UCanvasPanel;
class UDataTable;
class UTextBlock;
class ALearningToCodePlayerController;

// A wheel segment: a UButton that knows which choice it stands for.
// UButton::OnClicked is a NO-ARGUMENT dynamic delegate (in 5.8 dynamic
// delegates can ONLY bind via AddDynamic — no lambdas), so rather than a
// shared handler that can't tell the segments apart, each button keeps
// its own index and forwards it to the widget when clicked.
UCLASS()
class UDialogueChoiceButton : public UButton
{
	GENERATED_BODY()

public:
	// Which entry of the current node's Choices this segment represents.
	int32 ChoiceIndex = INDEX_NONE;

	// The wheel that owns us (weak: the widget can die while clicks queue).
	TWeakObjectPtr<class UDialogueWidget> OwnerWidget;

	// Bound to OnClicked when the widget creates us. (Public because
	// AddDynamic takes its address from outside the class.)
	UFUNCTION()
	void HandleClicked();
};

UCLASS()
class LEARNINGTOCODE_API UDialogueWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UDialogueWidget(const FObjectInitializer& ObjectInitializer);

	// Advance the conversation with the wheel choice at the given index.
	// Called by the segment buttons.
	void HandleChoiceSelected(int32 Index);

	// The controller that opened this conversation. When the player picks
	// an ending, we hand the "close" back to the controller so it can
	// restore the game input mode. Set by the controller at creation.
	UPROPERTY(BlueprintReadWrite, Category = "Dialogue")
	ALearningToCodePlayerController* OwningController = nullptr;

	// Begin the conversation at the given row of the table.
	// SpeakingNPC is the actor we're talking to — the camera director
	// frames its shots around it.
	void StartDialogue(UDataTable* InTable, FName InStartNode, AActor* InSpeakingNPC);

	// Re-display the current beat — used after a language switch so the
	// on-screen text re-resolves through the new culture immediately.
	void ReloadCurrentNode();

protected:
	virtual void NativeOnInitialized() override;

	// Keyboard shortcuts while the wheel is open: 1-9 pick a reply,
	// Escape ends the conversation. The controller focuses this widget
	// when the dialogue opens, so Slate routes key events here first.
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	// ----- Widget tree parts (created by the commandlet-built
	// WBP_DialogueWheel, or by BuildFallbackTree below) -----

	// NPC name above the subtitle.
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> NpcNameText;

	// What the NPC just said.
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> NpcTextBlock;

	// Fullscreen canvas the wheel buttons are spawned into.
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UCanvasPanel> ChoiceContainer;

private:
	// Show one beat of the conversation: NPC text + rebuilt wheel.
	void ShowNode(FName RowName);

	// Spawn one round, tone-colored button per choice, arranged in a
	// circle around the screen center.
	void BuildWheel(const FDialogueNode& Node);

	// Build the whole widget tree in C++ when no blueprint exists.
	void BuildFallbackTree();

	// The conversation we're running.
	UPROPERTY()
	TObjectPtr<UDataTable> ConversationTable;

	// The row currently displayed (for ReloadCurrentNode).
	FName CurrentRowName;

	// Who we're talking to (weak: the NPC could be destroyed mid-chat).
	TWeakObjectPtr<AActor> SpeakingNPC;

	// The choices of the node currently displayed.
	TArray<FDialogueChoice> CurrentChoices;
};
