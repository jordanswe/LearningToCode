// CreateInteractPromptWidgetCommandlet.cpp

#include "Editor/CreateInteractPromptWidgetCommandlet.h"

#if WITH_EDITOR

#include "UI/InteractPromptWidget.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Engine/Blueprint.h"                 // EBlueprintType
#include "Kismet2/KismetEditorUtilities.h"    // CompileBlueprint
#include "KismetCompilerModule.h"             // EBlueprintCompileOptions
#include "Misc/PackageName.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "WidgetBlueprint.h"
#include "WidgetBlueprintFactory.h"

int32 UCreateInteractPromptWidgetCommandlet::Main(const FString& Params)
{
	// Let the base commandlet parse the usual flags (-unattended etc.).
	Super::Main(Params);

	const FString PackageName = TEXT("/Game/UI/WBP_InteractPrompt");

	// Idempotent: if the asset already exists, leave it alone — delete
	// Content/UI/WBP_InteractPrompt.uasset to regenerate from scratch.
	if (FPackageName::DoesPackageExist(PackageName))
	{
		UE_LOG(LogTemp, Display, TEXT("WBP_InteractPrompt already exists — nothing to do."));
		return 0;
	}

	// The package (file) that will hold the asset.
	UPackage* Package = CreatePackage(*PackageName);
	if (Package == nullptr)
	{
		return 1;
	}
	Package->FullyLoad();

	// Use the SAME factory the editor's "New Widget Blueprint" menu uses,
	// parented to our C++ widget class. It also creates the default root
	// panel (CanvasPanel) but does not compile — we do that below.
	UWidgetBlueprintFactory* Factory = NewObject<UWidgetBlueprintFactory>();
	Factory->ParentClass = UInteractPromptWidget::StaticClass();
	Factory->BlueprintType = BPTYPE_Normal;

	UWidgetBlueprint* WidgetBP = Cast<UWidgetBlueprint>(Factory->FactoryCreateNew(
		UWidgetBlueprint::StaticClass(), Package, TEXT("WBP_InteractPrompt"),
		RF_Public | RF_Standalone | RF_Transactional, nullptr, nullptr));

	if (WidgetBP == nullptr || WidgetBP->WidgetTree == nullptr)
	{
		UE_LOG(LogTemp, Error, TEXT("Failed to create the Widget Blueprint."));
		return 1;
	}

	// Designer tree: the factory's CanvasPanel root + one TextBlock.
	// The name "PromptTextBlock" MATTERS: the C++ parent class has a
	// BindWidgetOptional member with that exact name, so the NPC can push
	// per-NPC text / color / font size onto this designer-created label.
	UCanvasPanel* RootCanvas = Cast<UCanvasPanel>(WidgetBP->WidgetTree->RootWidget);
	if (RootCanvas == nullptr)
	{
		RootCanvas = WidgetBP->WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
		WidgetBP->WidgetTree->RootWidget = RootCanvas;
	}

	UTextBlock* Label = WidgetBP->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("PromptTextBlock"));
	if (UCanvasPanelSlot* LabelSlot = RootCanvas->AddChildToCanvas(Label))
	{
		LabelSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f)); // stretch to fill the label area
		LabelSlot->SetAlignment(FVector2D(0.5f, 0.5f));      // center the text inside it
		LabelSlot->SetPosition(FVector2D::ZeroVector);
	}
	Label->SetText(FText::FromString(TEXT("Press E to Interact")));

	// Compile: bakes the designer tree into the generated class — exactly
	// what pressing "Compile" in the UMG designer does. SkipGarbageCollection
	// matches what asset commandlets do (no editor GC to worry about).
	FKismetEditorUtilities::CompileBlueprint(WidgetBP, EBlueprintCompileOptions::SkipGarbageCollection);

	// Register with the asset registry and save the .uasset to disk.
	FAssetRegistryModule::AssetCreated(WidgetBP);
	Package->SetDirtyFlag(true);

	const FString Filename = FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetAssetPackageExtension());
	FSavePackageArgs SaveArgs;
	SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
	const bool bSaved = UPackage::SavePackage(Package, WidgetBP, *Filename, SaveArgs);

	UE_LOG(LogTemp, Display, TEXT("WBP_InteractPrompt %s -> %s"), bSaved ? TEXT("saved") : TEXT("SAVE FAILED"), *Filename);
	return bSaved ? 0 : 1;
}

#endif // WITH_EDITOR
