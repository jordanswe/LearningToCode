// DialogueWidget.h
// The Mass Effect style dialogue UI:
//
//   - bottom panel : who is speaking + what they just said
//   - reply bars   : player choices stacked ABOVE the panel (ME 1's
//                    conversation wheel reimagined as a list), colored
//                    by tone: Paragon blue / Renegade red / Neutral gray
//
// The reply bars are NOT authored in the widget blueprint — they are
// spawned from C++ at runtime (BuildWheel), one bar per choice, so any
// node with any number of choices lays itself out automatically.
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
	// Advance the conversation with the wheel choice at the given index.
	// Called by the segment buttons.
	void HandleChoiceSelected(int32 Index);

	// The controller that opened this conversation. When the player picks
	// an ending, we hand the "close" back to the controller so it can
	// restore the game input mode. Set by the controller at creation.
	UPROPERTY(BlueprintReadWrite, Category = "Dialogue")
	ALearningToCodePlayerController* OwningController = nullptr;

	// Begin the conversation at the given row of the table.
	void StartDialogue(UDataTable* InTable, FName InStartNode);

	// Re-display the current beat — used after a language switch so the
	// on-screen text re-resolves through the new culture immediately.
	void ReloadCurrentNode();

protected:
	virtual void NativeOnInitialized() override;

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

	// The choices of the node currently displayed.
	TArray<FDialogueChoice> CurrentChoices;
};
