// CreateMainMenuContentCommandlet.cpp

#include "Editor/CreateMainMenuContentCommandlet.h"

#if WITH_EDITOR

#include "Game/MainMenuGameMode.h"
#include "UI/MainMenuWidget.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Engine/Blueprint.h"                 // EBlueprintType
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "Kismet2/KismetEditorUtilities.h"    // CompileBlueprint
#include "KismetCompilerModule.h"             // EBlueprintCompileOptions
#include "Misc/PackageName.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "WidgetBlueprint.h"
#include "WidgetBlueprintFactory.h"

// Saves a package next to the same helper the interact-prompt commandlet uses.
static bool SavePackageToDisk(UPackage* Package, UObject* Asset, const FString& PackageName)
{
	const FString Filename = FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetAssetPackageExtension());
	FSavePackageArgs SaveArgs;
	SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
	return UPackage::SavePackage(Package, Asset, *Filename, SaveArgs);
}

int32 UCreateMainMenuContentCommandlet::Main(const FString& Params)
{
	Super::Main(Params);

	int32 Failures = 0;

	//=================================================================================
	// 1) The editable menu widget: /Game/UI/WBP_MainMenu
	//=================================================================================
	const FString WidgetPackage = TEXT("/Game/UI/WBP_MainMenu");

	if (FPackageName::DoesPackageExist(WidgetPackage))
	{
		UE_LOG(LogTemp, Display, TEXT("WBP_MainMenu already exists — skipping."));
	}
	else
	{
		UPackage* Package = CreatePackage(*WidgetPackage);
		UWidgetBlueprintFactory* Factory = NewObject<UWidgetBlueprintFactory>();
		Factory->ParentClass = UMainMenuWidget::StaticClass();
		Factory->BlueprintType = BPTYPE_Normal;

		UWidgetBlueprint* WidgetBP = Cast<UWidgetBlueprint>(Factory->FactoryCreateNew(
			UWidgetBlueprint::StaticClass(), Package, TEXT("WBP_MainMenu"),
			RF_Public | RF_Standalone | RF_Transactional, nullptr, nullptr));

		if (WidgetBP == nullptr || WidgetBP->WidgetTree == nullptr)
		{
			UE_LOG(LogTemp, Error, TEXT("Failed to create WBP_MainMenu."));
			++Failures;
		}
		else
		{
			UWidgetTree* Tree = WidgetBP->WidgetTree;

			UCanvasPanel* RootCanvas = Cast<UCanvasPanel>(Tree->RootWidget);
			if (RootCanvas == nullptr)
			{
				RootCanvas = Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
				Tree->RootWidget = RootCanvas;
			}

			// Centered column: title, Host button, Join button, status line.
			UVerticalBox* MenuBox = Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("MenuBox"));
			if (UCanvasPanelSlot* BoxSlot = RootCanvas->AddChildToCanvas(MenuBox))
			{
				BoxSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f)); // full canvas
				BoxSlot->SetAlignment(FVector2D(0.5f, 0.5f));      // center the column
				BoxSlot->SetAutoSize(true);
			}

			UTextBlock* Title = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TitleText"));
			Title->SetText(FText::FromString(TEXT("LEARNING TO CODE")));
			Title->SetFontSize(48.f);
			MenuBox->AddChildToVerticalBox(Title);

			// The names HostButton / JoinButton / StatusText are the contract
			// with UMainMenuWidget's BindWidgetOptional members.
			UButton* HostButton = Tree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("HostButton"));
			UTextBlock* HostLabel = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("HostButtonLabel"));
			HostLabel->SetText(FText::FromString(TEXT("Host Game")));
			HostButton->AddChild(HostLabel);
			MenuBox->AddChildToVerticalBox(HostButton);

			UButton* JoinButton = Tree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("JoinButton"));
			UTextBlock* JoinLabel = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("JoinButtonLabel"));
			JoinLabel->SetText(FText::FromString(TEXT("Join Game")));
			JoinButton->AddChild(JoinLabel);
			MenuBox->AddChildToVerticalBox(JoinButton);

			UTextBlock* Status = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("StatusText"));
			Status->SetText(FText::GetEmpty());
			MenuBox->AddChildToVerticalBox(Status);

			FKismetEditorUtilities::CompileBlueprint(WidgetBP, EBlueprintCompileOptions::SkipGarbageCollection);
			FAssetRegistryModule::AssetCreated(WidgetBP);
			Package->SetDirtyFlag(true);

			if (!SavePackageToDisk(Package, WidgetBP, WidgetPackage))
			{
				UE_LOG(LogTemp, Error, TEXT("Failed to save WBP_MainMenu."));
				++Failures;
			}
			else
			{
				UE_LOG(LogTemp, Display, TEXT("WBP_MainMenu saved."));
			}
		}
	}

	//=================================================================================
	// 2) The menu map: /Game/MainMenu (a copy of TestMap with the menu GameMode)
	//=================================================================================
	const FString MapPackage = TEXT("/Game/MainMenu");

	if (FPackageName::DoesPackageExist(MapPackage))
	{
		UE_LOG(LogTemp, Display, TEXT("MainMenu map already exists — skipping."));
	}
	else
	{
		// TestMap is a classic (non external-actors) map, so the whole level
		// lives in one package and can simply be duplicated.
		UPackage* TestMapPackage = LoadPackage(nullptr, TEXT("/Game/TestMap"), LOAD_None);
		UWorld* TestMap = TestMapPackage ? LoadObject<UWorld>(TestMapPackage, TEXT("TestMap")) : nullptr;

		if (TestMap == nullptr)
		{
			UE_LOG(LogTemp, Error, TEXT("Could not load /Game/TestMap to duplicate."));
			++Failures;
		}
		else
		{
			UPackage* MenuPackage = CreatePackage(*MapPackage);
			UWorld* MenuWorld = DuplicateObject<UWorld>(TestMap, MenuPackage, TEXT("MainMenu"));

			if (MenuWorld == nullptr || MenuWorld->PersistentLevel == nullptr)
			{
				UE_LOG(LogTemp, Error, TEXT("Failed to duplicate TestMap."));
				++Failures;
			}
			else
			{
				// Keep the engine's naming convention: level name == map name.
				MenuWorld->PersistentLevel->Rename(TEXT("MainMenu"));

				// This map runs the menu GameMode instead of the game one.
				if (AWorldSettings* WorldSettings = MenuWorld->GetWorldSettings())
				{
					WorldSettings->DefaultGameMode = AMainMenuGameMode::StaticClass();
				}

				FAssetRegistryModule::AssetCreated(MenuWorld);
				MenuPackage->SetDirtyFlag(true);

				if (!SavePackageToDisk(MenuPackage, MenuWorld, MapPackage))
				{
					UE_LOG(LogTemp, Error, TEXT("Failed to save the MainMenu map."));
					++Failures;
				}
				else
				{
					UE_LOG(LogTemp, Display, TEXT("MainMenu map saved."));
				}
			}
		}
	}

	return Failures == 0 ? 0 : 1;
}

#endif // WITH_EDITOR
