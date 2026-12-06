// DialogueWidget.cpp
// Implementation of the radial dialogue wheel. See DialogueWidget.h for
// the design overview.

#include "Dialogue/DialogueWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/DataTable.h"
#include "Input/Events.h"
#include "InputCoreTypes.h" // EKeys (the named key constants)
#include "Player/LearningToCodePlayerController.h"

#define LOCTEXT_NAMESPACE "UDialogueWidget"

namespace DialogueWheel
{
	// Minimum width of a reply bar (the label reserves this, so all bars
	// come out the same width regardless of text length).
	constexpr float BarMinWidth = 640.f;

	// Segment background colors per tone.
	FLinearColor ToneColor(EDialogueTone Tone)
	{
		switch (Tone)
		{
		case EDialogueTone::Friendly:
			return FLinearColor(0.05f, 0.35f, 0.85f, 0.95f); // warm blue
		case EDialogueTone::Rude:
			return FLinearColor(0.75f, 0.08f, 0.08f, 0.95f); // harsh red
		default:
			return FLinearColor(0.16f, 0.16f, 0.18f, 0.92f); // neutral gray
		}
	}
}

// ---------------------------------------------------------------------
// Lifecycle
// ---------------------------------------------------------------------

UDialogueWidget::UDialogueWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// CRITICAL for the number-key shortcuts: in 5.8 a plain C++ UUserWidget
	// defaults bIsFocusable = FALSE (the UMG editor turns it on for new
	// assets, but our commandlet-built widget and the C++ fallback never
	// do). An unfocusable widget can never receive keyboard events, so
	// NativeOnKeyDown below would never fire. (Must be set at construction
	// time — it is not modifiable at runtime.)
	SetIsFocusable(true);
}

void UDialogueWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	// Same safety net as the main menu widget: if the widget blueprint
	// (WBP_DialogueWheel) is missing, the tree we build here still works.
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildFallbackTree();
	}
}

void UDialogueWidget::StartDialogue(UDataTable* InTable, FName InStartNode)
{
	ConversationTable = InTable;
	ShowNode(InStartNode);
}

void UDialogueWidget::ReloadCurrentNode()
{
	if (!CurrentRowName.IsNone())
	{
		ShowNode(CurrentRowName);
	}
}

// ---------------------------------------------------------------------
// Conversation flow
// ---------------------------------------------------------------------

void UDialogueWidget::ShowNode(FName RowName)
{
	if (!ConversationTable)
	{
		return;
	}

	const FDialogueNode* Node = ConversationTable->FindRow<FDialogueNode>(
		RowName, TEXT("DialogueWidget"), /*bCheckRowIsCorrectStruct=*/false);

	if (Node == nullptr)
	{
		// A bad NextNode shouldn't soft-lock the player in a blank screen.
		UE_LOG(LogTemp, Warning, TEXT("Dialogue: row '%s' not found in %s — ending conversation."),
			*RowName.ToString(), *ConversationTable->GetName());
		if (OwningController)
		{
			OwningController->CloseDialogue();
		}
		return;
	}

	CurrentRowName = RowName;

	// The text preview in this log is the LOCALIZED display string — with a
	// .locres loaded for the active culture, French (or any language)
	// shows up here, which is how the headless test verifies localization.
	UE_LOG(LogTemp, Display, TEXT("Dialogue: showing node '%s' (%d choices) — \"%s\""),
		*RowName.ToString(), Node->Choices.Num(), *Node->Text.ToString());

	if (NpcNameText)
	{
		NpcNameText->SetText(Node->SpeakerName);
	}
	if (NpcTextBlock)
	{
		NpcTextBlock->SetText(Node->Text);
	}

	BuildWheel(*Node);
}

void UDialogueWidget::BuildWheel(const FDialogueNode& Node)
{
	if (!ChoiceContainer)
	{
		return;
	}

	// Wipe the previous beat's segments.
	ChoiceContainer->ClearChildren();
	CurrentChoices = Node.Choices;

	// A node with no replies still needs an exit — give it one.
	if (CurrentChoices.IsEmpty())
	{
		FDialogueChoice EndChoice;
		EndChoice.ChoiceText = LOCTEXT("EndConversation", "End Conversation");
		EndChoice.NextNode = NAME_None;
		EndChoice.Tone = EDialogueTone::Neutral;
		CurrentChoices.Add(EndChoice);
	}

	const int32 NumChoices = CurrentChoices.Num();

	// The replies stack as wide bars ABOVE the subtitle panel (the circle
	// layout put the bottom choice behind the text box). The stack is
	// anchored to the bottom-center, floating just over the panel, and
	// grows upward as beats add choices.
	UVerticalBox* Stack = WidgetTree->ConstructWidget<UVerticalBox>(
		UVerticalBox::StaticClass(), TEXT("ChoiceStack"));
	if (UCanvasPanelSlot* StackSlot = ChoiceContainer->AddChildToCanvas(Stack))
	{
		StackSlot->SetAnchors(FAnchors(0.5f, 1.f));
		StackSlot->SetAlignment(FVector2D(0.5f, 1.f));
		StackSlot->SetPosition(FVector2D(0.f, -280.f)); // just above the panel (bottom -40, height 220)
		StackSlot->SetAutoSize(true);
	}

	for (int32 i = 0; i < NumChoices; ++i)
	{
		const FDialogueChoice& Choice = CurrentChoices[i];

		// --- the reply bar (knows its own choice index) ---
		UDialogueChoiceButton* Segment = WidgetTree->ConstructWidget<UDialogueChoiceButton>(
			UDialogueChoiceButton::StaticClass(),
			*FString::Printf(TEXT("Choice_%d"), i));
		Segment->SetBackgroundColor(DialogueWheel::ToneColor(Choice.Tone));
		Segment->ChoiceIndex = i;
		Segment->OwnerWidget = this;

		// --- its label: hotkey number + reply text, left-aligned ---
		UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(
			UTextBlock::StaticClass(),
			*FString::Printf(TEXT("ChoiceText_%d"), i));

		// "1. Who are you?" — the number is a FORMAT, not part of the
		// translation, so translators never have to touch it.
		Label->SetText(FText::Format(
			LOCTEXT("HotkeyChoice", "{0}. {1}"),
			FText::AsNumber(i + 1), Choice.ChoiceText));
		Label->SetColorAndOpacity(FLinearColor::White);
		Label->SetFontSize(15.f);
		Label->SetJustification(ETextJustify::Left);
		Label->SetAutoWrapText(true);
		Label->SetMinDesiredWidth(DialogueWheel::BarMinWidth); // same width for every bar

		// 5.8 UButton has no padding property — inset the label via the
		// button content slot's padding instead.
		if (UButtonSlot* LabelSlot = Cast<UButtonSlot>(Segment->AddChild(Label)))
		{
			LabelSlot->SetPadding(FMargin(18.f, 12.f));
		}

		// --- stack it above the panel, small gap between bars ---
		if (UVerticalBoxSlot* ItemSlot = Stack->AddChildToVerticalBox(Segment))
		{
			ItemSlot->SetPadding(FMargin(0.f, 4.f));
		}

		// Dynamic binding: the button forwards its index to us.
		Segment->OnClicked.AddDynamic(Segment, &UDialogueChoiceButton::HandleClicked);
	}
}

void UDialogueChoiceButton::HandleClicked()
{
	if (UDialogueWidget* Owner = OwnerWidget.Get())
	{
		Owner->HandleChoiceSelected(ChoiceIndex);
	}
}

FReply UDialogueWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	// The controller focuses this widget when a dialogue opens, so Slate
	// sends key presses here before the game sees them.
	const FKey& Key = InKeyEvent.GetKey();

	// Escape = walk away (Mass Effect style).
	if (Key == EKeys::Escape)
	{
		if (OwningController)
		{
			OwningController->CloseDialogue();
		}
		return FReply::Handled();
	}

	// Number row 1-9 = pick that reply bar (gamepad-style play).
	static const FKey NumberKeys[] = {
		EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five,
		EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine
	};

	for (int32 i = 0; i < UE_ARRAY_COUNT(NumberKeys); ++i)
	{
		if (Key == NumberKeys[i])
		{
			if (i < CurrentChoices.Num())
			{
				HandleChoiceSelected(i);
			}
			return FReply::Handled(); // swallow it even if no choice there
		}
	}

	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UDialogueWidget::HandleChoiceSelected(int32 Index)
{
	if (!CurrentChoices.IsValidIndex(Index))
	{
		return;
	}

	const FDialogueChoice& Choice = CurrentChoices[Index];

	UE_LOG(LogTemp, Display, TEXT("Dialogue: player chose '%s' (tone %d)."),
		*Choice.ChoiceText.ToString(), static_cast<int32>(Choice.Tone));

	// Reputation: tell the controller what attitude we just picked. It
	// forwards to the PlayerState's Server RPC — the server bumps the
	// score and writes the ledger to disk.
	if (OwningController && Choice.Tone != EDialogueTone::Neutral)
	{
		OwningController->ReportDialogueTone(Choice.Tone);
	}

	if (Choice.NextNode.IsNone())
	{
		// Hand the close back to the controller (it owns input mode).
		if (OwningController)
		{
			OwningController->CloseDialogue();
		}
	}
	else
	{
		ShowNode(Choice.NextNode);
	}
}

// ---------------------------------------------------------------------
// Fallback tree (used when WBP_DialogueWheel doesn't exist)
// ---------------------------------------------------------------------

void UDialogueWidget::BuildFallbackTree()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(
		UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
	WidgetTree->RootWidget = Root;

	// Fullscreen canvas for the wheel.
	ChoiceContainer = WidgetTree->ConstructWidget<UCanvasPanel>(
		UCanvasPanel::StaticClass(), TEXT("ChoiceContainer"));
	if (UCanvasPanelSlot* ContainerSlot = Root->AddChildToCanvas(ChoiceContainer))
	{
		ContainerSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		ContainerSlot->SetOffsets(FMargin(0.f));
	}

	// Bottom subtitle panel.
	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(
		UBorder::StaticClass(), TEXT("NpcPanel"));
	Panel->SetBrushColor(FLinearColor(0.02f, 0.02f, 0.05f, 0.85f));
	Panel->SetPadding(FMargin(24.f, 16.f));
	if (UCanvasPanelSlot* PanelSlot = Root->AddChildToCanvas(Panel))
	{
		PanelSlot->SetAnchors(FAnchors(0.5f, 1.f));
		PanelSlot->SetAlignment(FVector2D(0.5f, 1.f));
		PanelSlot->SetPosition(FVector2D(0.f, -40.f));
		PanelSlot->SetSize(FVector2D(1000.f, 220.f));
	}

	UVerticalBox* Stack = WidgetTree->ConstructWidget<UVerticalBox>(
		UVerticalBox::StaticClass(), TEXT("NpcStack"));
	Panel->SetContent(Stack);

	NpcNameText = WidgetTree->ConstructWidget<UTextBlock>(
		UTextBlock::StaticClass(), TEXT("NpcNameText"));
	NpcNameText->SetText(LOCTEXT("DefaultSpeaker", "NPC"));
	NpcNameText->SetColorAndOpacity(FLinearColor(0.3f, 0.85f, 1.f));
	NpcNameText->SetFontSize(22.f);
	Stack->AddChild(NpcNameText);

	NpcTextBlock = WidgetTree->ConstructWidget<UTextBlock>(
		UTextBlock::StaticClass(), TEXT("NpcTextBlock"));
	NpcTextBlock->SetColorAndOpacity(FLinearColor::White);
	NpcTextBlock->SetFontSize(17.f);
	NpcTextBlock->SetAutoWrapText(true);
	Stack->AddChild(NpcTextBlock);
}

#undef LOCTEXT_NAMESPACE
