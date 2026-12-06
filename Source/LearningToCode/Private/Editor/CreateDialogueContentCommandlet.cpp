// CreateDialogueContentCommandlet.cpp
// Builds DT_CubeMerchant + WBP_DialogueWheel and hooks the table up to the
// TestMap NPCs. See the header for the run command.

#include "Editor/CreateDialogueContentCommandlet.h"

#if WITH_EDITOR

#include "Dialogue/ConversationTypes.h"
#include "Dialogue/DialogueWidget.h"
#include "NPC/NPC.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Engine/Blueprint.h"                 // EBlueprintType
#include "Engine/DataTable.h"
#include "Engine/Level.h"                     // ULevel::Actors
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Internationalization/Text.h"
#include "Internationalization/TextKey.h"
#include "Kismet2/KismetEditorUtilities.h"    // CompileBlueprint
#include "KismetCompilerModule.h"             // EBlueprintCompileOptions
#include "Misc/PackageName.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "WidgetBlueprint.h"
#include "WidgetBlueprintFactory.h"

// Every string in this conversation gets a STABLE namespace + key, so
// translators (and our Translations/*.csv pipeline) can pin a translation
// to the key â€” editing the English text never breaks the translations.
#define DIALOGUE_NAMESPACE TEXT("LearningToCode.Dialogue.CubeMerchant")

static bool SaveDialoguePackageToDisk(UPackage* Package, UObject* Asset, const FString& PackageName)
{
	const FString Filename = FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetAssetPackageExtension());
	FSavePackageArgs SaveArgs;
	SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
	return UPackage::SavePackage(Package, Asset, *Filename, SaveArgs);
}

// Build an FText that carries a real localization key (not just a string).
static FText MakeKeyedText(const TCHAR* Key, const TCHAR* Value)
{
	return FText::AsLocalizable_Advanced(FTextKey(DIALOGUE_NAMESPACE), FTextKey(Key), Value);
}

// Shorthand for building one wheel choice with a keyed label.
// KeyBase e.g. "Start" -> keys Start.Choice0, Start.Choice1... The numbers
// keep keys stable when choices are reordered or reworded.
static FDialogueChoice MakeChoice(int32 Index, FName NextNode, EDialogueTone Tone, const TCHAR* KeyBase, const TCHAR* Text)
{
	FDialogueChoice Choice;
	const FString Key = FString(KeyBase) + TEXT(".Choice") + FString::FromInt(Index);
	Choice.ChoiceText = MakeKeyedText(*Key, Text);
	Choice.NextNode = NextNode;
	Choice.Tone = Tone;
	return Choice;
}

// Shorthand for building one conversation beat with keyed speaker + line.
static FDialogueNode MakeNode(FName RowName, const TCHAR* Speaker, const TCHAR* Text,
	TArray<FDialogueChoice> Choices)
{
	FDialogueNode Node;
	Node.SpeakerName = MakeKeyedText(*FString::Printf(TEXT("%s.Speaker"), *RowName.ToString()), Speaker);
	Node.Text = MakeKeyedText(*FString::Printf(TEXT("%s.Text"), *RowName.ToString()), Text);
	Node.Choices = MoveTemp(Choices);
	return Node;
}

int32 UCreateDialogueContentCommandlet::Main(const FString& Params)
{
	Super::Main(Params);

	int32 Failures = 0;

	//=================================================================================
	// 1) The conversation data: /Game/Dialogue/DT_CubeMerchant
	//    One DataTable per NPC â€” duplicate this asset for a new character and
	//    drop it on that NPC's Conversation property.
	//=================================================================================
	const FString TablePackage = TEXT("/Game/Dialogue/DT_CubeMerchant");
	UDataTable* DialogueTable = nullptr;

	if (FPackageName::DoesPackageExist(TablePackage))
	{
		UE_LOG(LogTemp, Display, TEXT("DT_CubeMerchant already exists â€” loading it."));
		DialogueTable = LoadObject<UDataTable>(nullptr, TEXT("/Game/Dialogue/DT_CubeMerchant.DT_CubeMerchant"));
	}
	else
	{
		UPackage* Package = CreatePackage(*TablePackage);
		DialogueTable = NewObject<UDataTable>(Package, TEXT("DT_CubeMerchant"), RF_Public | RF_Standalone);
		DialogueTable->RowStruct = FDialogueNode::StaticStruct();
		// (5.8 UDataTable has no Namespace property; the key namespace is
		// baked into every FText and documented by DIALOGUE_NAMESPACE.)

		// --- the sample conversation ------------------------------------
		DialogueTable->AddRow(TEXT("Start"), MakeNode(
			TEXT("Start"),
			TEXT("Cube Merchant"),
			TEXT("Well met, traveler! Few find their way to my corner of the void. What brings you here?"),
			{
				MakeChoice(0, TEXT("WhoAreYou"), EDialogueTone::Neutral, TEXT("Start"), TEXT("Who are you?")),
				MakeChoice(1, TEXT("Friendly"), EDialogueTone::Paragon, TEXT("Start"), TEXT("A pleasure to meet you!")),
				MakeChoice(2, TEXT("RenegadeReply"), EDialogueTone::Renegade, TEXT("Start"), TEXT("Out of my way, tin can.")),
				MakeChoice(3, NAME_None, EDialogueTone::Neutral, TEXT("Start"), TEXT("Just passing through.")),
			}));

		DialogueTable->AddRow(TEXT("WhoAreYou"), MakeNode(
			TEXT("WhoAreYou"),
			TEXT("Cube Merchant"),
			TEXT("I am the Cube Merchant â€” keeper of shapes, seller of sides. Six faces to a cube, and the best prices in the sector."),
			{
				MakeChoice(0, TEXT("Friendly"), EDialogueTone::Neutral, TEXT("WhoAreYou"), TEXT("Fascinating. Tell me more.")),
				MakeChoice(1, TEXT("RenegadeReply"), EDialogueTone::Renegade, TEXT("WhoAreYou"), TEXT("Boring.")),
				MakeChoice(2, NAME_None, EDialogueTone::Neutral, TEXT("WhoAreYou"), TEXT("Goodbye.")),
			}));

		DialogueTable->AddRow(TEXT("Friendly"), MakeNode(
			TEXT("Friendly"),
			TEXT("Cube Merchant"),
			TEXT("Warm words! The void is cold â€” carry a little warmth with you, traveler. My door is always open."),
			{
				MakeChoice(0, NAME_None, EDialogueTone::Neutral, TEXT("Friendly"), TEXT("Farewell, merchant.")),
			}));

		DialogueTable->AddRow(TEXT("RenegadeReply"), MakeNode(
			TEXT("RenegadeReply"),
			TEXT("Cube Merchant"),
			TEXT("Rude. Very rude. Come back when you've learned some manners, spacer."),
			{
				MakeChoice(0, NAME_None, EDialogueTone::Renegade, TEXT("RenegadeReply"), TEXT("Hmph.")),
			}));

		FAssetRegistryModule::AssetCreated(DialogueTable);
		Package->SetDirtyFlag(true);

		if (!SaveDialoguePackageToDisk(Package, DialogueTable, TablePackage))
		{
			UE_LOG(LogTemp, Error, TEXT("Failed to save DT_CubeMerchant."));
			DialogueTable = nullptr;
			++Failures;
		}
		else
		{
			UE_LOG(LogTemp, Display, TEXT("DT_CubeMerchant saved (4 nodes, all text keyed under '%s')."), DIALOGUE_NAMESPACE);
		}
	}

	//=================================================================================
	// 2) The editable wheel widget: /Game/UI/WBP_DialogueWheel
	//=================================================================================
	const FString WidgetPackage = TEXT("/Game/UI/WBP_DialogueWheel");

	if (FPackageName::DoesPackageExist(WidgetPackage))
	{
		UE_LOG(LogTemp, Display, TEXT("WBP_DialogueWheel already exists â€” skipping."));
	}
	else if (DialogueTable == nullptr)
	{
		UE_LOG(LogTemp, Error, TEXT("Skipping WBP_DialogueWheel: no dialogue table."));
		++Failures;
	}
	else
	{
		UPackage* Package = CreatePackage(*WidgetPackage);
		UWidgetBlueprintFactory* Factory = NewObject<UWidgetBlueprintFactory>();
		Factory->ParentClass = UDialogueWidget::StaticClass();
		Factory->BlueprintType = BPTYPE_Normal;

		UWidgetBlueprint* WidgetBP = Cast<UWidgetBlueprint>(Factory->FactoryCreateNew(
			UWidgetBlueprint::StaticClass(), Package, TEXT("WBP_DialogueWheel"),
			RF_Public | RF_Standalone | RF_Transactional, nullptr, nullptr));

		if (WidgetBP == nullptr || WidgetBP->WidgetTree == nullptr)
		{
			UE_LOG(LogTemp, Error, TEXT("Failed to create WBP_DialogueWheel."));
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

			// Fullscreen canvas the C++ code spawns reply bars into.
			// The names below are the contract with UDialogueWidget's
			// BindWidgetOptional members.
			UCanvasPanel* ChoiceContainer = Tree->ConstructWidget<UCanvasPanel>(
				UCanvasPanel::StaticClass(), TEXT("ChoiceContainer"));
			if (UCanvasPanelSlot* ContainerSlot = RootCanvas->AddChildToCanvas(ChoiceContainer))
			{
				ContainerSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
				ContainerSlot->SetOffsets(FMargin(0.f));
			}

			// Bottom subtitle panel: speaker name + line.
			UBorder* Panel = Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("NpcPanel"));
			Panel->SetBrushColor(FLinearColor(0.02f, 0.02f, 0.05f, 0.85f));
			Panel->SetPadding(FMargin(24.f, 16.f));
			if (UCanvasPanelSlot* PanelSlot = RootCanvas->AddChildToCanvas(Panel))
			{
				PanelSlot->SetAnchors(FAnchors(0.5f, 1.f));
				PanelSlot->SetAlignment(FVector2D(0.5f, 1.f));
				PanelSlot->SetPosition(FVector2D(0.f, -40.f));
				PanelSlot->SetSize(FVector2D(1000.f, 220.f));
			}

			UVerticalBox* Stack = Tree->ConstructWidget<UVerticalBox>(
				UVerticalBox::StaticClass(), TEXT("NpcStack"));
			Panel->SetContent(Stack);

			UTextBlock* NameText = Tree->ConstructWidget<UTextBlock>(
				UTextBlock::StaticClass(), TEXT("NpcNameText"));
			NameText->SetText(FText::FromString(TEXT("NPC")));
			NameText->SetColorAndOpacity(FLinearColor(0.3f, 0.85f, 1.f));
			NameText->SetFontSize(22.f);
			Stack->AddChildToVerticalBox(NameText);

			UTextBlock* LineText = Tree->ConstructWidget<UTextBlock>(
				UTextBlock::StaticClass(), TEXT("NpcTextBlock"));
			LineText->SetText(FText::FromString(TEXT("...")));
			LineText->SetColorAndOpacity(FLinearColor::White);
			LineText->SetFontSize(17.f);
			LineText->SetAutoWrapText(true);
			Stack->AddChildToVerticalBox(LineText);

			FKismetEditorUtilities::CompileBlueprint(WidgetBP, EBlueprintCompileOptions::SkipGarbageCollection);
			FAssetRegistryModule::AssetCreated(WidgetBP);
			Package->SetDirtyFlag(true);

			if (!SaveDialoguePackageToDisk(Package, WidgetBP, WidgetPackage))
			{
				UE_LOG(LogTemp, Error, TEXT("Failed to save WBP_DialogueWheel."));
				++Failures;
			}
			else
			{
				UE_LOG(LogTemp, Display, TEXT("WBP_DialogueWheel saved."));
			}
		}
	}

	//=================================================================================
	// 3) Give every ANPC in TestMap the conversation
	//=================================================================================
	if (DialogueTable == nullptr)
	{
		UE_LOG(LogTemp, Error, TEXT("Skipping NPC assignment: no dialogue table."));
		++Failures;
	}
	else
	{
		UPackage* TestMapPackage = LoadPackage(nullptr, TEXT("/Game/TestMap"), LOAD_None);
		UWorld* TestMap = TestMapPackage ? LoadObject<UWorld>(TestMapPackage, TEXT("TestMap")) : nullptr;

		if (TestMap == nullptr || TestMap->PersistentLevel == nullptr)
		{
			UE_LOG(LogTemp, Error, TEXT("Could not load /Game/TestMap for NPC assignment."));
			++Failures;
		}
		else
		{
			int32 Assigned = 0;

			for (AActor* Actor : TestMap->PersistentLevel->Actors)
			{
				ANPC* NPC = Cast<ANPC>(Actor);
				if (NPC && NPC->Conversation != DialogueTable)
				{
					NPC->Conversation = DialogueTable;
					NPC->MarkPackageDirty();
					++Assigned;
				}
			}

			if (Assigned > 0)
			{
				TestMapPackage->SetDirtyFlag(true);

				if (!SaveDialoguePackageToDisk(TestMapPackage, TestMap, TEXT("/Game/TestMap")))
				{
					UE_LOG(LogTemp, Error, TEXT("Failed to save TestMap after NPC assignment."));
					++Failures;
				}
				else
				{
					UE_LOG(LogTemp, Display, TEXT("TestMap saved â€” DT_CubeMerchant assigned to %d NPC(s)."), Assigned);
				}
			}
			else
			{
				UE_LOG(LogTemp, Display, TEXT("No un-assigned NPCs in TestMap (already set, or none placed)."));
			}
		}
	}

	return Failures == 0 ? 0 : 1;
}

#endif // WITH_EDITOR
