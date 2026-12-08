// ReputationHudWidget.cpp

#include "UI/ReputationHudWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Player/LearningToCodePlayerController.h"
#include "Player/LearningToCodePlayerState.h"

#define LOCTEXT_NAMESPACE "UReputationHudWidget"

void UReputationHudWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	// Build the whole tree in code:
	//   [panel]                      top-right corner
	//     REPUTATION                 (dim header)
	//     Friendly: N                (blue)
	//     Rude: N                    (red)
	//     <standing line>            (white, changes with score)
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(
		UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
	WidgetTree->RootWidget = Root;

	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(
		UBorder::StaticClass(), TEXT("HudPanel"));
	Panel->SetBrushColor(FLinearColor(0.02f, 0.02f, 0.05f, 0.55f));
	Panel->SetPadding(FMargin(14.f, 10.f));
	if (UCanvasPanelSlot* PanelSlot = Root->AddChildToCanvas(Panel))
	{
		PanelSlot->SetAnchors(FAnchors(1.f, 0.f));
		PanelSlot->SetAlignment(FVector2D(1.f, 0.f));
		PanelSlot->SetPosition(FVector2D(-20.f, 20.f));
		PanelSlot->SetAutoSize(true);
	}

	UVerticalBox* Stack = WidgetTree->ConstructWidget<UVerticalBox>(
		UVerticalBox::StaticClass(), TEXT("HudStack"));
	Panel->SetContent(Stack);

	auto MakeLabel = [this, Stack](FName Name, const FText& Initial, const FLinearColor& Color, float Size)
	{
		UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(
			UTextBlock::StaticClass(), Name);
		Label->SetText(Initial);
		Label->SetColorAndOpacity(Color);
		Label->SetFontSize(Size);
		Stack->AddChildToVerticalBox(Label);
		return Label;
	};

	MakeLabel(TEXT("HeaderText"), LOCTEXT("HudHeader", "REPUTATION"),
		FLinearColor(0.7f, 0.7f, 0.75f, 0.8f), 12.f);

	FriendlyText = MakeLabel(TEXT("FriendlyText"),
		FText::Format(LOCTEXT("FriendlyFormat", "Friendly: {0}"), FText::AsNumber(0)),
		FLinearColor(0.35f, 0.7f, 1.f), 14.f);

	RudeText = MakeLabel(TEXT("RudeText"),
		FText::Format(LOCTEXT("RudeFormat", "Rude: {0}"), FText::AsNumber(0)),
		FLinearColor(1.f, 0.45f, 0.4f), 14.f);

	StandingText = MakeLabel(TEXT("StandingText"),
		LOCTEXT("StandingUnknown", "Still unknown around here"),
		FLinearColor::White, 12.f);
}

void UReputationHudWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if (!OwningController)
	{
		return;
	}

	// The PlayerState exists from the moment you connect; the points on it
	// are replicated from the server, so this is a pure client-side read.
	if (const ALearningToCodePlayerState* Player =
		OwningController->GetPlayerState<ALearningToCodePlayerState>())
	{
		Refresh(Player->FriendlyPoints, Player->RudePoints);
	}
}

void UReputationHudWidget::Refresh(int32 Friendly, int32 Rude)
{
	if (Friendly == LastFriendly && Rude == LastRude)
	{
		return; // nothing changed — skip the re-formatting
	}
	LastFriendly = Friendly;
	LastRude = Rude;

	if (FriendlyText)
	{
		FriendlyText->SetText(FText::Format(
			LOCTEXT("FriendlyFormat", "Friendly: {0}"), FText::AsNumber(Friendly)));
	}
	if (RudeText)
	{
		RudeText->SetText(FText::Format(
			LOCTEXT("RudeFormat", "Rude: {0}"), FText::AsNumber(Rude)));
	}

	// Standing word matches the greeting thresholds: cross +2 and the
	// merchants greet you warmly, cross -2 and they don't.
	if (StandingText)
	{
		const int32 Score = Friendly - Rude;
		FText Standing;

		if (Score >= FriendlyStandingThreshold)
		{
			Standing = LOCTEXT("StandingKind", "Known as kind");
			StandingText->SetColorAndOpacity(FLinearColor(0.35f, 0.7f, 1.f));
		}
		else if (Score <= RudeStandingThreshold)
		{
			Standing = LOCTEXT("StandingRude", "Known as rude");
			StandingText->SetColorAndOpacity(FLinearColor(1.f, 0.45f, 0.4f));
		}
		else
		{
			Standing = LOCTEXT("StandingUnknown", "Still unknown around here");
			StandingText->SetColorAndOpacity(FLinearColor::White);
		}

		StandingText->SetText(Standing);
	}
}

#undef LOCTEXT_NAMESPACE
