// MainMenuWidget.cpp

#include "UI/MainMenuWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Game/LearningToCodeGameInstance.h"

void UMainMenuWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	// No designer tree (WBP_MainMenu missing)? Build one so the menu works
	// out of the box anyway.
	if (WidgetTree && WidgetTree->RootWidget == nullptr)
	{
		BuildFallbackTree();
	}

	// Listen for status updates from the session logic.
	if (ULearningToCodeGameInstance* GameInstance = GetGameInstance<ULearningToCodeGameInstance>())
	{
		GameInstance->OnMenuStatus.AddDynamic(this, &UMainMenuWidget::HandleMenuStatus);
	}

	if (HostButton)
	{
		HostButton->OnClicked.AddDynamic(this, &UMainMenuWidget::HandleHostClicked);
	}
	if (JoinButton)
	{
		JoinButton->OnClicked.AddDynamic(this, &UMainMenuWidget::HandleJoinClicked);
	}
}

void UMainMenuWidget::HandleHostClicked()
{
	if (ULearningToCodeGameInstance* GameInstance = GetGameInstance<ULearningToCodeGameInstance>())
	{
		GameInstance->HostGame();
	}
}

void UMainMenuWidget::HandleJoinClicked()
{
	if (ULearningToCodeGameInstance* GameInstance = GetGameInstance<ULearningToCodeGameInstance>())
	{
		GameInstance->JoinGame();
	}
}

void UMainMenuWidget::HandleMenuStatus(const FString& Status, bool bBusy)
{
	if (StatusText)
	{
		StatusText->SetText(FText::FromString(Status));
	}
	// Grey the buttons out while an operation is in flight.
	if (HostButton)
	{
		HostButton->SetIsEnabled(!bBusy);
	}
	if (JoinButton)
	{
		JoinButton->SetIsEnabled(!bBusy);
	}
}

void UMainMenuWidget::BuildFallbackTree()
{
	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("MenuBox"));
	WidgetTree->RootWidget = Box;

	UTextBlock* Title = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TitleText"));
	Title->SetText(FText::FromString(TEXT("LEARNING TO CODE")));
	Title->SetFontSize(48.f);
	Box->AddChildToVerticalBox(Title);

	HostButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("HostButton"));
	UTextBlock* HostLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("HostButtonLabel"));
	HostLabel->SetText(FText::FromString(TEXT("Host Game")));
	HostButton->AddChild(HostLabel);
	Box->AddChildToVerticalBox(HostButton);

	JoinButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("JoinButton"));
	UTextBlock* JoinLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("JoinButtonLabel"));
	JoinLabel->SetText(FText::FromString(TEXT("Join Game")));
	JoinButton->AddChild(JoinLabel);
	Box->AddChildToVerticalBox(JoinButton);

	StatusText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("StatusText"));
	Box->AddChildToVerticalBox(StatusText);
}
