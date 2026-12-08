// ConversationTypes.h
// The data model for the Mass Effect style dialogue system.
// (Named ConversationTypes, not DialogueTypes, because the engine already
// owns a Sound/DialogueTypes.h and UE header names must be unique.)
//
// A conversation lives in a DataTable (DT_Dialogue) whose rows use the
// FDialogueNode struct below. Each row is ONE beat of the conversation:
// the NPC says `Text`, and the player picks from `Choices`. Each choice
// points at the NextNode row to show next (NAME_None = end conversation).
//
// Authoring: open DT_Dialogue in the editor and add rows — no C++ needed.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "ConversationTypes.generated.h"

class USoundWave;
class USkeletalMesh;
class UAnimSequenceBase;

// The "attitude" of a player reply. Drives the reply bar color AND the
// reputation: Friendly replies (+1 friendly), Rude replies (+1 rude).
// NPCs greet you differently once either side builds up (see ANPC's
// DialogueStartNodeFriendly / DialogueStartNodeRude).
UENUM(BlueprintType)
enum class EDialogueTone : uint8
{
	Neutral  UMETA(DisplayName = "Neutral"),
	Friendly UMETA(DisplayName = "Friendly"),
	Rude     UMETA(DisplayName = "Rude")
};

// The camera shot for one beat of the conversation — set per row, so the
// conversation plays like a movie: Default hands the camera back to the
// player, the others cut to a framed shot of the speaker.
// (Implemented by ALearningToCodePlayerController::ApplyDialogueShot.)
UENUM(BlueprintType)
enum class EDialogueShot : uint8
{
	Default      UMETA(DisplayName = "Player Camera"),
	CloseUp      UMETA(DisplayName = "Close Up on NPC"),
	OverShoulder UMETA(DisplayName = "Over Player Shoulder"),
	Wide         UMETA(DisplayName = "Wide Two-Shot")
};

// One player reply shown as a segment on the dialogue wheel.
USTRUCT(BlueprintType)
struct FDialogueChoice
{
	GENERATED_BODY()

	// The words on the wheel segment (keep it short — it has to fit!).
	// MultiLine = the editor gives you a nice tall text box.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue", meta = (MultiLine = true))
	FText ChoiceText;

	// Which row of the conversation table to show next.
	// NAME_None ends the conversation.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	FName NextNode;

	// Colors the segment (blue / red / gray).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	EDialogueTone Tone = EDialogueTone::Neutral;

	// How this reply moves the player's reputation — the number you type
	// IS the effect: positive = seen as nice (+N friendly points),
	// negative = seen as rude (+N rude points), 0 = no change.
	// The NPC greetings (and the HUD standing line) react once the score
	// (friendly - rude) crosses the conversation asset's thresholds.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	int32 ReputationChange = 0;

	// ----- Quest gates: hide this reply unless the player qualifies -----
	// Flags are simple TRUE/absent quest facts ("CubeDealMade") stored
	// server-side on the PlayerState and saved to disk. A node can SET a
	// flag when it shows (see FDialogueNode::bSetsFlag); choices gate on
	// them here. Gated-out replies are hidden from the wheel entirely —
	// like Mass Effect, you don't see options you haven't earned.
	//
	// Only show this reply if the player HAS this flag (NAME_None = no
	// requirement).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue|Gates")
	FName RequiresFlag;

	// Hide this reply if the player has this flag (NAME_None = never
	// hidden). Example: a first-meeting question that vanishes once you
	// already know the answer.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue|Gates")
	FName ForbidsFlag;

	// Reputation score window (score = friendly - rude). Defaults are
	// wide open; set MinReputation = 0 to mean "not known as rude", or
	// MaxReputation = -1 to mean "only known as rude".
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue|Gates")
	int32 MinReputation = -9999;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue|Gates")
	int32 MaxReputation = 9999;

	// Human voice recording for this reply (optional). Leave empty and the
	// text-to-speech voice reads it instead.
	//
	// LOCALIZATION CONVENTION: point at the UNLOCALIZED asset, e.g.
	//   /Game/Voice/CubeMerchant/Reply_Pleasure
	// The game first looks for the same asset inside a culture subfolder
	//   /Game/Voice/CubeMerchant/fr/Reply_Pleasure
	// and plays that when French is active — drop translated recordings
	// next to the originals and nothing in the table has to change.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue|Voice")
	TSoftObjectPtr<USoundWave> VoiceLine;
};

// One row of the conversation DataTable: the NPC's line + the replies.
// A node with NO choices automatically gets a single "End Conversation"
// segment, so every conversation is guaranteed to be exitable.
USTRUCT(BlueprintType)
struct FDialogueNode : public FTableRowBase
{
	GENERATED_BODY()

	// Who is speaking (shown above the subtitle panel).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	FText SpeakerName;

	// What the NPC says at this beat.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue", meta = (MultiLine = true))
	FText Text;

	// ----- Quest flag: what this beat TEACHES the world -----
	// When this node shows, the server records the flag on the player
	// (persisted to the save file). Choices elsewhere in ANY conversation
	// can then require or forbid it — this is how quests remember things.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue|Quest")
	bool bSetsFlag = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue|Quest", meta = (EditCondition = "bSetsFlag"))
	FName SetsFlag;

	// The camera for this beat (see EDialogueShot). Ignored when
	// bUseCameraLocation below is on.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue|Camera")
	EDialogueShot Shot = EDialogueShot::Default;

	// ----- Exact cinematic placement (copy numbers from the editor) -----
	// Workflow: select any actor in the level, right-click it (or its
	// Location/Rotation entries in the Details panel) and COPY, then paste
	// into the matching field below. The camera shot is then EXACTLY where
	// you placed it — position AND which way it looks.
	// (The fields stay hidden until you tick the checkbox in front of them.)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue|Camera")
	bool bUseCameraLocation = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue|Camera", meta = (EditCondition = "bUseCameraLocation"))
	FVector CameraLocation = FVector::ZeroVector;

	// Which way the camera looks — copy the actor's ROTATION the same way
	// you copied its location (P=pitch Y=yaw R=roll).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue|Camera", meta = (EditCondition = "bUseCameraLocation"))
	FRotator CameraRotation = FRotator::ZeroRotator;

	// Stage the player too: snap the player's cube to this exact spot AND
	// rotation when the beat shows, so it is always framed perfectly. The
	// player is returned to where they stood when the conversation ends.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue|Camera")
	bool bUsePlayerLocation = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue|Camera", meta = (EditCondition = "bUsePlayerLocation"))
	FVector PlayerLocation = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue|Camera", meta = (EditCondition = "bUsePlayerLocation"))
	FRotator PlayerRotation = FRotator::ZeroRotator;

	// Stage the NPC as well: snap the speaker to this exact spot AND
	// rotation (e.g. always turned to face the player's mark). Also
	// restored when the conversation ends.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue|Camera")
	bool bUseNPCLocation = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue|Camera", meta = (EditCondition = "bUseNPCLocation"))
	FVector NPCLocation = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue|Camera", meta = (EditCondition = "bUseNPCLocation"))
	FRotator NPCRotation = FRotator::ZeroRotator;

	// ----- Model + animation for this beat (optional) -----
	// Swap what the player and the NPC LOOK like for this line, and play
	// an animation while the line is on screen (looped). Leave a Model
	// empty to keep the current body; leave an Animation empty to just
	// stand still. Tint recolors the model (white = no recolor) — handy
	// for "red = the NPC" while testing.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue|Model")
	TSoftObjectPtr<USkeletalMesh> PlayerModel;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue|Model")
	TSoftObjectPtr<UAnimSequenceBase> PlayerAnimation;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue|Model")
	FLinearColor PlayerModelTint = FLinearColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue|Model")
	TSoftObjectPtr<USkeletalMesh> NPCModel;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue|Model")
	TSoftObjectPtr<UAnimSequenceBase> NPCAnimation;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue|Model")
	FLinearColor NPCModelTint = FLinearColor::White;

	// Human voice recording for this line (optional). Leave empty and the
	// text-to-speech voice reads it instead. Uses the same culture-
	// subfolder localization convention as FDialogueChoice::VoiceLine.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue|Voice")
	TSoftObjectPtr<USoundWave> VoiceLine;

	// The player's options on the wheel.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	TArray<FDialogueChoice> Choices;
};
