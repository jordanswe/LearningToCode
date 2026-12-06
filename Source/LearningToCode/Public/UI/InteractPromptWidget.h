// InteractPromptWidget.h
// The little "Press E to Interact" label that floats above an NPC.
//
// It is built 100% in C++ (no .uasset needed to work), BUT it is a normal
// UUserWidget: you can make a Blueprint subclass of it and restyle the
// whole thing in the UMG designer, or just tweak the exposed properties
// (text, color, font size) in the Details panel.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "InteractPromptWidget.generated.h"

class UTextBlock;

UCLASS(Blueprintable)
class LEARNINGTOCODE_API UInteractPromptWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	// UUserWidget's constructor takes an FObjectInitializer (the engine's
	// object-construction helper) — subclasses must pass it through.
	UInteractPromptWidget(const FObjectInitializer& ObjectInitializer);

	// The words shown on the label. Editable in the editor (Details panel
	// of the widget Blueprint, or on the C++ class defaults).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prompt")
	FText PromptText;

	// Text color.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prompt")
	FLinearColor TextColor;

	// Font size in pixels.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prompt", meta = (ClampMin = "6", ClampMax = "200"))
	int32 FontSize;

	// Called once when the widget is created. We assemble the visual tree
	// (a box containing one text block) here, entirely in code.
	virtual void NativeOnInitialized() override;

	// Change the displayed text at runtime — the NPC pushes its own
	// per-NPC InteractPromptText through this.
	void SetPromptText(const FText& NewText);

private:
	// The text element we created; may be null if a Blueprint subclass
	// replaced the whole tree.
	UPROPERTY(Transient, meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> PromptTextBlock;

	// Pushes PromptText / TextColor / FontSize onto the text block.
	void ApplyTextStyle();
};
