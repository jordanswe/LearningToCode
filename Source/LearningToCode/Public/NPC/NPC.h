// NPC.h
// A placeable interactable NPC: a cube with a trigger sphere around it and
// a floating "Press E to Interact" label above it.
//
// Drag it into any level (or make a Blueprint subclass of it):
//   - InteractionRadius  : size of the trigger sphere (live debug wireframe)
//   - InteractPromptText : the words on the floating label
//   - InteractPrompt     : click this component in the Details tree and drag
//                          it in the viewport to position the label per NPC
//
// Multiplayer design:
//   - The label is shown CLIENT-SIDE, only when the LOCAL player's pawn is
//     inside the trigger (each machine decides for its own player).
//   - The server separately tracks who is inside, so pressing E can be
//     validated there (see APlayerCharacter::ServerInteract).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NPC.generated.h"

class UStaticMeshComponent;
class USphereComponent;
class UWidgetComponent;
class UDataTable;

UCLASS()
class LEARNINGTOCODE_API ANPC : public AActor
{
	GENERATED_BODY()

public:
	ANPC();

	// Radius of the interaction trigger sphere, in cm.
	// EditAnywhere = editable in the editor: on the placed actor's Details
	// panel AND in any Blueprint subclass of this class.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Interaction", meta = (ClampMin = "25.0"))
	float InteractionRadius;

	// The words shown on the floating label while a player stands in the
	// trigger. Editable per NPC — that's your per-NPC UI text.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Interaction")
	FText InteractPromptText;

	// The conversation this NPC runs when interacted with (a DataTable of
	// FDialogueNode rows — see ConversationTypes.h). Leave None and
	// pressing E just prints the old "interacted" message.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Dialogue")
	TObjectPtr<UDataTable> Conversation;

	// Which row of Conversation to open with.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Dialogue")
	FName DialogueStartNode;

	// Reputation changes the greeting: if a player's reputation score
	// (friendly - rude) reaches the threshold below, the NPC opens with
	// this row instead. Leave None and the greeting never changes.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Dialogue")
	FName DialogueStartNodeFriendly;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Dialogue")
	FName DialogueStartNodeRude;

	// How famous for kindness / rudeness a player must be before this
	// NPC greets them differently. Score = friendly points - rude points.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Dialogue")
	int32 FriendlyGreetingScoreThreshold = 2;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Dialogue")
	int32 RudeGreetingScoreThreshold = -2;

	// Server-side helper: which start row should THIS player see, given
	// their reputation? (Used by PlayerCharacter's ServerInteract.)
	FName PickStartNodeForPlayer(const AController* PlayerController) const;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	// Runs in the EDITOR every time a property changes (and once at spawn).
	// Pushes InteractionRadius onto the sphere so the debug wireframe
	// resizes LIVE while you scrub the number.
	virtual void OnConstruction(const FTransform& Transform) override;

	// The visible cube body (solid — players bump into it).
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Visual")
	UStaticMeshComponent* CubeMesh;

	// The interaction trigger. QueryOnly collision: detects overlaps but
	// doesn't physically push the player around.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Interaction")
	USphereComponent* InteractionSphere;

	// The floating UI label. VisibleAnywhere = you can SELECT the component
	// in the Details panel's scene tree and move it around the viewport —
	// that's how you position the label per NPC. Its world position is saved
	// with the level.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|UI")
	UWidgetComponent* InteractPrompt;

private:
	// Bound to the sphere's overlap begin/end events in BeginPlay.
	UFUNCTION()
	void OnInteractionBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void OnInteractionEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

	// SERVER-side list of pawns currently inside the trigger. The server
	// uses it to validate "press E" requests (see IsPawnOverlapping).
	TArray<TWeakObjectPtr<APawn>> OverlappingPawns;

	// True on the machine where the LOCAL player is inside the trigger —
	// drives label visibility and the billboard rotation in Tick.
	bool bPromptVisibleForLocalPlayer = false;

public:
	// Server-side check: is this pawn currently inside our trigger?
	bool IsPawnOverlapping(const APawn* Pawn) const;
};
