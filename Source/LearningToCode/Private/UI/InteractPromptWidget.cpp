// InteractPromptWidget.cpp

#include "UI/InteractPromptWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"

UInteractPromptWidget::UInteractPromptWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PromptText = FText::FromString(TEXT("Press E to Interact"));
	TextColor = FLinearColor::White;
	FontSize = 24;
}

void UInteractPromptWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	// Build the UI tree in code:
	//   VerticalBox (root)
	//      └── TextBlock ("Press E to Interact")
	//
	// UUserWidget::WidgetTree is the container every UMG widget has; we
	// create children owned by it and mark the box as the root. A Blueprint
	// subclass can replace this entire tree in the designer — that's why we
	// only build it when no root exists yet.
	if (WidgetTree && WidgetTree->RootWidget == nullptr)
	{
		UVerticalBox* RootBox = NewObject<UVerticalBox>(WidgetTree, TEXT("RootBox"));
		UTextBlock* Text = NewObject<UTextBlock>(WidgetTree, TEXT("PromptTextBlock"));

		// Add the text to the box and center it horizontally.
		UVerticalBoxSlot* TextSlot = RootBox->AddChildToVerticalBox(Text);
		if (TextSlot)
		{
			TextSlot->SetHorizontalAlignment(HAlign_Center);
		}

		WidgetTree->RootWidget = RootBox;
		PromptTextBlock = Text;
	}

	ApplyTextStyle();
}

void UInteractPromptWidget::SetPromptText(const FText& NewText)
{
	PromptText = NewText;
	ApplyTextStyle();
}

void UInteractPromptWidget::ApplyTextStyle()
{
	if (PromptTextBlock)
	{
		PromptTextBlock->SetText(PromptText);
		PromptTextBlock->SetColorAndOpacity(FSlateColor(TextColor));

		// Fonts are structs: copy, modify, set back.
		FSlateFontInfo Font = PromptTextBlock->GetFont();
		Font.Size = FontSize;
		PromptTextBlock->SetFont(Font);
	}
}
