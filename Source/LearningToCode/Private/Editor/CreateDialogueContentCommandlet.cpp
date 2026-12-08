// CreateDialogueContentCommandlet.cpp
// Builds DT_CubeMerchant + WBP_DialogueWheel and hooks the table up to the
// TestMap NPCs. See the header for the run command.

#include "Editor/CreateDialogueContentCommandlet.h"

#if WITH_EDITOR

#include "Animation/AnimSequenceBase.h"
#include "Dialogue/ConversationTypes.h"
#include "Dialogue/DialogueConversation.h"
#include "Dialogue/DialogueWidget.h"
#include "Engine/SkeletalMesh.h"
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
#include "Misc/Paths.h"
#include "Sound/SoundWave.h"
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
	// Maps must be saved with the .umap extension � saving a UWorld as
	// .uasset creates a SECOND package file next to the real map, which
	// makes the asset registry complain about duplicate package names.
	const FString Extension = (Asset && Asset->IsA<UWorld>())
		? FPackageName::GetMapPackageExtension()
		: FPackageName::GetAssetPackageExtension();

	const FString Filename = FPackageName::LongPackageNameToFilename(PackageName, Extension);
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
	// 0) Debug: which way does the mannequin mesh face? The THIN axis of
	//    its bounding box is front-to-back (a person is ~30cm deep, ~60cm
	//    wide, ~180cm tall).
	//=================================================================================
	if (USkeletalMesh* Manny = LoadObject<USkeletalMesh>(nullptr,
		TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple")))
	{
		const FBoxSphereBounds Bounds = Manny->GetBounds();
		UE_LOG(LogTemp, Display, TEXT("Manny bounds: X=%.0f Y=%.0f Z=%.0f (thin axis = facing)"),
			Bounds.BoxExtent.X, Bounds.BoxExtent.Y, Bounds.BoxExtent.Z);
	}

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
				MakeChoice(1, TEXT("Friendly"), EDialogueTone::Friendly, TEXT("Start"), TEXT("A pleasure to meet you!")),
				MakeChoice(2, TEXT("RenegadeReply"), EDialogueTone::Rude, TEXT("Start"), TEXT("Out of my way, tin can.")),
				MakeChoice(3, NAME_None, EDialogueTone::Neutral, TEXT("Start"), TEXT("Just passing through.")),
			}));

		DialogueTable->AddRow(TEXT("WhoAreYou"), MakeNode(
			TEXT("WhoAreYou"),
			TEXT("Cube Merchant"),
			TEXT("I am the Cube Merchant â€” keeper of shapes, seller of sides. Six faces to a cube, and the best prices in the sector."),
			{
				MakeChoice(0, TEXT("Friendly"), EDialogueTone::Neutral, TEXT("WhoAreYou"), TEXT("Fascinating. Tell me more.")),
				MakeChoice(1, TEXT("RenegadeReply"), EDialogueTone::Rude, TEXT("WhoAreYou"), TEXT("Boring.")),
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
				MakeChoice(0, NAME_None, EDialogueTone::Rude, TEXT("RenegadeReply"), TEXT("Hmph.")),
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

	// ---------------------------------------------------------------------
	// 1b) Reputation greetings: two extra start rows the NPC picks based
	//     on how the player has behaved (see ANPC::PickStartNodeForPlayer).
	//     This runs for NEW and EXISTING tables, so re-running the
	//     commandlet upgrades an old conversation in place.
	// ---------------------------------------------------------------------
	if (DialogueTable != nullptr)
	{
		bool bTableDirty = false;

		if (!DialogueTable->FindRow<FDialogueNode>(TEXT("Start_Friendly"), TEXT("EnsureRows"), false))
		{
			DialogueTable->AddRow(TEXT("Start_Friendly"), MakeNode(
				TEXT("Start_Friendly"),
				TEXT("Cube Merchant"),
				TEXT("Ah, my kind friend! Word travels fast through the void — travelers with warm hearts always find a welcome here. What can I pour for you today?"),
				{
					MakeChoice(0, TEXT("WhoAreYou"), EDialogueTone::Neutral, TEXT("Start_Friendly"), TEXT("Just a story, please.")),
					MakeChoice(1, TEXT("Friendly"), EDialogueTone::Friendly, TEXT("Start_Friendly"), TEXT("Wonderful to see you!")),
					MakeChoice(2, NAME_None, EDialogueTone::Neutral, TEXT("Start_Friendly"), TEXT("Just passing through.")),
				}));
			bTableDirty = true;
		}

		if (!DialogueTable->FindRow<FDialogueNode>(TEXT("Start_Rude"), TEXT("EnsureRows"), false))
		{
			DialogueTable->AddRow(TEXT("Start_Rude"), MakeNode(
				TEXT("Start_Rude"),
				TEXT("Cube Merchant"),
				TEXT("You. I remember your manners — or the lack of them. Make it quick, the void won't wait for you."),
				{
					MakeChoice(0, TEXT("Friendly"), EDialogueTone::Friendly, TEXT("Start_Rude"), TEXT("My apologies, merchant.")),
					MakeChoice(1, TEXT("RenegadeReply"), EDialogueTone::Rude, TEXT("Start_Rude"), TEXT("Out of my way, tin can.")),
					MakeChoice(2, NAME_None, EDialogueTone::Neutral, TEXT("Start_Rude"), TEXT("Just passing through.")),
				}));
			bTableDirty = true;
		}

		if (bTableDirty)
		{
			UPackage* TablePackageObj = DialogueTable->GetPackage();
			TablePackageObj->SetDirtyFlag(true);

			if (!SaveDialoguePackageToDisk(TablePackageObj, DialogueTable, TablePackage))
			{
				UE_LOG(LogTemp, Error, TEXT("Failed to save DT_CubeMerchant after adding greeting rows."));
				++Failures;
			}
			else
			{
				UE_LOG(LogTemp, Display, TEXT("DT_CubeMerchant upgraded with Start_Friendly + Start_Rude greetings."));
			}
		}
	}

	// ---------------------------------------------------------------------
	// 1b2) Quest demo: flags + gated choices (runs for NEW and EXISTING
	//      tables, same upgrade-in-place trick as the greetings).
	//      The flow this teaches:
	//        - The WhoAreYou beat SETS the flag "HeardMerchantName"
	//          (persisted to the save file the moment it shows).
	//        - "Who are you?" is FORBIDDEN once you know the answer —
	//          on your second visit that reply is simply gone.
	//        - "Do you sell in bulk?" REQUIRES the name flag — it only
	//          appears after you've asked who he is.
	//        - "Give me a friend's discount." needs reputation >= 0 —
	//          known-rude players never see it.
	//        - Closing the deal SETS "CubeDealMade" — a second flag,
	//          proof that quests survive restarts.
	// ---------------------------------------------------------------------
	if (DialogueTable != nullptr)
	{
		bool bQuestDirty = false;

		// The name beat teaches the flag (idempotent: only writes once).
		if (FDialogueNode* NameBeat = DialogueTable->FindRow<FDialogueNode>(
				TEXT("WhoAreYou"), TEXT("QuestRows"), false))
		{
			if (!NameBeat->bSetsFlag)
			{
				NameBeat->bSetsFlag = true;
				NameBeat->SetsFlag = TEXT("HeardMerchantName");
				bQuestDirty = true;
			}
		}

		// New quest beats.
		if (!DialogueTable->FindRow<FDialogueNode>(TEXT("BulkDeal"), TEXT("QuestRows"), false))
		{
			DialogueTable->AddRow(TEXT("BulkDeal"), MakeNode(
				TEXT("BulkDeal"),
				TEXT("Cube Merchant"),
				TEXT("Bulk? Ha! Six cubes for the price of five — but only for travelers who know a merchant's name. Lucky for you, you do now."),
				{
					MakeChoice(0, TEXT("BulkDone"), EDialogueTone::Friendly, TEXT("BulkDeal"), TEXT("Deal — I'll take six.")),
					MakeChoice(1, NAME_None, EDialogueTone::Neutral, TEXT("BulkDeal"), TEXT("Maybe later.")),
				}));
			bQuestDirty = true;
		}

		if (!DialogueTable->FindRow<FDialogueNode>(TEXT("BulkDone"), TEXT("QuestRows"), false))
		{
			FDialogueNode Done = MakeNode(
				TEXT("BulkDone"),
				TEXT("Cube Merchant"),
				TEXT("Six cubes, five prices. A pleasure doing business, spacer — tell your friends."),
				{});
			Done.bSetsFlag = true;
			Done.SetsFlag = TEXT("CubeDealMade");
			DialogueTable->AddRow(TEXT("BulkDone"), Done);
			bQuestDirty = true;
		}

		if (!DialogueTable->FindRow<FDialogueNode>(TEXT("Discount"), TEXT("QuestRows"), false))
		{
			DialogueTable->AddRow(TEXT("Discount"), MakeNode(
				TEXT("Discount"),
				TEXT("Cube Merchant"),
				TEXT("A discount? For a friend of the cubes — ten percent off, and no arguments."),
				{}));
			bQuestDirty = true;
		}

		// Gated replies on every greeting row. The gates themselves decide
		// who sees what — one code path proves both kinds work.
		const auto AddGatedChoice = [&DialogueTable](FName Row, const TCHAR* Key, const TCHAR* Text,
			FName Next, FName Requires, FName Forbids, int32 MinRep) -> bool
		{
			FDialogueNode* NodeRow = DialogueTable->FindRow<FDialogueNode>(Row, TEXT("QuestRows"), false);
			if (NodeRow == nullptr)
			{
				return false;
			}
			for (const FDialogueChoice& Existing : NodeRow->Choices)
			{
				if (Existing.NextNode == Next && Existing.RequiresFlag == Requires && Existing.ForbidsFlag == Forbids)
				{
					return false; // already added (commandlet re-run)
				}
			}
			FDialogueChoice Choice;
			Choice.ChoiceText = MakeKeyedText(Key, Text);
			Choice.NextNode = Next;
			Choice.Tone = EDialogueTone::Neutral;
			Choice.RequiresFlag = Requires;
			Choice.ForbidsFlag = Forbids;
			Choice.MinReputation = MinRep;
			NodeRow->Choices.Add(Choice);
			return true;
		};

		for (const FName Greeting : { TEXT("Start"), TEXT("Start_Friendly"), TEXT("Start_Rude") })
		{
			const FString Base = Greeting.ToString();

			if (AddGatedChoice(Greeting, *(Base + TEXT(".ChoiceBulk")),
				TEXT("Do you sell in bulk?"), TEXT("BulkDeal"),
				TEXT("HeardMerchantName"), NAME_None, -9999))
			{
				bQuestDirty = true;
			}

			if (AddGatedChoice(Greeting, *(Base + TEXT(".ChoiceDiscount")),
				TEXT("Give me a friend's discount."), TEXT("Discount"),
				NAME_None, NAME_None, 0))
			{
				bQuestDirty = true;
			}

			// The original "Who are you?" reply (NextNode = WhoAreYou,
			// no gates yet) becomes forbidden once the name is known.
			bool bHasNameQuestion = false;
			if (FDialogueNode* GreetRow = DialogueTable->FindRow<FDialogueNode>(
					Greeting, TEXT("QuestRows"), false))
			{
				for (FDialogueChoice& Choice : GreetRow->Choices)
				{
					if (Choice.NextNode == TEXT("WhoAreYou"))
					{
						bHasNameQuestion = true;
						if (Choice.RequiresFlag.IsNone() && Choice.ForbidsFlag.IsNone())
						{
							Choice.ForbidsFlag = TEXT("HeardMerchantName");
							bQuestDirty = true;
						}
					}
				}
			}

			// Greeting rows with NO name question (Start_Rude) get one —
			// otherwise rude players could never learn the flag and the
			// bulk quest would be locked out forever.
			if (!bHasNameQuestion &&
				AddGatedChoice(Greeting, *(Base + TEXT(".ChoiceWho")),
					TEXT("Who are you?"), TEXT("WhoAreYou"),
					NAME_None, TEXT("HeardMerchantName"), -9999))
			{
				bQuestDirty = true;
			}
		}

		if (bQuestDirty)
		{
			UPackage* TablePackageObj = DialogueTable->GetPackage();
			TablePackageObj->SetDirtyFlag(true);

			if (!SaveDialoguePackageToDisk(TablePackageObj, DialogueTable, TablePackage))
			{
				UE_LOG(LogTemp, Error, TEXT("Failed to save DT_CubeMerchant after quest rows."));
				++Failures;
			}
			else
			{
				UE_LOG(LogTemp, Display, TEXT("DT_CubeMerchant upgraded with quest beats + gated choices."));
			}
		}
	}

	// ---------------------------------------------------------------------
	// 1c) Cinematics + voice: per-row camera shots and demo voice assets.
	//     The voice assets are silent placeholders that show the
	//     LOCALIZATION CONVENTION: the table points at
	//       /Game/Voice/CubeMerchant/Start_Rude
	//     and a French recording dropped at
	//       /Game/Voice/CubeMerchant/fr/Start_Rude
	//     is picked up automatically when French is active. Replace the
	//     placeholders by importing real recordings at the same paths.
	// ---------------------------------------------------------------------
	if (DialogueTable != nullptr)
	{
		auto EnsureSoundAsset = [](const FString& PackageName) -> USoundWave*
		{
			const FString AssetName = FPaths::GetCleanFilename(PackageName);

			if (FPackageName::DoesPackageExist(PackageName))
			{
				return LoadObject<USoundWave>(nullptr, *(PackageName + TEXT(".") + AssetName));
			}

			UPackage* SoundPackage = CreatePackage(*PackageName);
			USoundWave* Wave = NewObject<USoundWave>(
				SoundPackage, *AssetName, RF_Public | RF_Standalone);

			FAssetRegistryModule::AssetCreated(Wave);
			SoundPackage->SetDirtyFlag(true);

			if (!SaveDialoguePackageToDisk(SoundPackage, Wave, PackageName))
			{
				UE_LOG(LogTemp, Warning, TEXT("Failed to save demo voice asset %s."), *PackageName);
			}
			return Wave;
		};

		EnsureSoundAsset(TEXT("/Game/Voice/CubeMerchant/Start_Rude"));
		EnsureSoundAsset(TEXT("/Game/Voice/CubeMerchant/fr/Start_Rude"));

		const TSoftObjectPtr<USoundWave> RudeVoice(
			FSoftObjectPath(TEXT("/Game/Voice/CubeMerchant/Start_Rude.Start_Rude")));

		// Patch a row's cinematic settings (idempotent: only writes changes).
		bool bCinematicsDirty = false;
		auto ApplyCinematics = [&DialogueTable, &bCinematicsDirty](
			FName RowName, EDialogueShot Shot, const TSoftObjectPtr<USoundWave>& Voice)
		{
			if (FDialogueNode* Row = DialogueTable->FindRow<FDialogueNode>(
				RowName, TEXT("Cinematics"), /*bCheckRowIsCorrectStruct=*/false))
			{
				if (Row->Shot != Shot || Row->VoiceLine != Voice)
				{
					Row->Shot = Shot;
					Row->VoiceLine = Voice;
					bCinematicsDirty = true;
				}
			}
		};

		ApplyCinematics(TEXT("Start"), EDialogueShot::OverShoulder, nullptr);
		ApplyCinematics(TEXT("Start_Friendly"), EDialogueShot::CloseUp, nullptr);
		ApplyCinematics(TEXT("Start_Rude"), EDialogueShot::CloseUp, RudeVoice);
		ApplyCinematics(TEXT("WhoAreYou"), EDialogueShot::CloseUp, nullptr);
		ApplyCinematics(TEXT("Friendly"), EDialogueShot::CloseUp, nullptr);
		ApplyCinematics(TEXT("RenegadeReply"), EDialogueShot::CloseUp, nullptr);

		// Reputation NUMBERS on every reply: the Tone colors the bar, the
		// number moves the player's rating. Demo scale: +2 nice, -2 rude,
		// 0 neutral — edit freely per row in the table.
		for (const TPair<FName, uint8*>& RowPair : DialogueTable->GetRowMap())
		{
			FDialogueNode* Row = reinterpret_cast<FDialogueNode*>(RowPair.Value);
			if (Row == nullptr)
			{
				continue;
			}

			for (FDialogueChoice& Choice : Row->Choices)
			{
				const int32 Desired =
					Choice.Tone == EDialogueTone::Friendly ? 2 :
					Choice.Tone == EDialogueTone::Rude ? -2 : 0;

				if (Choice.ReputationChange != Desired)
				{
					Choice.ReputationChange = Desired;
					bCinematicsDirty = true;
				}
			}
		}

		// Demo: during conversations BOTH become the UE5 mannequin, the
		// NPC dyed red so it's obvious who is who, and everyone loops the
		// unarmed idle animation while their line is on screen. Swap in
		// your own models/animations per row in the table — no C++.
		const TSoftObjectPtr<USkeletalMesh> MannyMesh(FSoftObjectPath(
			TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple")));
		const TSoftObjectPtr<UAnimSequenceBase> IdleAnim(FSoftObjectPath(
			TEXT("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle.MM_Idle")));
		const FLinearColor NpcRed(0.8f, 0.05f, 0.05f, 1.f);

		for (const TPair<FName, uint8*>& RowPair : DialogueTable->GetRowMap())
		{
			FDialogueNode* Row = reinterpret_cast<FDialogueNode*>(RowPair.Value);
			if (Row == nullptr)
			{
				continue;
			}

			if (Row->PlayerModel != MannyMesh || Row->NPCModel != MannyMesh ||
				Row->PlayerAnimation != IdleAnim || Row->NPCAnimation != IdleAnim ||
				Row->NPCModelTint != NpcRed)
			{
				Row->PlayerModel = MannyMesh;
				Row->PlayerAnimation = IdleAnim;
				Row->PlayerModelTint = FLinearColor::White;
				Row->NPCModel = MannyMesh;
				Row->NPCAnimation = IdleAnim;
				Row->NPCModelTint = NpcRed;
				bCinematicsDirty = true;
			}
		}

		if (bCinematicsDirty)
		{
			UPackage* TablePackageObj = DialogueTable->GetPackage();
			TablePackageObj->SetDirtyFlag(true);

			if (!SaveDialoguePackageToDisk(TablePackageObj, DialogueTable, TablePackage))
			{
				UE_LOG(LogTemp, Error, TEXT("Failed to save DT_CubeMerchant after cinematic settings."));
				++Failures;
			}
			else
			{
				UE_LOG(LogTemp, Display, TEXT("DT_CubeMerchant cinematic shots + voice lines set."));
			}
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
	// 3) The ONE conversation asset per NPC: /Game/Dialogue/DA_CubeMerchant
	//    — table + greeting rows + thresholds in a single file you drop
	//    onto any NPC's Dialogue property. Duplicate it for new characters.
	//=================================================================================
	UDialogueConversation* ConversationAsset = nullptr;

	if (DialogueTable == nullptr)
	{
		UE_LOG(LogTemp, Error, TEXT("Skipping conversation asset: no dialogue table."));
		++Failures;
	}
	else
	{
		const FString AssetPackage = TEXT("/Game/Dialogue/DA_CubeMerchant");

		if (FPackageName::DoesPackageExist(AssetPackage))
		{
			ConversationAsset = LoadObject<UDialogueConversation>(
				nullptr, *(AssetPackage + TEXT(".DA_CubeMerchant")));
		}

		bool bAssetDirty = false;

		if (ConversationAsset == nullptr)
		{
			UPackage* AssetPackageObj = CreatePackage(*AssetPackage);
			ConversationAsset = NewObject<UDialogueConversation>(
				AssetPackageObj, TEXT("DA_CubeMerchant"), RF_Public | RF_Standalone);
			bAssetDirty = true;
		}

		if (ConversationAsset->ConversationTable != DialogueTable)
		{
			ConversationAsset->ConversationTable = DialogueTable;
			bAssetDirty = true;
		}
		if (ConversationAsset->StartNode != TEXT("Start"))
		{
			ConversationAsset->StartNode = TEXT("Start");
			bAssetDirty = true;
		}
		if (ConversationAsset->StartNodeFriendly != TEXT("Start_Friendly"))
		{
			ConversationAsset->StartNodeFriendly = TEXT("Start_Friendly");
			bAssetDirty = true;
		}
		if (ConversationAsset->StartNodeRude != TEXT("Start_Rude"))
		{
			ConversationAsset->StartNodeRude = TEXT("Start_Rude");
			bAssetDirty = true;
		}

		if (bAssetDirty)
		{
			FAssetRegistryModule::AssetCreated(ConversationAsset);
			ConversationAsset->GetPackage()->SetDirtyFlag(true);

			if (!SaveDialoguePackageToDisk(ConversationAsset->GetPackage(), ConversationAsset, AssetPackage))
			{
				UE_LOG(LogTemp, Error, TEXT("Failed to save DA_CubeMerchant."));
				++Failures;
				ConversationAsset = nullptr;
			}
			else
			{
				UE_LOG(LogTemp, Display, TEXT("DA_CubeMerchant saved — the ONE file that controls this NPC's dialogue."));
			}
		}
	}

	//=================================================================================
	// 4) Give every ANPC in TestMap the conversation asset, and demo the
	//    EXACT camera/player placement on the rude greeting row — the
	//    numbers below are exactly what you'd copy-paste from the editor.
	//=================================================================================
	if (ConversationAsset == nullptr)
	{
		UE_LOG(LogTemp, Error, TEXT("Skipping NPC assignment: no conversation asset."));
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
			ANPC* FirstNPC = nullptr;

			for (AActor* Actor : TestMap->PersistentLevel->Actors)
			{
				ANPC* NPC = Cast<ANPC>(Actor);
				if (NPC == nullptr)
				{
					continue;
				}

				if (FirstNPC == nullptr)
				{
					FirstNPC = NPC;
				}

				if (NPC->Dialogue != ConversationAsset)
				{
					NPC->Dialogue = ConversationAsset;
					NPC->MarkPackageDirty();
					++Assigned;
				}
			}

			// Demo exact placement for Start_Rude, computed from the NPC's
			// REAL position in the map — in the editor you'd instead select
			// an actor, copy its Location, and paste these same numbers.
			bool bExactDirty = false;

			if (FirstNPC != nullptr)
			{
				const FVector NpcLocation = FirstNPC->GetActorLocation();
				const FVector InFront = FirstNPC->GetActorForwardVector(); // which way the merchant faces

				const FVector DemoCamera = NpcLocation + InFront * 220.f + FVector(0.f, 0.f, 120.f);
				const FVector DemoPlayer = NpcLocation + InFront * 320.f + FVector(0.f, 0.f, 90.f);

				// Rotations computed from the geometry — in the editor you'd
				// instead copy each actor's Rotation the same way you copy
				// its Location.
				const FRotator DemoCameraRot = (NpcLocation + FVector(0.f, 0.f, 90.f) - DemoCamera).Rotation();
				const FRotator DemoPlayerRot = (NpcLocation - DemoPlayer).Rotation();   // player faces the merchant
				const FRotator DemoNpcRot = (DemoPlayer - NpcLocation).Rotation();      // merchant faces the player

				if (FDialogueNode* RudeRow = DialogueTable->FindRow<FDialogueNode>(
					TEXT("Start_Rude"), TEXT("ExactPlacement"), false))
				{
					if (!RudeRow->bUseCameraLocation || RudeRow->CameraLocation != DemoCamera || RudeRow->CameraRotation != DemoCameraRot)
					{
						RudeRow->bUseCameraLocation = true;
						RudeRow->CameraLocation = DemoCamera;
						RudeRow->CameraRotation = DemoCameraRot;
						bExactDirty = true;
					}
					if (!RudeRow->bUsePlayerLocation || RudeRow->PlayerLocation != DemoPlayer || RudeRow->PlayerRotation != DemoPlayerRot)
					{
						RudeRow->bUsePlayerLocation = true;
						RudeRow->PlayerLocation = DemoPlayer;
						RudeRow->PlayerRotation = DemoPlayerRot;
						bExactDirty = true;
					}
					if (!RudeRow->bUseNPCLocation || RudeRow->NPCLocation != NpcLocation || RudeRow->NPCRotation != DemoNpcRot)
					{
						RudeRow->bUseNPCLocation = true;
						RudeRow->NPCLocation = NpcLocation;
						RudeRow->NPCRotation = DemoNpcRot;
						bExactDirty = true;
					}
				}

				if (bExactDirty)
				{
					DialogueTable->GetPackage()->SetDirtyFlag(true);

					if (!SaveDialoguePackageToDisk(DialogueTable->GetPackage(), DialogueTable, TablePackage))
					{
						UE_LOG(LogTemp, Error, TEXT("Failed to save DT_CubeMerchant after exact placement demo."));
						++Failures;
					}
					else
					{
						UE_LOG(LogTemp, Display, TEXT("Start_Rude now uses EXACT camera (%s %s), player (%s %s) and NPC (%s %s) transforms."),
							*DemoCamera.ToString(), *DemoCameraRot.ToString(),
							*DemoPlayer.ToString(), *DemoPlayerRot.ToString(),
							*NpcLocation.ToString(), *DemoNpcRot.ToString());
					}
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
					UE_LOG(LogTemp, Display, TEXT("TestMap saved — DA_CubeMerchant assigned to %d NPC(s)."), Assigned);
				}
			}
			else if (!bExactDirty)
			{
				UE_LOG(LogTemp, Display, TEXT("No un-assigned NPCs in TestMap (already set, or none placed)."));
			}
		}
	}

	return Failures == 0 ? 0 : 1;
}

#endif // WITH_EDITOR
